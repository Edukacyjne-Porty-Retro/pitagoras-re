#include "widgets.hpp"

#include <algorithm>

#include "systemfont.hpp"

#include <QCursor>
#include <QIcon>
#include <QStyleOptionButton>
#include <QStylePainter>
#include <QEnterEvent>
#include <QApplication>
#include <QDialog>
#include <QEvent>
#include <QKeyEvent>
#include <QWheelEvent>
#include <QPainter>
#include <QPointer>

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

void drawResultBar(QPainter& p, const QRect& window, int value)
{
    const QRect inner = window.adjusted(1, 1, -1, -1);
    sunken(p, inner);
    const int x = window.left(), y = window.top(), h = window.height();
    // Rectangle(1, 1, right, h − 1) with the black pen and a cyan brush [obs: work/m6w].
    const int right = std::clamp(value, 0, 100) * (window.width() - 2) / 100;
    if (right > 1) {
        p.fillRect(QRect(x + 1, y + 1, right - 1, h - 2), QColor(0, 255, 255));
        p.setPen(Qt::black);
        p.drawRect(QRect(x + 1, y + 1, right - 2, h - 3));
        // The dark edges first, then the white ones over them. At 1 % (right = 2) the dark line
        // lies on x = 1 and the white one on x = 2, outside the bar [obs: work/m6w/e1.png].
        const int dark = std::max(right - 2, 1);
        p.setPen(QColor(0, 191, 191));
        p.drawLine(x + dark, y + 2, x + dark, y + h - 3);
        if (dark >= 3) p.drawLine(x + 3, y + h - 3, x + dark, y + h - 3);
        p.setPen(kWhite);
        if (right - 2 >= 2) p.drawLine(x + 2, y + 2, x + right - 2, y + 2);
        p.drawLine(x + 2, y + 2, x + 2, y + h - 3);
    }
    p.setPen(Qt::black);
    p.setFont(font(13));
    p.drawText(inner.translated(1, 0), Qt::AlignCenter, QString::number(value) + QStringLiteral(" %"));
}

PushButton::PushButton(const QString& text, QWidget* parent) : QPushButton(text, parent)
{
    setFocusPolicy(Qt::StrongFocus);
}

QSize PushButton::sizeHint() const
{
    const SystemFont& f = SystemFont::instance();
    return QSize(f.width(text()) + 24, f.height() + 10);
}

void PushButton::paintEvent(QPaintEvent*)
{
    // The style's own button without its label, then the caption centred in the System font.
    QStylePainter p(this);
    QStyleOptionButton opt;
    initStyleOption(&opt);
    opt.text.clear();
    opt.icon = QIcon();
    // Return presses no button in these windows, so only the focused one is marked, not Qt's default.
    if (!hasFocus()) opt.features &= ~QStyleOptionButton::DefaultButton;
    p.drawControl(QStyle::CE_PushButton, opt);
    const SystemFont& f = SystemFont::instance();
    const QRect r = style()->subElementRect(QStyle::SE_PushButtonContents, &opt, this);
    int x = r.left() + (r.width() - f.width(text())) / 2;
    int y = r.top() + (r.height() - f.height()) / 2;
    if (isDown() || isChecked()) {
        x += style()->pixelMetric(QStyle::PM_ButtonShiftHorizontal, &opt, this);
        y += style()->pixelMetric(QStyle::PM_ButtonShiftVertical, &opt, this);
    }
    f.draw(p, x, y, text(), palette().color(isEnabled() ? QPalette::Active : QPalette::Disabled, QPalette::ButtonText));
}

BitmapButton::BitmapButton(QImage up, QImage down, QWidget* parent, QColor border)
    : QAbstractButton(parent), border_(border)
{
    setFocusPolicy(Qt::NoFocus);
    setImages(std::move(up), std::move(down));
    tipTimer_.setSingleShot(true);
    tipTimer_.setInterval(504);  // SetTimer 0x113 [code 10a0:57f3]
    connect(&tipTimer_, &QTimer::timeout, this, [this] {
        if (isEnabled() && underMouse() && !tip_.isEmpty()) showTip(tip_, QCursor::pos());
    });
}

void BitmapButton::enterEvent(QEnterEvent* e)
{
    tipTimer_.start();
    QAbstractButton::enterEvent(e);
}

void BitmapButton::leaveEvent(QEvent* e)
{
    tipTimer_.stop();
    hideTip();
    QAbstractButton::leaveEvent(e);
}

namespace {

// The tip window [code 10a0:16fb]: WS_POPUP | WS_BORDER, GetTextExtent + 10 wide and 18 high, its
// font CreateFont(16, 6, ..., "Arial CE") [code 1000:63aa]; Arial at 14 pixels has that 16-pixel
// cell, and the width 6 is its average character width, so the font is stretched to it. Text 5
// pixels from the outer left edge [obs: "wstaw potęgę", 89 x 18].
QFont tipFont()
{
    QFont f = ui::font(14);
    const int avg = QFontMetrics(f).averageCharWidth();
    if (avg > 0) f.setStretch(qBound(50, 600 / avg, 200));
    return f;
}

class TipWindow : public QWidget {
public:
    TipWindow() : QWidget(nullptr, Qt::ToolTip | Qt::FramelessWindowHint) { setAttribute(Qt::WA_ShowWithoutActivating); }
    void setText(const QString& t)
    {
        text_ = t;
        const QFontMetrics fm(tipFont());
        resize(fm.horizontalAdvance(t) + 10, 18);
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.fillRect(rect(), QColor(255, 255, 0));
        p.setPen(kBorder);
        p.drawRect(rect().adjusted(0, 0, -1, -1));
        p.setPen(Qt::black);
        p.setFont(tipFont());
        const QFontMetrics fm(p.font());
        p.drawText(5, 1 + fm.ascent(), text_);
    }

private:
    QString text_;
};

QPointer<TipWindow> tipWindow;

}  // namespace

void showTip(const QString& text, const QPoint& globalPointer)
{
    if (!tipWindow) tipWindow = new TipWindow;
    tipWindow->setText(text);
    tipWindow->move(globalPointer + QPoint(7, 7));
    tipWindow->show();
    tipWindow->raise();
}

QWidget* tipWidget()
{
    return tipWindow;
}

void hideTip()
{
    if (tipWindow) tipWindow->hide();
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
    if (hasFocus()) {
        p.setPen(Qt::white);
        p.drawRect(rect().adjusted(1, 1, -2, -2));
        p.setPen(QPen(Qt::black, 1, Qt::DotLine));
        p.drawRect(rect().adjusted(1, 1, -2, -2));
    }
}

} // namespace ui

namespace ui {

namespace {

class OriginalKeys : public QObject {
public:
    using QObject::QObject;

protected:
    bool eventFilter(QObject* obj, QEvent* e) override
    {
        if (e->type() != QEvent::KeyPress && e->type() != QEvent::ShortcutOverride) return false;
        auto* w = qobject_cast<QWidget*>(obj);
        if (!w || !w->window()->property("pitOriginalKeys").toBool()) return false;
        const int key = static_cast<QKeyEvent*>(e)->key();
        bool eat = (key == Qt::Key_Escape || key == Qt::Key_Tab || key == Qt::Key_Backtab) &&
                   !qobject_cast<QDialog*>(w->window());
        if (key == Qt::Key_Return || key == Qt::Key_Enter) {
            eat = true;
            for (QWidget* p = w; p; p = p->isWindow() ? nullptr : p->parentWidget())
                if (p->property("pitTakesReturn").toBool()) eat = false;
        }
        return eat && e->type() == QEvent::KeyPress;
    }
};

}  // namespace

void useOriginalKeys(QWidget* window) { window->setProperty("pitOriginalKeys", true); }

void takesReturn(QWidget* widget) { widget->setProperty("pitTakesReturn", true); }

void onReturn(QWidget* widget, std::function<void()> action)
{
    struct Filter : QObject {
        std::function<void()> action;
        bool eventFilter(QObject*, QEvent* e) override
        {
            if (e->type() != QEvent::KeyPress) return false;
            const int key = static_cast<QKeyEvent*>(e)->key();
            if (key != Qt::Key_Return && key != Qt::Key_Enter) return false;
            action();
            return true;
        }
    };
    auto* f = new Filter;
    f->setParent(widget);
    f->action = std::move(action);
    widget->installEventFilter(f);
    takesReturn(widget);
}

int wheelLines(const QWheelEvent& e, int& rest)
{
    constexpr int kNotch = 120;
    const int delta = -e.angleDelta().y() * QApplication::wheelScrollLines();
    if ((delta < 0) != (rest < 0)) rest = 0;  // turned back
    rest += delta;
    const int lines = rest / kNotch;
    rest -= lines * kNotch;
    return lines;
}

void installOriginalKeys()
{
    static OriginalKeys* filter = nullptr;
    if (!filter) {
        filter = new OriginalKeys(qApp);
        qApp->installEventFilter(filter);
    }
}

}  // namespace ui
