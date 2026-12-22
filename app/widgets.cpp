#include "widgets.hpp"

#include <QEvent>
#include <QPainter>

namespace ui {

QFont font(int pixels, bool bold)
{
    QFont f(QStringLiteral("Arial"));
    f.setPixelSize(pixels);
    f.setBold(bold);
    f.setStyleStrategy(QFont::NoAntialias);
    // Whole-pixel advances, as GDI's (docs/render.md#fonts).
    f.setHintingPreference(QFont::PreferFullHinting);
    return f;
}

namespace {

void lines(QPainter& p, const QRect& r, const QColor& tl, const QColor& br)
{
    p.setPen(tl);
    p.drawLine(r.left(), r.top(), r.right(), r.top());
    p.drawLine(r.left(), r.top(), r.left(), r.bottom());
    p.setPen(br);
    p.drawLine(r.left(), r.bottom(), r.right(), r.bottom());
    p.drawLine(r.right(), r.top(), r.right(), r.bottom());
}

} // namespace

void thickFrame(QPainter& p, const QRect& outer)
{
    const QColor tl[4] = {kLight, kWhite, kWhite, kButton};
    const QColor br[4] = {kDark, kShadow, kWhite, kButton};
    for (int i = 0; i < 4; ++i) lines(p, outer.adjusted(i, i, -i, -i), tl[i], br[i]);
}

void sunken(QPainter& p, const QRect& r, const QColor& dark)
{
    lines(p, r.adjusted(-1, -1, 1, 1), dark, kWhite);
}

void etched(QPainter& p, const QRect& r)
{
    p.setPen(kWhite);
    p.drawRect(r.translated(1, 1));
    p.setPen(kGroove);
    p.drawRect(r);
}

PushButton::PushButton(const QString& text, QWidget* parent) : QAbstractButton(parent)
{
    setText(text);
    setFont(ui::font(13, true));
    setFocusPolicy(Qt::StrongFocus);
}

void PushButton::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    const QRect r = rect();
    p.fillRect(r, kButton);
    if (isDown()) {
        lines(p, r, kDark, kWhite);
        lines(p, r.adjusted(1, 1, -1, -1), kShadow, kLight);
    } else {
        lines(p, r, kWhite, kDark);
        lines(p, r.adjusted(1, 1, -1, -1), kLight, kShadow);
    }
    p.setPen(isEnabled() ? Qt::black : kShadow);
    p.drawText(r.translated(isDown() ? 1 : 0, isDown() ? 1 : 0), Qt::AlignCenter, text());
}

BitmapButton::BitmapButton(QImage up, QImage down, QWidget* parent, QColor border)
    : QAbstractButton(parent), border_(border)
{
    setFocusPolicy(Qt::NoFocus);
    setImages(std::move(up), std::move(down));
}

QImage dotted(const QImage& img)
{
    QImage out = img.convertToFormat(QImage::Format_RGB32);
    const QRgb face = kFace.rgb(), white = kWhite.rgb();
    for (int y = 0; y < out.height(); ++y)
        for (int x = 0; x < out.width(); ++x) {
            const QRgb c = out.pixel(x, y) | 0xff000000u;
            if (c != face && c != white && (x + y) % 2 != 0) out.setPixel(x, y, face);
        }
    return out;
}

void BitmapButton::setBorder(const QColor& c)
{
    border_ = c;
    update();
}

void BitmapButton::changeEvent(QEvent* e)
{
    if (e->type() == QEvent::EnabledChange) update();
    QAbstractButton::changeEvent(e);
}

void BitmapButton::setImages(QImage up, QImage down)
{
    up_ = std::move(up);
    down_ = std::move(down);
    disabled_ = up_.isNull() ? QImage() : dotted(up_);
    const int extra = border_.isValid() ? 2 : 0;
    setFixedSize(up_.size() + QSize(extra, extra));
    update();
}

void BitmapButton::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    const QImage& img = !isEnabled() && !disabled_.isNull()          ? disabled_
                        : (isDown() || isChecked()) && !down_.isNull() ? down_
                                                                       : up_;
    if (border_.isValid()) {
        p.setPen(border_);
        p.drawRect(rect().adjusted(0, 0, -1, -1));
        p.drawImage(1, 1, img);
    } else {
        p.drawImage(0, 0, img);
    }
}

} // namespace ui
