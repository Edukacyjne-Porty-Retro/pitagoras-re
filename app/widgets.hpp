#pragma once

// Drawing pieces shared by the port's windows, with the colours measured on the original's screens
// (docs/ui.md#window-anatomy). They are what Wine draws for the original; slice 6 (the BWCC look)
// may replace some of them.

#include <functional>

#include <QAbstractButton>
#include <QPushButton>
#include <QColor>
#include <QFont>
#include <QImage>
#include <QRect>
#include <QTimer>
#include <QWidget>

class QPainter;
class QWheelEvent;

namespace ui {

inline const QColor kFace(192, 192, 192);
inline const QColor kWhite(255, 255, 255);
inline const QColor kLight(227, 227, 227);
inline const QColor kButton(245, 245, 245);
inline const QColor kShadow(166, 166, 166);
inline const QColor kDark(106, 106, 106);
inline const QColor kGroove(120, 120, 120);
inline const QColor kBorder(158, 158, 158);
inline const QColor kCaption(50, 150, 250);
inline const QColor kSelection(48, 150, 250);

// Arial at a pixel size, without antialiasing (the original's text is GDI's).
QFont font(int pixels, bool bold = false);

// The 4-pixel frame of the inner windows (style 54840000), outside to inside:
// top-left 227, 255, 255, 245; bottom-right 106, 166, 255, 245.
void thickFrame(QPainter& p, const QRect& outer);

// A sunken line pair: top and left in `dark`, bottom and right white, around r (outside it).
void sunken(QPainter& p, const QRect& r, const QColor& dark = kGroove);

// An etched rectangle: a 120 rectangle at r and a white one 1 pixel lower right.
void etched(QPainter& p, const QRect& r);

// A result bar as the original's bar windows draw it (docs/results.md#bars): `window` is the bar's
// child window; a sunken edge on its outer pixels, a cyan block value × (width − 2) / 100 wide with a
// black outline, a white top-left and a darker bottom-right line inside, and "N %" centred.
void drawResultBar(QPainter& p, const QRect& window, int value);

// A text button (OK, Anuluj, Pomoc, Usuń, Wskazówka): a standard Windows button in the original, so
// the platform's own Qt button here, with its caption in the System font (systemfont.hpp) as
// Win16 draws it in a button that was given no font (docs/ui.md#standard-controls).
class PushButton : public QPushButton {
    Q_OBJECT
public:
    PushButton(const QString& text, QWidget* parent);
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent*) override;
};

// A button that shows one bitmap, and another one while it is held down or checked; `border`
// draws a 1-pixel frame of that colour around the bitmap (the button is then 2 pixels larger).
class BitmapButton : public QAbstractButton {
    Q_OBJECT
public:
    BitmapButton(QImage up, QImage down, QWidget* parent, QColor border = QColor());
    void setImages(QImage up, QImage down);
    void setBorder(const QColor& c);
    // The tip shown 504 ms after the pointer enters an enabled button, once per entry, until it
    // leaves (docs/ui.md#tooltips); empty for none.
    void setTip(const QString& text) { tip_ = text; }
    const QString& tip() const { return tip_; }
    // Lets Tab reach the button in a dialog, where it then shows a dotted frame (docs/ui.md#keyboard).
    void setTabStop() { setFocusPolicy(Qt::TabFocus); }

protected:
    void paintEvent(QPaintEvent*) override;
    void changeEvent(QEvent*) override;
    void enterEvent(QEnterEvent*) override;
    void leaveEvent(QEvent*) override;

private:
    QImage up_, down_, disabled_;
    QColor border_;
    QString tip_;
    QTimer tipTimer_;
};

// Shows a tip as the original's: a yellow box with a 1-pixel 158 border, black Arial text, at the
// pointer + (7, 7); hideTip() removes it.
// Keyboard of the original's windows (docs/ui.md#keyboard): they are plain windows, not dialogs, so
// Escape and Tab do nothing and Return only reaches the few widgets that handle it. The port lets
// Escape and Tab through in its dialogs (QDialog), a convenience of its own. `useOriginalKeys`
// marks a top-level window; `takesReturn` marks a widget that receives Return (it then propagates as
// usual, e.g. from the chooser's list to its OK button). `installOriginalKeys` installs the filter
// on the application once.
void useOriginalKeys(QWidget* window);
void takesReturn(QWidget* widget);
// Return on `widget` runs `action` (and goes no further).
void onReturn(QWidget* widget, std::function<void()> action);
void installOriginalKeys();

// The lines a wheel event scrolls down (up when negative), by the platform's lines per notch. `rest`
// carries the parts of a line fine wheels and touchpads send, between events.
int wheelLines(const QWheelEvent& e, int& rest);

void showTip(const QString& text, const QPoint& globalPointer);
void hideTip();
QWidget* tipWidget();  // the tip window, or null (screen tests)

// A disabled button's bitmap as the exercise window shows it: white and face pixels stay, every
// other pixel only where x + y is even, face elsewhere [obs].
QImage dotted(const QImage& img);

} // namespace ui
