#include "pagepainter.hpp"

#include "pit/cp1250.hpp"

#include <QDir>
#include <QFile>
#include <QFontDatabase>
#include <QPainter>
#include <QPolygon>

#include <cstdlib>

namespace {

// The faces tried for Arial CE, in order: Arial itself, then metric-compatible substitutes.
const QStringList kArialFaces = {QStringLiteral("Arial"), QStringLiteral("Liberation Sans"),
                                 QStringLiteral("Arimo")};

// A font whose ascent + descent is the GDI cell height and whose average width is the requested
// CreateFont width, as near as whole pixel sizes allow.
QFont sizedFont(const QStringList& families, int cell, int avgWidth)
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
    const int natural = QFontMetrics(f).averageCharWidth();
    if (natural > 0 && avgWidth > 0 && natural != avgWidth)
        f.setStretch(qBound(50, 100 * avgWidth / natural, 200));
    return f;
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
    fonts_[index(pit::FontId::Base)] = sizedFont(kArialFaces, 16, 6);
    fonts_[index(pit::FontId::Small)] = sizedFont(kArialFaces, 14, 5);
    fonts_[index(pit::FontId::Symbol)] = sizedFont({symbolFamily}, 19, 7);

    for (const auto f : {pit::FontId::Base, pit::FontId::Small, pit::FontId::Symbol}) {
        const QFontMetrics m(fonts_[index(f)]);
        for (int c = 0; c < 256; ++c) {
            const QString s = decode(f, std::string(1, static_cast<char>(c)));
            widths_[index(f)][static_cast<std::size_t>(c)] = s.isEmpty() ? 0 : m.horizontalAdvance(s);
        }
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
