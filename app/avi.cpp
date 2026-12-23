#include "avi.hpp"

#include <QFile>

#include <cstdint>
#include <cstring>

namespace {

std::uint32_t u32(const QByteArray& d, qsizetype p)
{
    if (p < 0 || p + 4 > d.size()) return 0;
    const auto* b = reinterpret_cast<const unsigned char*>(d.constData() + p);
    return b[0] | (b[1] << 8) | (b[2] << 16) | (std::uint32_t(b[3]) << 24);
}

std::uint16_t u16(const QByteArray& d, qsizetype p)
{
    if (p < 0 || p + 2 > d.size()) return 0;
    const auto* b = reinterpret_cast<const unsigned char*>(d.constData() + p);
    return static_cast<std::uint16_t>(b[0] | (b[1] << 8));
}

struct Format {
    int width = 0, height = 0, bits = 0;
    std::uint32_t compression = 1;
};

// RIFF chunks: a four-character id, a 32-bit size, the data, padded to an even length. RIFF and
// LIST chunks hold a four-character type, then chunks.
void walk(const QByteArray& d, qsizetype p, qsizetype end, Format& fmt, AviClip& clip, std::vector<QByteArray>& raw)
{
    while (p + 8 <= end) {
        const QByteArray id = d.mid(p, 4);
        const qsizetype size = u32(d, p + 4);
        const qsizetype body = p + 8;
        if (body + size > end) return;
        if (id == "RIFF" || id == "LIST") {
            walk(d, body + 4, body + size, fmt, clip, raw);
        } else if (id == "avih" && size >= 4) {
            const int ms = static_cast<int>(u32(d, body) / 1000);
            if (ms > 0) clip.frameMs = ms;
        } else if (id == "strf" && size >= 20) {
            fmt.width = static_cast<int>(u32(d, body + 4));
            fmt.height = static_cast<int>(u32(d, body + 8));
            fmt.bits = u16(d, body + 14);
            fmt.compression = u32(d, body + 16);
        } else if (id.endsWith("db") || id.endsWith("dc")) {
            raw.push_back(d.mid(body, size));
        }
        p = body + size + (size & 1);
    }
}

}  // namespace

AviClip readAvi(const QString& path)
{
    AviClip clip;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return clip;
    const QByteArray d = f.readAll();
    Format fmt;
    std::vector<QByteArray> raw;
    walk(d, 0, d.size(), fmt, clip, raw);
    if (fmt.bits != 24 || fmt.compression != 0 || fmt.width <= 0 || fmt.height == 0) return clip;
    // A positive height means bottom-up rows; each row is padded to four bytes, pixels are B, G, R.
    const bool bottomUp = fmt.height > 0;
    const int w = fmt.width, h = bottomUp ? fmt.height : -fmt.height;
    const qsizetype stride = (static_cast<qsizetype>(w) * 3 + 3) / 4 * 4;
    for (const QByteArray& r : raw) {
        if (r.size() < stride * h) continue;
        QImage img(w, h, QImage::Format_RGB32);
        for (int y = 0; y < h; ++y) {
            const auto* src = reinterpret_cast<const unsigned char*>(r.constData() + stride * (bottomUp ? h - 1 - y : y));
            auto* dst = reinterpret_cast<QRgb*>(img.scanLine(y));
            for (int x = 0; x < w; ++x) dst[x] = qRgb(src[3 * x + 2], src[3 * x + 1], src[3 * x]);
        }
        clip.frames.push_back(std::move(img));
    }
    return clip;
}
