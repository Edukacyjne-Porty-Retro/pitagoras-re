#include "pagepainter.hpp"

#include "pit/cp1250.hpp"

#include <QDir>
#include <QFile>
#include <QFontDatabase>
#include <QPainter>
#include <QPolygon>
#include <QRawFont>

#include <array>
#include <cmath>
#include <cstdlib>

namespace {

// The faces tried for Arial CE, in order: Arial itself, then metric-compatible substitutes.
const QStringList kArialFaces = {QStringLiteral("Arial"), QStringLiteral("Liberation Sans"),
                                 QStringLiteral("Arimo")};

unsigned be16(const QByteArray& t, int at)
{
    return (static_cast<unsigned char>(t[at]) << 8) | static_cast<unsigned char>(t[at + 1]);
}

// A font as CreateFont(cell, avgWidth) gives it, with the advance width of each byte.
// Height: ascent + descent is the GDI cell height, as near as whole pixel sizes allow. Width: the
// glyphs are scaled horizontally to an em of avgWidth * unitsPerEm / xAvgCharWidth (OS/2) pixels,
// and each advance is the font's hinted advance (hdmx) at the integer part of that em
// (docs/render.md#fonts).
struct SizedFont {
    QFont font;
    std::array<int, 256> widths{};
};

SizedFont sizedFont(const QStringList& families, int cell, int avgWidth, bool symbol)
{
    QFont f;
    f.setFamilies(families);
    f.setHintingPreference(QFont::PreferFullHinting);
    f.setStyleStrategy(QFont::NoFontMerging);
    int px = cell;
    for (; px > 4; --px) {
        f.setPixelSize(px);
        const QFontMetrics m(f);
        if (m.ascent() + m.descent() <= cell) break;
    }
    const QRawFont raw = QRawFont::fromFont(f);
    const QByteArray os2 = raw.fontTable("OS/2");
    const QByteArray head = raw.fontTable("head");
    double emX = px;
    unsigned unitsPerEm = 0;
    if (os2.size() >= 4 && head.size() >= 20) {
        const auto xAvg = static_cast<std::int16_t>(be16(os2, 2));
        unitsPerEm = be16(head, 18);
        if (xAvg > 0 && avgWidth > 0) emX = static_cast<double>(avgWidth) * unitsPerEm / xAvg;
    }
    if (std::abs(emX - px) > 0.01) f.setStretch(qBound(50, static_cast<int>(std::lround(100 * emX / px)), 200));

    SizedFont out;
    out.font = f;
    const int ppem = std::max(1, static_cast<int>(emX));
    // hdmx: version, record count, record size, then records of (pixel size, max width, widths).
    const QByteArray hdmx = raw.fontTable("hdmx");
    const char* record = nullptr;
    if (hdmx.size() >= 8) {
        const int count = static_cast<std::int16_t>(be16(hdmx, 2));
        const qsizetype size = (static_cast<qsizetype>(be16(hdmx, 4)) << 16) | be16(hdmx, 6);
        for (qsizetype i = 0; i < count && 8 + (i + 1) * size <= hdmx.size(); ++i)
            if (static_cast<unsigned char>(hdmx.at(8 + i * size)) == ppem) record = hdmx.constData() + 8 + i * size;
    }
    QRawFont rawX = raw;
    rawX.setPixelSize(ppem);
    for (int c = 0; c < 256; ++c) {
        const QString s = PageFonts::decode(symbol ? pit::FontId::Symbol : pit::FontId::Base,
                                            std::string(1, static_cast<char>(c)));
        if (s.isEmpty()) continue;
        const QList<quint32> glyphs = raw.glyphIndexesForString(s);
        if (glyphs.isEmpty() || glyphs[0] == 0) continue;
        const quint32 g = glyphs[0];
        const long recordSize = record ? (static_cast<long>(be16(hdmx, 4)) << 16) | be16(hdmx, 6) : 0;
        if (record && 2 + static_cast<long>(g) < recordSize)
            out.widths[static_cast<std::size_t>(c)] = static_cast<unsigned char>(record[2 + g]);
        else
            out.widths[static_cast<std::size_t>(c)] =
                static_cast<int>(std::lround(rawX.advancesForGlyphIndexes({g}).value(0).x()));
    }
    return out;
}

// Plots the pixels of a GDI line from a to b without b (Bresenham), for the dotted pen, whose
// pattern position runs on along the whole polyline.
void dottedLine(QPainter& p, QPoint a, QPoint b, int& phase)
{
    int x = a.x(), y = a.y();
    const int dx = std::abs(b.x() - x), dy = -std::abs(b.y() - y);
    const int sx = x < b.x() ? 1 : -1, sy = y < b.y() ? 1 : -1;
    int err = dx + dy;
    while (x != b.x() || y != b.y()) {
        // PS_DOT: 3 pixels on, 3 off [unconfirmed, docs/render.md#pictures].
        if (phase++ % 6 < 3) p.drawPoint(x, y);
        const int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x += sx; }
        if (e2 <= dx) { err += dx; y += sy; }
    }
}

} // namespace

PageFonts::PageFonts(const QString& dataFolder)
{
    QString symbolFamily = QStringLiteral("PitagorasSymbol");
    const QDir dir(dataFolder);
    for (const QString& name : dir.entryList(QDir::Files)) {
        if (name.compare(QStringLiteral("PIT-SMB.TTF"), Qt::CaseInsensitive) != 0) continue;
        const int id = QFontDatabase::addApplicationFont(dir.filePath(name));
        const QStringList fams = QFontDatabase::applicationFontFamilies(id);
        if (!fams.isEmpty()) {
            symbolFamily = fams.first();
            symbolLoaded_ = true;
        }
    }
    const std::array<SizedFont, 3> sized = {sizedFont(kArialFaces, 16, 6, false),
                                            sizedFont(kArialFaces, 14, 5, false),
                                            sizedFont({symbolFamily}, 19, 7, true)};
    for (const auto f : {pit::FontId::Base, pit::FontId::Small, pit::FontId::Symbol}) {
        fonts_[index(f)] = sized[index(f)].font;
        widths_[index(f)] = sized[index(f)].widths;
    }
}

int PageFonts::height(pit::FontId f) const { return cell_[index(f)]; }

int PageFonts::width(pit::FontId f, unsigned char c) const { return widths_[index(f)][c]; }

QString PageFonts::decode(pit::FontId f, const std::string& bytes)
{
    if (f == pit::FontId::Symbol) {
        QString s;
        for (const char c : bytes) s += QChar(0xF000 + static_cast<unsigned char>(c));
        return s;
    }
    const auto* p = reinterpret_cast<const std::uint8_t*>(bytes.data());
    return QString::fromStdString(pit::cp1250_to_utf8(pit::ByteView(p, bytes.size())));
}

void paintOps(QPainter& p, const PageFonts& fonts, const std::vector<pit::DrawOp>& ops)
{
    p.save();
    p.setRenderHint(QPainter::Antialiasing, false);
    p.setRenderHint(QPainter::TextAntialiasing, true);
    for (const auto& op : ops) {
        const QColor color(op.color.r, op.color.g, op.color.b);
        switch (op.kind) {
        case pit::DrawOp::Kind::Text: {
            const QFont& f = fonts.font(op.font);
            p.setFont(f);
            p.setPen(color);
            // GDI places the cell's top-left corner; Qt draws on the baseline.
            const int baseline = op.points[1] + QFontMetrics(f).ascent();
            p.drawText(op.points[0], baseline, PageFonts::decode(op.font, op.text));
            break;
        }
        case pit::DrawOp::Kind::Polyline: {
            // GDI LineTo leaves out the last point; draw each segment without its end pixel.
            p.setPen(QPen(color, 0));
            QPolygon poly;
            for (std::size_t i = 0; i + 1 < op.points.size(); i += 2)
                poly << QPoint(op.points[i], op.points[i + 1]);
            int phase = 0;
            for (int i = 0; i + 1 < poly.size(); ++i) {
                const QPoint a = poly[i], b = poly[i + 1];
                if (a == b) continue;
                if (op.dotted) {
                    dottedLine(p, a, b, phase);
                    continue;
                }
                const QPoint d((b.x() > a.x()) - (b.x() < a.x()), (b.y() > a.y()) - (b.y() < a.y()));
                p.drawLine(a, b - d);
            }
            break;
        }
        case pit::DrawOp::Kind::Rect: {
            const int l = op.points[0], t = op.points[1], r = op.points[2], b = op.points[3];
            p.fillRect(QRect(QPoint(l, t), QPoint(r - 1, b - 1)), color);
            break;
        }
        case pit::DrawOp::Kind::Ellipse:
        case pit::DrawOp::Kind::Hatch: {
            // GDI Ellipse and Rectangle cover left..right-1, top..bottom-1, outline included.
            const QRect box = QRect(QPoint(op.points[0], op.points[1]), QPoint(op.points[2], op.points[3]))
                                  .normalized()
                                  .adjusted(0, 0, -2, -2);
            p.setPen(QPen(Qt::black, 0));
            if (op.kind == pit::DrawOp::Kind::Hatch) {
                p.setBrush(QBrush(Qt::black, Qt::BDiagPattern));
                p.drawRect(box);
            } else {
                p.setBrush(op.filled ? QBrush(QColor(op.fill.r, op.fill.g, op.fill.b)) : QBrush());
                p.drawEllipse(box);
            }
            p.setBrush(QBrush());
            break;
        }
        case pit::DrawOp::Kind::Pixel:
            p.setPen(QPen(color, 0));
            p.drawPoint(op.points[0], op.points[1]);
            break;
        case pit::DrawOp::Kind::Clip:
            if (op.points.size() == 4)
                p.setClipRect(QRect(QPoint(op.points[0], op.points[1]), QPoint(op.points[2] - 1, op.points[3] - 1)));
            else
                p.setClipping(false);
            break;
        }
    }
    p.restore();
}
