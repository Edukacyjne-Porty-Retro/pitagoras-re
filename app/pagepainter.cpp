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
#include <utility>

namespace {

// The faces tried for Arial CE, in order: Arial itself, then metric-compatible substitutes.
const QStringList kArialFaces = {QStringLiteral("Arial"), QStringLiteral("Liberation Sans"),
                                 QStringLiteral("Arimo")};

unsigned be16(const QByteArray& t, int at)
{
    return (static_cast<unsigned char>(t[at]) << 8) | static_cast<unsigned char>(t[at + 1]);
}

// A font as CreateFont(cell, avgWidth) gives it (docs/render.md#fonts): the pixels per em, the
// ascent (baseline below the cell top) and the advance width of each byte.
//  - ppem: from the font's VDMX table, the record for the 1:1 aspect ratio whose
//    yMax - yMin equals the cell, else the last record below it; without one,
//    round(unitsPerEm * cell / (winAscent + winDescent)), less one if that overshoots the cell.
//  - ascent: that record's yMax, else round(winAscent * ppem / unitsPerEm).
//  - advance: the advance width (hmtx) scaled to ppem in 26.6 fixed point, rounded, then rounded
//    to whole pixels; then scaled by avgWidth / round(xAvgCharWidth * ppem / unitsPerEm)
//    (1 for the program's three fonts) and truncated.
struct SizedFont {
    QFont font;
    int ascent = 0;
    std::array<int, 256> widths{};
};

int s16(const QByteArray& t, int at) { return static_cast<std::int16_t>(be16(t, at)); }

// Rounded a * b / c for non-negative values, as FreeType's FT_MulDiv / FT_MulFix round.
long long mulDiv(long long a, long long b, long long c) { return (a * b + c / 2) / c; }

// The VDMX lookup; returns {ppem, yMax} or {0, 0}.
std::pair<int, int> vdmxPpem(const QByteArray& vdmx, int cell)
{
    if (vdmx.size() < 6) return {0, 0};
    const int ratios = static_cast<int>(be16(vdmx, 4));
    for (int i = 0; i < ratios; ++i) {
        const int r = 6 + 4 * i;
        if (r + 4 > vdmx.size()) return {0, 0};
        const auto charset = static_cast<unsigned char>(vdmx[r]), x = static_cast<unsigned char>(vdmx[r + 1]),
                   y0 = static_cast<unsigned char>(vdmx[r + 2]), y1 = static_cast<unsigned char>(vdmx[r + 3]);
        if (!charset) continue;
        if (!((x == 0 && y0 == 0 && y1 == 0) || (x == 1 && y0 <= 1 && y1 >= 1))) continue;
        const int offsetAt = 6 + 4 * ratios + 2 * i;
        if (offsetAt + 2 > vdmx.size()) return {0, 0};
        const int g = static_cast<int>(be16(vdmx, offsetAt));
        if (g + 4 > vdmx.size()) return {0, 0};
        const int recs = static_cast<int>(be16(vdmx, g));
        int prevPpem = 0, prevMax = 0;
        for (int k = 0; k < recs && g + 4 + 6 * (k + 1) <= vdmx.size(); ++k) {
            const int at = g + 4 + 6 * k;
            const int ppem = static_cast<int>(be16(vdmx, at)), yMax = s16(vdmx, at + 2), yMin = s16(vdmx, at + 4);
            if (yMax - yMin == cell) return {ppem, yMax};
            if (yMax - yMin > cell) return {prevPpem, prevMax};
            prevPpem = ppem;
            prevMax = yMax;
        }
        return {0, 0};
    }
    return {0, 0};
}

SizedFont sizedFont(const QStringList& families, int cell, int avgWidth, bool symbol)
{
    QFont f;
    f.setFamilies(families);
    f.setHintingPreference(QFont::PreferFullHinting);
    f.setStyleStrategy(QFont::StyleStrategy(QFont::NoFontMerging | QFont::NoAntialias));
    f.setPixelSize(cell);
    const QRawFont raw = QRawFont::fromFont(f);
    const QByteArray os2 = raw.fontTable("OS/2"), head = raw.fontTable("head"), hhea = raw.fontTable("hhea"),
                     hmtx = raw.fontTable("hmtx");
    SizedFont out;
    const long long upm = head.size() >= 20 ? be16(head, 18) : 0;
    if (upm == 0 || os2.size() < 78) {  // not a TrueType font we can read: Qt's own metrics
        out.font = f;
        out.ascent = QFontMetrics(f).ascent();
        for (int c = 0; c < 256; ++c)
            out.widths[static_cast<std::size_t>(c)] = QFontMetrics(f).horizontalAdvance(
                PageFonts::decode(symbol ? pit::FontId::Symbol : pit::FontId::Base, std::string(1, static_cast<char>(c))));
        return out;
    }
    const long long winAscent = be16(os2, 74), winDescent = be16(os2, 76), xAvg = s16(os2, 2);
    auto [ppem, ascent] = vdmxPpem(raw.fontTable("VDMX"), cell);
    if (ppem == 0) {
        const long long units = winAscent + winDescent > 0 ? winAscent + winDescent : upm;
        ppem = static_cast<int>(mulDiv(upm, cell, units));
        if (ppem > 1 && mulDiv(units, ppem, upm) > cell) --ppem;
        ascent = static_cast<int>(mulDiv(winAscent, ppem, upm));
    }
    ppem = std::max(ppem, 1);
    const long long tmAve = std::max(1LL, mulDiv(xAvg, ppem, upm));
    const double ratio = avgWidth > 0 ? static_cast<double>(avgWidth) / static_cast<double>(tmAve) : 1.0;
    f.setPixelSize(ppem);
    if (std::abs(ratio - 1) > 1e-9) f.setStretch(qBound(50, static_cast<int>(std::lround(100 * ratio)), 200));
    out.font = f;
    out.ascent = ascent;

    // hhea: numberOfHMetrics at 34; hmtx: (advance, lsb) pairs, the last advance repeating.
    const unsigned metrics = hhea.size() >= 36 ? be16(hhea, 34) : 0;
    for (int c = 0; c < 256; ++c) {
        const QString s = PageFonts::decode(symbol ? pit::FontId::Symbol : pit::FontId::Base,
                                            std::string(1, static_cast<char>(c)));
        if (s.isEmpty() || metrics == 0) continue;
        const QList<quint32> glyphs = raw.glyphIndexesForString(s);
        if (glyphs.isEmpty() || glyphs[0] == 0) continue;
        const int at = 4 * static_cast<int>(std::min<quint32>(glyphs[0], metrics - 1));
        if (at + 2 > hmtx.size()) continue;
        const long long a26 = mulDiv(be16(hmtx, at), 64LL * ppem, upm);
        long long px26 = (a26 + 32) & ~63LL;
        if (std::abs(ratio - 1) > 1e-9) px26 = std::llround(static_cast<double>(px26) * ratio);
        out.widths[static_cast<std::size_t>(c)] = static_cast<int>(px26 >> 6);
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
        ascent_[index(f)] = sized[index(f)].ascent;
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

void paintOps(QPainter& p, const PageFonts& fonts, const std::vector<pit::DrawOp>& ops,
              const std::function<QImage(const QString&)>& bitmaps)
{
    p.save();
    p.setRenderHint(QPainter::Antialiasing, false);
    p.setRenderHint(QPainter::TextAntialiasing, false);
    for (const auto& op : ops) {
        const QColor color(op.color.r, op.color.g, op.color.b);
        switch (op.kind) {
        case pit::DrawOp::Kind::Text: {
            const QFont& f = fonts.font(op.font);
            p.setFont(f);
            p.setPen(color);
            // GDI places the cell's top-left corner; Qt draws on the baseline.
            const int baseline = op.points[1] + fonts.ascent(op.font);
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
                const QColor fill(op.fill.r, op.fill.g, op.fill.b);
                if (op.filled) {
                    // Filled like GDI: every pixel whose centre lies inside the ellipse inscribed in
                    // left..right-1, top..bottom-1 (a 4 x 4 point is .##. #### #### .##.) [obs].
                    const QRect cover = box.adjusted(0, 0, 1, 1);
                    const double cx = cover.left() + (cover.width() - 1) / 2.0;
                    const double cy = cover.top() + (cover.height() - 1) / 2.0;
                    const double rx = cover.width() / 2.0, ry = cover.height() / 2.0;
                    for (int y = cover.top(); y <= cover.bottom(); ++y) {
                        const double dy = (y - cy) / ry;
                        if (dy * dy > 1) continue;
                        const double dx = rx * std::sqrt(1 - dy * dy);
                        const int x0 = static_cast<int>(std::ceil(cx - dx)), x1 = static_cast<int>(std::floor(cx + dx));
                        if (x0 <= x1) p.fillRect(QRect(x0, y, x1 - x0 + 1, 1), fill);
                    }
                    if (fill == QColor(Qt::black)) break;
                }
                p.drawEllipse(box);
            }
            p.setBrush(QBrush());
            break;
        }
        case pit::DrawOp::Kind::Pixel:
            p.setPen(QPen(color, 0));
            p.drawPoint(op.points[0], op.points[1]);
            break;
        case pit::DrawOp::Kind::Bitmap:
            if (bitmaps) p.drawImage(op.points[0], op.points[1], bitmaps(QString::fromStdString(op.text)));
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
