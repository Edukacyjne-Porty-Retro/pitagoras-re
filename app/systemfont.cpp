#include "systemfont.hpp"

#include "pit/bytes.hpp"
#include "pit/cp1250.hpp"
#include "pit/ne.hpp"

#include <QFile>
#include <QHash>
#include <QImage>
#include <QPainter>

namespace {

constexpr std::uint16_t kRtFont = 0x8008;  // RT_FONT with the integer-type bit

std::uint16_t u16(const std::uint8_t* d, std::size_t pos)
{
    return static_cast<std::uint16_t>(d[pos] | d[pos + 1] << 8);
}

std::uint32_t u32(const std::uint8_t* d, std::size_t pos)
{
    return u16(d, pos) | static_cast<std::uint32_t>(u16(d, pos + 2)) << 16;
}

SystemFont loadBundled()
{
    SystemFont font;
    QFile f(QStringLiteral(":/fonts/vgasyse.fon"));
    if (!f.open(QIODevice::ReadOnly)) return font;
    const QByteArray bytes = f.readAll();
    const pit::ByteView d(reinterpret_cast<const std::uint8_t*>(bytes.constData()),
                          static_cast<std::size_t>(bytes.size()));
    try {
        const pit::NeModule m = pit::parse_ne(d);
        for (const pit::NeResource& r : m.resources) {
            if (r.type_id != kRtFont) continue;
            const pit::ByteView fnt = pit::ne_resource_data(d, r);
            if (font.load(fnt.data(), fnt.size())) break;
        }
    } catch (const std::exception&) {
    }
    return font;
}

}  // namespace

const SystemFont& SystemFont::instance()
{
    static const SystemFont font = loadBundled();
    return font;
}

bool SystemFont::load(const std::uint8_t* d, std::size_t size)
{
    // The FNT header: version at 0, ascent 74, pixel height 88, first/last/default characters
    // 95-97; the character table follows at 118 (2.0: width, 16-bit offset) or 148 (3.0: width,
    // 32-bit offset), last - first + 2 entries. A glyph is stored column strip by column strip,
    // each strip 8 pixels wide and `height` bytes tall.
    if (size < 118) return false;
    const std::uint16_t version = u16(d, 0);
    if (version != 0x200 && version != 0x300) return false;
    const int height = u16(d, 88);
    const int first = d[95], last = d[96];
    const bool v3 = version == 0x300;
    const std::size_t table = v3 ? 148 : 118, entry = v3 ? 6 : 4;
    if (last < first || height <= 0 || table + entry * static_cast<std::size_t>(last - first + 1) > size) return false;
    std::vector<Glyph> glyphs;
    for (int c = first; c <= last; ++c) {
        const std::size_t e = table + entry * static_cast<std::size_t>(c - first);
        Glyph g;
        g.width = u16(d, e);
        const std::size_t off = v3 ? u32(d, e + 2) : u16(d, e + 2);
        const int strips = (g.width + 7) / 8;
        if (off + static_cast<std::size_t>(strips * height) > size) return false;
        g.rows.assign(static_cast<std::size_t>(strips * height), 0);
        for (int s = 0; s < strips; ++s)
            for (int y = 0; y < height; ++y)
                g.rows[static_cast<std::size_t>(y * strips + s)] = d[off + static_cast<std::size_t>(s * height + y)];
        glyphs.push_back(std::move(g));
    }
    height_ = height;
    ascent_ = u16(d, 74);
    first_ = first;
    last_ = last;
    default_ = first + d[97];
    glyphs_ = std::move(glyphs);
    return true;
}

const SystemFont::Glyph* SystemFont::glyph(std::uint8_t c) const
{
    int i = c;
    if (i < first_ || i > last_) i = default_;
    if (i < first_ || i > last_) return nullptr;
    return &glyphs_[static_cast<std::size_t>(i - first_)];
}

int SystemFont::width(const QString& text) const
{
    int w = 0;
    for (const std::uint8_t c : toCodePage1250(text))
        if (const Glyph* g = glyph(c)) w += g->width;
    return w;
}

int SystemFont::capitalTop() const
{
    const Glyph* g = glyph('H');
    if (!g) return 0;
    const int strips = (g->width + 7) / 8;
    for (int y = 0; y < height_; ++y)
        for (int s = 0; s < strips; ++s)
            if (g->rows[static_cast<std::size_t>(y * strips + s)]) return y;
    return 0;
}

int SystemFont::inkLeft(QChar c) const
{
    const std::vector<std::uint8_t> b = toCodePage1250(QString(c));
    const Glyph* g = glyph(b.front());
    if (!g) return 0;
    const int strips = (g->width + 7) / 8;
    for (int x = 0; x < g->width; ++x)
        for (int y = 0; y < height_; ++y)
            if (g->rows[static_cast<std::size_t>(y * strips + x / 8)] & (0x80 >> (x % 8))) return x;
    return 0;
}

void SystemFont::draw(QPainter& p, int x, int top, const QString& text, const QColor& color) const
{
    const int w = width(text);
    if (w <= 0 || height_ <= 0) return;
    QImage img(w, height_, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    const QRgb ink = color.rgba();
    int gx = 0;
    for (const std::uint8_t c : toCodePage1250(text)) {
        const Glyph* g = glyph(c);
        if (!g) continue;
        const int strips = (g->width + 7) / 8;
        for (int y = 0; y < height_; ++y)
            for (int px = 0; px < g->width; ++px)
                if (g->rows[static_cast<std::size_t>(y * strips + px / 8)] & (0x80 >> (px % 8)))
                    img.setPixel(gx + px, y, ink);
        gx += g->width;
    }
    p.drawImage(x, top, img);
}

std::vector<std::uint8_t> toCodePage1250(const QString& text)
{
    static const QHash<char16_t, std::uint8_t> table = [] {
        QHash<char16_t, std::uint8_t> t;
        for (int b = 0x80; b < 0x100; ++b) {
            const std::string_view u = pit::cp1250_char(static_cast<std::uint8_t>(b));
            const QString s = QString::fromUtf8(u.data(), static_cast<qsizetype>(u.size()));
            if (s.size() == 1) t.insert(s[0].unicode(), static_cast<std::uint8_t>(b));
        }
        return t;
    }();
    std::vector<std::uint8_t> out;
    out.reserve(static_cast<std::size_t>(text.size()));
    for (const QChar ch : text) {
        const char16_t u = ch.unicode();
        if (u < 0x80) out.push_back(static_cast<std::uint8_t>(u));
        else out.push_back(table.value(u, static_cast<std::uint8_t>('?')));
    }
    return out;
}
