#include "exercisewindow.hpp"

#include "exeresources.hpp"
#include "helpwindow.hpp"
#include "pagelayout.hpp"
#include "pagepainter.hpp"
#include "resultswindows.hpp"
#include "widgets.hpp"

#include "pit/answer.hpp"
#include "pit/picture.hpp"
#include "pit/tests.hpp"

#include <QApplication>
#include <QCloseEvent>
#include <QKeyEvent>
#include <QWheelEvent>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPalette>
#include <QPainter>
#include <QRandomGenerator>
#include <QScrollBar>

#include <algorithm>
#include <cmath>

namespace {

// Geometry of the original (docs/ui.md#the-exercise-window), relative to the parent's client area.
constexpr QSize kClient(631, 569);  // on a screen 768 high
constexpr QSize kSmallest(542, 216);  // 550 x 250 with the frame [code 1030:281f; obs: work/m7r/f.tree]
constexpr QSize kFrame(8, 34);        // the frame and caption around the client
constexpr int kOpeningTop = 115, kOpeningBottom = 50;  // the frame from the screen's edges [code 1030:db56]
constexpr int kWorkTop = 37;  // the work area fills the client below it [code 1030:a808]
constexpr int kTestShift = 20;  // a test's work area starts at 57, past the client's bottom [obs: work/m6t/b1.tree]
// Pytanie is at 14,14, sized to its text: the widest line's right edge + 85 by the last line's
// bottom + 35 [code 1030:afce; obs: 421 x 105 on 7SYM-01 #4, 410 x 125 on FU-PW-07]. Wskazówki is
// 12 pixels below Pytanie and ends 5 below the work area; it is 0.7 of the window's outer width wide, in
// an example that width less 30 [code 1030:ddb5-de7d; obs: work/m7r/b.tree].
constexpr QPoint kQuestion(14, 14);
constexpr int kQuestionRight = 85, kQuestionBottom = 35;
constexpr QSize kAnswerSize(395, 190);
constexpr int kAnswerTop = 259;       // at any height [obs: work/m7r/a.tree]
constexpr int kAnswerFromRight = 409;  // its left edge from the client's right [code 1030:de81]
constexpr int kHintsLeft = 14, kHintsGap = 12, kHintsBelowWork = 5, kSolutionNarrower = 30;
constexpr double kHintsShare = 0.7;
constexpr QSize kHintsSmallest(200, 180);  // [code 1030:2c89]
constexpr QSize kInnerSmallest(112, 27);   // the other inner windows: Windows' least frame [unconfirmed]
constexpr int kOverhang = 60;  // [code 1030:0206, 1030:a0cf]
constexpr QPoint kPictures(34, 54);
constexpr QPoint kHintPictures(24, 24);  // [obs: FU-PW-07]
const QColor kWorkColor(153, 167, 201);  // [obs]
// The points box: grey, white bold text that may run past its right edge [obs].
constexpr QSize kPointsBox(156, 32);
constexpr int kPointsFromRight = 170, kPointsTop = 1;  // [obs: work/m7r/e.png, f.png]

// Text pages start 10 pixels in (render.md#text-lines); in the question window the first line top
// is 30, below the caption, as in the picture pane [obs: capitals 36 pixels below the client top].
constexpr int kPageLeft = 10;
constexpr int kQuestionTop = 30;
// The hints page (a child of the hints window at 5,55, 389 wide and 70 less high than the client,
// with a horizontal scroll bar) starts its first line at 2, as the viewer's traced hint pages do.
// The page's down arrow is 47 above the client's bottom [obs: client 398 high: page 328, arrow at
// 351; 378: 308, 331].
constexpr QPoint kHintsPage(5, 55);
// The page is 50 narrower than the client, the arrows 35 left of its right edge (389 and 404 in
// Wskazówki's 439, 551 and 566 in the solution window's 601) [obs: work/m6x/b2.tree].
constexpr int kHintsPageNarrower = 50, kHintsArrowsLeft = 35, kHintsPageLess = 70, kHintsDownLess = 47;
constexpr int kHintsTop = 2;
constexpr int kLineStep = 20;  // what one click on the page's arrows scrolls [unconfirmed]

constexpr int kCaptionHeight = 19;

QString cp1250(const char* utf8)
{
    return QString::fromUtf8(utf8);
}

// A CP1250 line from UTF-8 text (the content's encoding, for lines the window appends).
std::string toCp1250(const QString& s)
{
    static const char16_t table[128] = {
        0x20AC, 0,      0x201A, 0,      0x201E, 0x2026, 0x2020, 0x2021, 0,      0x2030, 0x0160, 0x2039, 0x015A,
        0x0164, 0x017D, 0x0179, 0,      0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0,      0x2122,
        0x0161, 0x203A, 0x015B, 0x0165, 0x017E, 0x017A, 0x00A0, 0x02C7, 0x02D8, 0x0141, 0x00A4, 0x0104, 0x00A6,
        0x00A7, 0x00A8, 0x00A9, 0x015E, 0x00AB, 0x00AC, 0x00AD, 0x00AE, 0x017B, 0x00B0, 0x00B1, 0x02DB, 0x0142,
        0x00B4, 0x00B5, 0x00B6, 0x00B7, 0x00B8, 0x0105, 0x015F, 0x00BB, 0x013D, 0x02DD, 0x013E, 0x017C, 0x0154,
        0x00C1, 0x00C2, 0x0102, 0x00C4, 0x0139, 0x0106, 0x00C7, 0x010C, 0x00C9, 0x0118, 0x00CB, 0x011A, 0x00CD,
        0x00CE, 0x010E, 0x0110, 0x0143, 0x0147, 0x00D3, 0x00D4, 0x0150, 0x00D6, 0x00D7, 0x0158, 0x016E, 0x00DA,
        0x0170, 0x00DC, 0x00DD, 0x0162, 0x00DF, 0x0155, 0x00E1, 0x00E2, 0x0103, 0x00E4, 0x013A, 0x0107, 0x00E7,
        0x010D, 0x00E9, 0x0119, 0x00EB, 0x011B, 0x00ED, 0x00EE, 0x010F, 0x0111, 0x0144, 0x0148, 0x00F3, 0x00F4,
        0x0151, 0x00F6, 0x00F7, 0x0159, 0x016F, 0x00FA, 0x0171, 0x00FC, 0x00FD, 0x0163, 0x02D9};
    std::string out;
    for (const QChar c : s) {
        const char16_t u = c.unicode();
        if (u < 0x80) {
            out += static_cast<char>(u);
            continue;
        }
        const auto it = std::find(std::begin(table), std::end(table), u);
        out += it == std::end(table) ? '?' : static_cast<char>(0x80 + (it - std::begin(table)));
    }
    return out;
}

void lines(QPainter& p, const QRect& r, const QColor& tl, const QColor& br)
{
    p.setPen(tl);
    p.drawLine(r.left(), r.top(), r.right(), r.top());
    p.drawLine(r.left(), r.top(), r.left(), r.bottom());
    p.setPen(br);
    p.drawLine(r.left(), r.bottom(), r.right(), r.bottom());
    p.drawLine(r.right(), r.top(), r.right(), r.bottom());
}

ui::BitmapButton* bitmapButton(const ExeResources& res, const QString& up, const QString& down, QWidget* parent,
                               QPoint at, const char* tip = nullptr)
{
    auto* b = new ui::BitmapButton(res.bitmap(up), res.bitmap(down), parent, ui::kBorder);
    b->move(at);
    if (tip) b->setTip(QString::fromUtf8(tip));
    return b;
}

} // namespace

// --- InnerWindow ---------------------------------------------------------------------------------

// The caption: a child over the client's top 19 pixels (it is at -1,-1, 20 high, clipped by the
// client), blue with a navy and a black line, the title, and the close button, 21 × 20 at (caption
// width - 22), 0, of which 20 × 19 show [obs].
class InnerWindow::Caption : public QWidget {
public:
    Caption(const QString& title, InnerWindow* parent) : QWidget(parent), title_(title), owner_(parent) {}
    void setTitle(const QString& title)
    {
        title_ = title;
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        const QRect b = closeButton();
        p.fillRect(0, 0, b.left(), 17, ui::kCaption);
        p.setPen(QColor(0, 0, 128));
        p.drawLine(0, 17, b.left() - 1, 17);
        p.setPen(Qt::black);
        p.drawLine(0, 18, b.left() - 1, 18);
        p.setFont(ui::font(13));
        p.drawText(4, 4 + 10, title_);
        // A 158 border at the left and bottom, white and 128 edges, a black cross.
        p.fillRect(b, ui::kFace);
        p.setPen(ui::kBorder);
        p.drawLine(b.left(), 0, b.left(), b.bottom());
        p.drawLine(b.left(), b.bottom(), b.right(), b.bottom());
        p.setPen(ui::kWhite);
        p.drawLine(b.left() + 1, 0, b.right(), 0);
        p.drawLine(b.left() + 1, 0, b.left() + 1, b.bottom() - 2);
        p.setPen(QColor(128, 128, 128));
        p.drawLine(b.left() + 1, b.bottom() - 1, b.right(), b.bottom() - 1);
        p.drawLine(b.right(), 0, b.right(), b.bottom() - 1);
        p.setPen(Qt::black);
        const int x = b.left() + 6, y = 5;
        for (int i = 0; i < 7; ++i) {
            p.drawLine(x + i, y + i, x + i + 1, y + i);
            p.drawLine(x + 6 - i, y + i, x + 7 - i, y + i);
        }
    }
    void mousePressEvent(QMouseEvent* e) override
    {
        if (closeButton().contains(e->position().toPoint())) {
            owner_->hide();
            emit owner_->closed();
        } else if (e->button() == Qt::LeftButton) {
            owner_->startDrag(e->globalPosition().toPoint(), {});  // [code 10a0:24ed]
        }
    }
    void mouseMoveEvent(QMouseEvent* e) override { owner_->dragTo(e->globalPosition().toPoint()); }
    void mouseReleaseEvent(QMouseEvent*) override { owner_->dragging_ = false; }

private:
    QRect closeButton() const { return QRect(width() - 20, 0, 20, height()); }
    QString title_;
    InnerWindow* owner_;
};

InnerWindow::InnerWindow(const QString& title, int frame, QWidget* parent)
    : QWidget(parent), caption_(new Caption(title, this)), frame_(frame)
{
}

void InnerWindow::setTitle(const QString& title)
{
    caption_->setTitle(title);
}

QRect InnerWindow::clientRect() const
{
    return rect().adjusted(frame_, frame_, -frame_, -frame_);
}

void InnerWindow::resizeEvent(QResizeEvent*)
{
    const QRect c = clientRect();
    caption_->setGeometry(c.left(), c.top(), c.width(), kCaptionHeight);
    caption_->raise();
}

void InnerWindow::showEvent(QShowEvent*)
{
    caption_->raise();
    for (QWidget* w : findChildren<QWidget*>()) w->installEventFilter(this);
}

bool InnerWindow::eventFilter(QObject* o, QEvent* e)
{
    // A click anywhere in the window brings it to the front [obs: work/m7r/h.tree].
    if (e->type() == QEvent::MouseButtonPress) raise();
    // The children would show the frame's sizing cursor.
    if (e->type() == QEvent::Enter && !dragging_) unsetCursor();
    return QWidget::eventFilter(o, e);
}

void InnerWindow::setResizable(QSize smallest)
{
    smallest_ = smallest;
    setMouseTracking(true);
}

Qt::Edges InnerWindow::edgesAt(QPoint at) const
{
    Qt::Edges edges;
    if (smallest_.isEmpty() || clientRect().contains(at)) return edges;
    constexpr int corner = 16;
    if (at.x() < frame_ || (at.x() < corner && !clientRect().contains(at))) edges |= Qt::LeftEdge;
    else if (at.x() >= width() - corner) edges |= Qt::RightEdge;
    if (at.y() < frame_ || at.y() < corner) edges |= Qt::TopEdge;
    else if (at.y() >= height() - corner) edges |= Qt::BottomEdge;
    return edges;
}

void InnerWindow::startDrag(QPoint global, Qt::Edges edges)
{
    dragging_ = true;
    dragEdges_ = edges;
    dragFrom_ = global;
    dragStart_ = geometry();
}

QPoint InnerWindow::within(QPoint at, QSize size) const
{
    const QSize area = parentWidget()->size();
    const QSize kept = reach_ == Reach::Inside ? size : QSize(kOverhang, kOverhang);
    return {std::max(0, std::min(at.x(), area.width() - kept.width())),
            std::max(0, std::min(at.y(), area.height() - kept.height()))};
}

void InnerWindow::dragTo(QPoint global)
{
    if (!dragging_) return;
    const QPoint by = global - dragFrom_;
    if (!dragEdges_) {
        move(within(dragStart_.topLeft() + by, size()));
        return;
    }
    // A dragged left or top edge moves the window, so it stops at the area's edge and where the
    // window is at its smallest.
    QRect r = dragStart_;
    if (dragEdges_ & Qt::LeftEdge)
        r.setLeft(std::min(std::max(0, r.left() + by.x()), r.right() + 1 - smallest_.width()));
    if (dragEdges_ & Qt::RightEdge) r.setWidth(std::max(smallest_.width(), r.width() + by.x()));
    if (dragEdges_ & Qt::TopEdge)
        r.setTop(std::min(std::max(0, r.top() + by.y()), r.bottom() + 1 - smallest_.height()));
    if (dragEdges_ & Qt::BottomEdge) r.setHeight(std::max(smallest_.height(), r.height() + by.y()));
    setGeometry(r);
}

void InnerWindow::mousePressEvent(QMouseEvent* e)
{
    raise();
    const Qt::Edges edges = edgesAt(e->position().toPoint());
    if (e->button() == Qt::LeftButton && edges) startDrag(e->globalPosition().toPoint(), edges);
}

void InnerWindow::mouseMoveEvent(QMouseEvent* e)
{
    if (dragging_) {
        dragTo(e->globalPosition().toPoint());
        return;
    }
    const Qt::Edges edges = edgesAt(e->position().toPoint());
    const bool h = edges & (Qt::LeftEdge | Qt::RightEdge), v = edges & (Qt::TopEdge | Qt::BottomEdge);
    if (h && v)
        setCursor(bool(edges & Qt::LeftEdge) == bool(edges & Qt::TopEdge) ? Qt::SizeFDiagCursor : Qt::SizeBDiagCursor);
    else if (h) setCursor(Qt::SizeHorCursor);
    else if (v) setCursor(Qt::SizeVerCursor);
    else unsetCursor();
}

void InnerWindow::mouseReleaseEvent(QMouseEvent*)
{
    dragging_ = false;
}

void InnerWindow::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    // The thick frame; Odpowiedź (3 pixels) lacks the third, white ring [obs].
    const QColor tl4[4] = {ui::kLight, ui::kWhite, ui::kWhite, ui::kButton};
    const QColor br4[4] = {ui::kDark, ui::kShadow, ui::kWhite, ui::kButton};
    const QColor tl3[3] = {ui::kLight, ui::kWhite, ui::kButton};
    const QColor br3[3] = {ui::kDark, ui::kShadow, ui::kButton};
    for (int i = 0; i < frame_; ++i)
        lines(p, rect().adjusted(i, i, -i, -i), frame_ == 4 ? tl4[i] : tl3[i], frame_ == 4 ? br4[i] : br3[i]);
    const QRect c = clientRect();
    p.translate(c.topLeft());
    p.setClipRect(QRect(QPoint(0, 0), c.size()));
    paintClient(p);
}

void InnerWindow::paintClient(QPainter& p)
{
    p.fillRect(QRect(QPoint(0, 0), clientRect().size()), ui::kFace);
}

// --- PageWindow ----------------------------------------------------------------------------------

PageWindow::PageWindow(const QString& title, const PageFonts& fonts, QWidget* parent)
    : InnerWindow(title, 4, parent), fonts_(fonts)
{
}

void PageWindow::setOps(std::vector<pit::DrawOp> ops)
{
    ops_ = std::move(ops);
    update();
}

void PageWindow::paintClient(QPainter& p)
{
    p.fillRect(QRect(QPoint(0, 0), clientRect().size()), Qt::white);
    if (leftRule_) {
        p.setPen(ui::kGroove);
        p.drawLine(0, kCaptionHeight, 0, clientRect().height() - 4);
    }
    paintOps(p, fonts_, ops_);
}

// --- AnswerEditor --------------------------------------------------------------------------------

AnswerEditor::AnswerEditor(const PageFonts& fonts, const ExeResources& res, QWidget* parent)
    : QWidget(parent), fonts_(fonts), res_(res), field_(fonts, 389, 184)
{
    setFocusPolicy(Qt::StrongFocus);
    ui::takesReturn(this);  // Return checks the answer (1070:47e8)
    resize(389, 184);
    // The keys: 22 × 22 at y 25 (docs/ui.md); the symbol keys send characters (1070:034a-046a).
    // Their tips [code 1070:3a4d; the symbol keys' from the string[18] table DS:20be].
    struct Key {
        int x;
        const char* up;
        const char* down;
        std::function<void(AnswerEditor*)> act;
        const char* tip;
    };
    auto send = [](unsigned char c) {
        return [c](AnswerEditor* e) {
            if (!e->field_.key(c)) QApplication::beep();
        };
    };
    const Key keys[] = {
        {10, "FRAC1", "FRAC2", [](AnswerEditor* e) { if (!e->field_.fraction()) QApplication::beep(); }, "wstaw ułamek"},
        {36, "SQRT1", "SQRT2", [](AnswerEditor* e) { if (!e->field_.root()) QApplication::beep(); }, "wstaw pierwiastek"},
        {62, "PT1", "PT2", send('^'), "wstaw potęgę"},
        {90, "D25001", "D25101", send('p'), "liczba pi"},
        {115, "D25002", "D25102", send('i'), "nieskończoność"},
        {140, "D25003", "D25103", send('U'), "suma zbiorów"},
        {165, "D25004", "D25104", send('o'), "zbiór pusty"},
        {190, "D25005", "D25105", send('d'), "mniejszy lub równy"},
        {215, "D25006", "D25106", send('g'), "większy lub równy"},
        {240, "D25007", "D25107", send('T'), "Tak"},
        {265, "D25008", "D25108", send('N'), "Nie"},
        {291, "CLEAR1", "CLEAR2", [](AnswerEditor* e) { e->field_.clear(); }, "wyczyść"},
    };
    for (const Key& k : keys) {
        auto* b = bitmapButton(res, QString::fromLatin1(k.up), QString::fromLatin1(k.down), this, QPoint(k.x, 25), k.tip);
        keys_.push_back(b);
        const auto act = k.act;
        connect(b, &QAbstractButton::clicked, this, [this, act] {
            act(this);
            changed();
        });
    }
    auto* ok = bitmapButton(res, QStringLiteral("GOK1"), QStringLiteral("GOK2"), this, QPoint(320, 25), "potwierdź odpowiedź");
    connect(ok, &QAbstractButton::clicked, this, &AnswerEditor::submitted);
    auto* help = new ui::BitmapButton(res.bitmap(QStringLiteral("MBTHELP")), res.bitmap(QStringLiteral("MBTHELP2")), this,
                                      ui::kBorder);
    help->move(360, 24);
    help->setTip(QStringLiteral("Pomoc"));
    connect(help, &QAbstractButton::clicked, this, &AnswerEditor::helpRequested);

    blink_.setInterval(500);  // the caret's rate [unconfirmed]
    connect(&blink_, &QTimer::timeout, this, [this] {
        cursorOn_ = !cursorOn_;
        update();
    });
}

void AnswerEditor::reset()
{
    field_.clear();
    changed();
}

void AnswerEditor::changed()
{
    cursorOn_ = true;
    if (hasFocus()) blink_.start();
    update();
}

void AnswerEditor::paintEvent(QPaintEvent*)
{
    // The repaint [code 1070:6427]: a grey band from (-1, 0) to (w + 2, 52), then white from (0, 51)
    // to (w, h), then the formula at 20, 100 in editor mode.
    QPainter p(this);
    p.fillRect(QRect(0, 0, width(), 51), ui::kFace);
    p.fillRect(QRect(0, 51, width(), height() - 51), Qt::white);
    paintOps(p, fonts_, field_.draw(), [this](const QString& name) { return res_.bitmap(name); });
    // The cursor: an XOR rectangle (x - 2, y) - (x + 5, y + 2) with a white pen and brush, while the
    // field has the focus.
    if (hasFocus() && cursorOn_) {
        if (const pit::CursorStop* s = field_.cursorStop()) {
            p.setCompositionMode(QPainter::RasterOp_SourceXorDestination);
            p.fillRect(QRect(s->x - 2, s->y, 7, 2), Qt::white);
        }
    }
}

void AnswerEditor::keyPressEvent(QKeyEvent* e)
{
    switch (e->key()) {
    case Qt::Key_Left: field_.left(); break;
    case Qt::Key_Right: field_.right(); break;
    case Qt::Key_Up: field_.up(); break;
    case Qt::Key_Down: field_.down(); break;
    case Qt::Key_Delete: field_.del(); break;
    case Qt::Key_Backspace: field_.backspace(); break;
    case Qt::Key_Return:
    case Qt::Key_Enter: emit submitted(); return;
    case Qt::Key_F1: emit helpRequested(); return;
    default: {
        const QString t = e->text();
        if (t.size() != 1 || t[0].unicode() < 0x20 || t[0].unicode() >= 0x7f) {
            QWidget::keyPressEvent(e);
            return;
        }
        if (!field_.key(static_cast<unsigned char>(t[0].unicode()))) QApplication::beep();
    }
    }
    changed();
}

void AnswerEditor::mousePressEvent(QMouseEvent* e)
{
    setFocus();
    const QPoint at = e->position().toPoint();
    field_.click(at.x(), at.y());
    changed();
}

void AnswerEditor::focusInEvent(QFocusEvent*)
{
    changed();
}

void AnswerEditor::focusOutEvent(QFocusEvent*)
{
    blink_.stop();
    update();
}

AnswerWindow::AnswerWindow(const PageFonts& fonts, const ExeResources& res, QWidget* parent)
    : InnerWindow(QString::fromUtf8("Odpowiedź"), 3, parent)
{
    resize(kAnswerSize);
    editor_ = new AnswerEditor(fonts, res, this);
    editor_->move(clientRect().topLeft());
    editor_->lower();  // under the caption
}

// --- HintsWindow ---------------------------------------------------------------------------------

class HintsWindow::Page : public QWidget {
public:
    Page(const PageFonts& fonts, QWidget* parent) : QWidget(parent), fonts_(fonts) {}
    std::vector<pit::DrawOp> ops;
    int dx = 0, dy = 0;

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setPen(ui::kBorder);  // the child's 1-pixel border [obs]
        p.drawRect(rect().adjusted(0, 0, -1, -1));
        p.translate(1, 1);
        p.setClipRect(0, 0, width() - 2, height() - 2);
        p.fillRect(0, 0, width() - 2, height() - 2, Qt::white);
        p.translate(-dx, -dy);
        paintOps(p, fonts_, ops);
    }

private:
    const PageFonts& fonts_;
};

HintsWindow::HintsWindow(const PageFonts& fonts, const ExeResources& res, QWidget* parent)
    : InnerWindow(QString::fromUtf8("Wskazówki"), 4, parent), fonts_(fonts)
{
    const QPoint c = clientRect().topLeft();
    button_ = new ui::PushButton(QString::fromUtf8("Wskazówka"), this);
    button_->setGeometry(QRect(c + QPoint(5, 25), QSize(110, 24)));
    connect(button_, &QAbstractButton::clicked, this, &HintsWindow::hintRequested);
    page_ = new Page(fonts, this);
    hbar_ = new QScrollBar(Qt::Horizontal, page_);
    hbar_->setRange(0, 0);
    connect(hbar_, &QScrollBar::valueChanged, this, [this](int v) {
        page_->dx = v;
        page_->update();
    });
    up_ = bitmapButton(res, QStringLiteral("SC_UP1"), QStringLiteral("SC_UP2"), this, c + QPoint(0, 55));
    down_ = bitmapButton(res, QStringLiteral("SC_DOWN1"), QStringLiteral("SC_DOWN2"), this, c);
    connect(up_, &QAbstractButton::clicked, this, [this] {
        page_->dy = std::max(0, page_->dy - kLineStep);
        page_->update();
    });
    connect(down_, &QAbstractButton::clicked, this, [this] {
        page_->dy += kLineStep;
        page_->update();
    });
}

void HintsWindow::setSolution()
{
    setTitle(QString::fromUtf8("Rozwiązanie zadania"));
    button_->setText(QStringLiteral("Dalej >>"));
}

void HintsWindow::resizeEvent(QResizeEvent* e)
{
    InnerWindow::resizeEvent(e);
    const QRect c = clientRect();
    page_->setGeometry(
        QRect(c.topLeft() + kHintsPage, QSize(c.width() - kHintsPageNarrower, c.height() - kHintsPageLess)));
    hbar_->setGeometry(1, page_->height() - 18, page_->width() - 2, 17);
    up_->move(c.topLeft() + QPoint(c.width() - kHintsArrowsLeft, 55));
    down_->move(c.topLeft() + QPoint(c.width() - kHintsArrowsLeft, c.height() - kHintsDownLess));
    layoutText();
}

void HintsWindow::keyPressEvent(QKeyEvent* e)
{
    // F1: Rozzad, as the page object's +0x8d is clear here (ZakPod when set) [code 1030:2a1b, 2a2e].
    if (e->key() == Qt::Key_F1) {
        Help::topic(QStringLiteral("Rozzad"));
        return;
    }
    InnerWindow::keyPressEvent(e);
}

void HintsWindow::wheelEvent(QWheelEvent* e)
{
    // The port's own: a line of the wheel is an arrow step, but unlike the arrows it stops at the
    // end of the text.
    const int last = std::max(page_->dy, bottom_ - hbar_->y());
    const int dy = std::clamp(page_->dy + ui::wheelLines(*e, wheelRest_) * kLineStep, 0, last);
    if (dy != page_->dy) {
        page_->dy = dy;
        page_->update();
    }
    e->accept();
}

void HintsWindow::paintClient(QPainter& p)
{
    InnerWindow::paintClient(p);
    ui::sunken(p, page_->geometry().translated(-clientRect().topLeft()));  // around the page [obs]
}

void HintsWindow::show(const pit::HintPaging* paging, std::size_t revealed)
{
    page_->dx = page_->dy = 0;
    hbar_->setValue(0);
    shown_.clear();
    const std::size_t shown = paging && revealed < paging->shown.size() ? paging->shown[revealed] : 0;
    if (paging && shown > 0) {
        shown_.assign(paging->lines.begin(), paging->lines.begin() + static_cast<std::ptrdiff_t>(shown));
        // Without `\inside` the help's picture lines go to the hint pictures (render.md#hint-pictures).
        inside_ = std::any_of(paging->lines.begin(), paging->lines.end(), [](const std::string& l) {
            return pit::classify(l).cls == pit::LineClass::Inside;
        });
    }
    button_->setEnabled(paging && revealed < paging->costs.size());
    layoutText();
}

void HintsWindow::layoutText()
{
    page_->ops.clear();
    pictures_.clear();
    bottom_ = 0;
    if (!shown_.empty()) {
        pit::Rgb color;
        const int width = clientRect().width() - kHintsPageNarrower;
        int y = layoutBlock(shown_, kHintsTop, fonts_, page_->ops, color, pit::PictureAdvance::Window, kPageLeft, width,
                            inside_ ? nullptr : &pictures_);
        // The rule where the next page would start (render.md#text-lines, the [NX] row).
        if (pit::classify(shown_.back()).cls != pit::LineClass::Page) pageRule(y, page_->ops, width);
        bottom_ = y;
    }
    page_->update();
}

// --- ExerciseWindow ------------------------------------------------------------------------------

int countExercises(const pit::ExerciseFile& file)
{
    int n = 0;
    for (const auto& ex : file.exercises)
        if (ex && ex->text && !ex->questions.empty()) ++n;
    return n;
}

std::optional<pit::Exercise> pickExercise(const pit::ExerciseFile& file, int index)
{
    std::vector<const pit::Exercise*> loaded;
    for (const auto& ex : file.exercises)
        if (ex && ex->text && !ex->questions.empty()) loaded.push_back(&*ex);
    if (loaded.empty()) return std::nullopt;
    const std::size_t pick = index >= 0 && index < static_cast<int>(loaded.size())
                                 ? static_cast<std::size_t>(index)
                                 : QRandomGenerator::global()->bounded(static_cast<quint32>(loaded.size()));
    return *loaded[pick];
}

ExerciseWindow::ExerciseWindow(const QString& dataFolder, const ExeResources& res, const QString& topic,
                               pit::Exercise exercise, QWidget* parent)
    : QWidget(parent, Qt::Window),
      fonts_(std::make_unique<PageFonts>(dataFolder)),
      res_(res),
      exercise_(std::move(exercise)),
      score_(exercise_)
{
    ui::useOriginalKeys(this);
    setWindowTitle(QStringLiteral("Zadanie - ") + topic + QStringLiteral("   "));
    setMinimumSize(kSmallest);
    resize(kClient);
    for (const auto& q : exercise_.questions) {
        paging_.push_back(q.help ? pit::hint_paging(*q.help) : pit::HintPaging{});
        revealed_.push_back(0);
    }

    work_ = new QWidget(this);
    work_->setAutoFillBackground(true);
    QPalette pal = work_->palette();
    pal.setColor(QPalette::Window, kWorkColor);
    work_->setPalette(pal);

    hints_ = new HintsWindow(*fonts_, res, work_);
    hints_->hide();
    hintPictures_ = new PageWindow(QString::fromUtf8("Wskazówki - rysunki"), *fonts_, work_);
    hintPictures_->move(kHintPictures);
    hintPictures_->hide();
    pictures_ = new PageWindow(QStringLiteral("Obrazki"), *fonts_, work_);
    pictures_->move(kPictures);
    pictures_->hide();
    question_ = new PageWindow(QStringLiteral("Pytanie"), *fonts_, work_);
    question_->move(kQuestion);
    question_->setLeftRule(true);
    answer_ = new AnswerWindow(*fonts_, res, work_);
    // Odpowiedź has a fixed frame; the others' can be dragged [data: styles 54800000, 54840000].
    question_->setReach(InnerWindow::Reach::Inside);
    answer_->setReach(InnerWindow::Reach::Inside);
    hints_->setResizable(kHintsSmallest);
    for (InnerWindow* w : {static_cast<InnerWindow*>(question_), static_cast<InnerWindow*>(pictures_),
                           static_cast<InnerWindow*>(hintPictures_)})
        w->setResizable(kInnerSmallest);

    // The toolbar, left to right (docs/ui.md): question, answer, pictures, hints, hint pictures,
    // list, drawing, next, previous, leave, help. The B bitmap is the pressed or open state.
    // Their tips [code ExerciseWin_Init 1030:e6ec-ef2c]; MBT4 says "Rozwiązanie zadania" in a mode
    // the port does not have yet (M6).
    const char* names[] = {"MBT9", "MBT5", "MBT6", "MBT4", "MBT10", "MBT7", "MBT8", "MBT3", "MBT2", "MBT1"};
    const char* tips[] = {"Pytanie", "Odpowiedź", "Rysunki", "Wskazówki", "Rysunki do wskazówek",
                          "Notes", "Edytor rysunków", "Następny", "Poprzedni", "Wyjście"};
    for (int k = 0; k < 10; ++k) {
        const QString n = QString::fromLatin1(names[k]);
        tools_.push_back(bitmapButton(res, n + u'A', n + u'B', this, QPoint(5 + 30 * k, 5), tips[k]));
    }
    tools_.push_back(
        bitmapButton(res, QStringLiteral("MBTHELP"), QStringLiteral("MBTHELP2"), this, QPoint(306, 5), "Pomoc"));
    // Buttons 1-4 open their window and bring it to the front; the window opened last has its button
    // framed in red (Odpowiedź when the exercise opens) [obs]. A window closes with its caption's
    // button; whether a second click on the toolbar closes it is [unconfirmed].
    const std::pair<int, InnerWindow*> opens[] = {
        {0, question_}, {1, answer_}, {2, pictures_}, {3, hints_}, {4, hintPictures_}};
    for (const auto& [k, w] : opens) {
        InnerWindow* target = w;
        const int index = k;
        connect(tools_[static_cast<std::size_t>(k)], &QAbstractButton::clicked, this,
                [this, target, index] { open(target, index); });
        connect(target, &InnerWindow::closed, this, [this, index] {
            if (active_ == index) setActive(-1);
        });
    }
    // Notes (MBT7) and the picture editor (MBT8) start other programs (docs/tools.md). Help
    // (MBTHELP): PasOkZad, OkPrzyk in example mode [code 1030:e265, e278]; the answer window's
    // MBTHELP2 and F1: OkOdp [code 1070:47d6, 480a] (docs/help.md).
    connect(tools_[5], &QAbstractButton::clicked, this, &ExerciseWindow::notesRequested);
    connect(tools_[10], &QAbstractButton::clicked, this,
            [this] { Help::topic(example_ ? QStringLiteral("OkPrzyk") : QStringLiteral("PasOkZad")); });
    connect(answer_->editor(), &AnswerEditor::helpRequested, this, [] { Help::topic(QStringLiteral("OkOdp")); });
    connect(tools_[6], &QAbstractButton::clicked, this, &ExerciseWindow::paintRequested);
    // Next and previous question; greyed at the ends (a one-question exercise has both greyed) [obs].
    connect(tools_[7], &QAbstractButton::clicked, this, [this] {
        if (current_ + 1 < score_.questions()) showQuestion(current_ + 1);
    });
    connect(tools_[8], &QAbstractButton::clicked, this, [this] {
        if (current_ > 0) showQuestion(current_ - 1);
    });
    connect(tools_[9], &QAbstractButton::clicked, this, &QWidget::close);

    connect(answer_->editor(), &AnswerEditor::submitted, this, &ExerciseWindow::submit);
    connect(hints_, &HintsWindow::hintRequested, this, &ExerciseWindow::revealHint);

    showQuestion(score_.next_open() < 0 ? 0 : score_.next_open());
    placeWork();
    placeInner();
    setActive(1);
    answer_->editor()->setFocus();
}

ExerciseWindow::~ExerciseWindow() = default;

QSize ExerciseWindow::openingSize(const QRect& screen, const QRect& available)
{
    // Not under a panel or a dock at the bottom, which the original did not know.
    const int bottom = std::min(screen.bottom() + 1 - kOpeningBottom, available.bottom() + 1);
    return QSize(kClient.width(), bottom - screen.top() - kOpeningTop - kFrame.height()).expandedTo(kSmallest);
}

void ExerciseWindow::openAt(QSize client)
{
    resize(client);
    placeWork();
    placeInner();
}

void ExerciseWindow::placeWork()
{
    // In a test it starts 20 lower but is no shorter, so its end is out of sight.
    work_->setGeometry(0, kWorkTop + (test_ ? kTestShift : 0), width(), height() - kWorkTop);
}

void ExerciseWindow::placeInner()
{
    // Only when the window opens: later sizes leave the inner windows where they are, and a question
    // change gives Pytanie its text's size and moves nothing [code 1030:a808, 1030:14f5; obs: work/m7r].
    const int outer = width() + kFrame.width();
    answer_->move(std::max(0, width() - kAnswerFromRight), kAnswerTop);
    const int top = question_->geometry().bottom() + 1 + kHintsGap;
    const QSize hints(example_ ? outer - kSolutionNarrower : static_cast<int>(std::lround(outer * kHintsShare)),
                      work_->height() + kHintsBelowWork - top);
    hints_->setGeometry(QRect(QPoint(kHintsLeft, top), hints.expandedTo(kHintsSmallest)));
}

void ExerciseWindow::resizeEvent(QResizeEvent* e)
{
    QWidget::resizeEvent(e);
    placeWork();
    update();
}

void ExerciseWindow::keyPressEvent(QKeyEvent* e)
{
    // F1: Testy in test mode, RozZad, or OkPrzyk in example mode [code 1030:078c-07b8]. In test mode
    // the original sends Testy and then RozZad; the port opens Testy (docs/help.md).
    if (e->key() == Qt::Key_F1) {
        Help::topic(test_ ? QStringLiteral("Testy") : example_ ? QStringLiteral("OkPrzyk") : QStringLiteral("RozZad"));
        return;
    }
    QWidget::keyPressEvent(e);
}

void ExerciseWindow::setTest(const QString& section, const QString& student)
{
    test_ = true;
    student_ = student;
    setWindowTitle(QStringLiteral("Test - ") + section);
    placeWork();
    clock_.start();
    auto* tick = new QTimer(this);
    connect(tick, &QTimer::timeout, this, [this] { update(QRect(0, kWorkTop, width(), kTestShift)); });
    tick->start(1000);
}

void ExerciseWindow::setExample(const QString& topic)
{
    example_ = true;
    setWindowTitle(QStringLiteral("Przykład - ") + topic + QStringLiteral("   "));
    // No answer: Odpowiedź, the pictures, the hint pictures and the question buttons are greyed and
    // no button is framed [obs: work/m6x/b2.png]; MBT4's tip names the solution [code 1030:e6ec].
    answer_->hide();
    for (const int k : {1, 2, 4, 7, 8}) tools_[static_cast<std::size_t>(k)]->setEnabled(false);
    tools_[3]->setTip(QString::fromUtf8("Rozwiązanie zadania"));
    hints_->setSolution();
    // The solution opens on its first page, free (obs: b2.png); Dalej shows the next.
    for (std::size_t q = 0; q < revealed_.size(); ++q) revealed_[q] = std::min<std::size_t>(1, paging_[q].costs.size());
    showQuestion(current_);
    placeInner();
    hints_->QWidget::show();
    hints_->raise();
    setActive(-1);
}

int ExerciseWindow::seconds() const
{
    if (endSeconds_ >= 0) return endSeconds_;
    return clock_.isValid() ? static_cast<int>(clock_.elapsed() / 1000) : 0;
}

void ExerciseWindow::clickTool(int position)
{
    if (position >= 1 && position <= static_cast<int>(tools_.size()))
        tools_[static_cast<std::size_t>(position - 1)]->click();
}

AnswerEditor* ExerciseWindow::answerEditor() const
{
    return answer_->editor();
}

void ExerciseWindow::setActive(int tool)
{
    active_ = tool;
    update();
}

void ExerciseWindow::open(InnerWindow* w, int tool)
{
    if (w == pictures_ && !exercise_.questions[static_cast<std::size_t>(current_)].pictures) return;
    w->show();
    w->raise();
    setActive(tool);
    if (w == answer_) answer_->editor()->setFocus();
}

void ExerciseWindow::openHints()
{
    open(hints_, 3);
}

void ExerciseWindow::openPictures()
{
    open(pictures_, 2);
}

void ExerciseWindow::showQuestion(int q)
{
    if (q != current_) answer_->editor()->reset();
    current_ = q;
    const pit::Question& qq = exercise_.questions[static_cast<std::size_t>(q)];

    std::vector<pit::DrawOp> ops;
    pit::Rgb color;
    int bottom = kQuestionTop;
    // A question without its own text shows the exercise text [obs: work/m6t/b1.png]. Only the tests'
    // first questions have none, and they open only in test mode, so this rule and a test-mode rule
    // agree on all the data (docs/tests.md).
    const auto& text = qq.text ? qq.text : exercise_.text;
    if (text) bottom = layoutBlock(*text, kQuestionTop, *fonts_, ops, color, pit::PictureAdvance::Window, kPageLeft);
    question_->resize(opsRight(ops, *fonts_) + kQuestionRight, bottom + kQuestionBottom);
    question_->setOps(std::move(ops));

    hints_->show(&paging_[static_cast<std::size_t>(q)], revealed_[static_cast<std::size_t>(q)]);
    syncHintPictures(false);

    // The picture pane: its size comes from its picture (render.md#the-picture-pane); without
    // pictures the button shows MBT6C and does nothing.
    ui::BitmapButton* pb = tools_[2];
    if (qq.pictures) {
        std::vector<pit::DrawOp> pops;
        const pit::PaneSize size = pit::layout_pane(*qq.pictures, *fonts_, &pops);
        pictures_->resize(size.width, size.height);
        pictures_->setOps(std::move(pops));
        pb->setImages(res_.bitmap(QStringLiteral("MBT6A")), res_.bitmap(QStringLiteral("MBT6B")));
    } else {
        if (pictures_->isVisible()) {
            pictures_->hide();
            if (active_ == 2) setActive(-1);
        }
        pb->setImages(res_.bitmap(QStringLiteral("MBT6C")), res_.bitmap(QStringLiteral("MBT6C")));
    }
    tools_[7]->setEnabled(!example_ && q + 1 < score_.questions());
    tools_[8]->setEnabled(!example_ && q > 0);
    update();
}

void ExerciseWindow::info(const QString& text, bool warning)
{
    QMessageBox box(warning ? QMessageBox::Warning : QMessageBox::Information, QStringLiteral("Informacja"), text,
                    QMessageBox::Ok, this);
    box.exec();
}

void ExerciseWindow::submit()
{
    if (ended_ || score_.done(current_)) return;
    pit::Question& q = exercise_.questions[static_cast<std::size_t>(current_)];
    const std::string typed = answer_->editor()->field().text();
    const pit::Verdict v = pit::check_answer(typed, q.answers, q.evaluate);
    if (v == pit::Verdict::BadExpression) {
        info(cp1250("Błąd w wyrażeniu!"), true);
        return;
    }
    // The lines appended to a done question's text (docs/answers.md#points-and-score).
    auto append = [&](const char* color, const char* verdict) {
        if (!q.text) q.text = pit::Lines{};
        q.text->push_back(color);
        q.text->push_back(" ");
        q.text->push_back(toCp1250(QString::fromUtf8(verdict)));
        q.text->push_back(" $" + typed + "$ ");
    };
    const bool right = v == pit::Verdict::Correct;
    if (right) {
        score_.correct(current_);
        update();
        emit answerSound(true);
        info(cp1250("Odpowiedź poprawna."), false);
        // After the box, outside example mode, remark 16 (1030:71f7).
        if (!example_) emit remark(16);
        append("\\textcolor 0,0,128", "Odpowiedź udzielona prawidłowo:");
    } else if (score_.wrong(current_) == pit::WrongOutcome::TryAgain) {
        update();
        emit answerSound(false);
        info(cp1250("źle!"), true);
        if (!example_) emit remark(17);  // 1030:7f17
        return;
    } else {
        update();
        emit answerSound(false);
        info(cp1250("Bardzo źle!"), true);
        emit remark(17);  // the question lost: also in example mode (1030:7f17)
        append("\\textcolor 128,0,0", "Odpowiedź udzielona błędnie:");
    }
    const int next = score_.next_open();
    if (next < 0) {
        end(right ? pit::ExerciseEnd::AllCorrectLast : pit::ExerciseEnd::AllWrongLast);
        return;
    }
    answer_->editor()->reset();
    showQuestion(next);
}

void ExerciseWindow::revealHint()
{
    const auto q = static_cast<std::size_t>(current_);
    const pit::HintPaging& pg = paging_[q];
    if (ended_ || revealed_[q] >= pg.costs.size()) return;
    if (!example_) score_.hint_shown(current_, pg.costs[revealed_[q]]);
    // The first hint of the question: remark 20 (HintsWin_NextHint 1030:2e28). Example mode starts
    // on the first page, so Dalej never sends it.
    if (revealed_[q] == 0) emit remark(20);
    ++revealed_[q];
    hints_->show(&pg, revealed_[q]);
    syncHintPictures(true);
    update();
}

void ExerciseWindow::syncHintPictures(bool reveal)
{
    // More than two collected picture lines enable MBT10; a reveal that leaves them shows the window
    // without moving the red frame [obs: FU-PW-07, the fifth page; code 1030:0816]. Sized as the
    // picture pane [code 1030:a39a]. What a question change does to an open window is [unconfirmed].
    const std::vector<std::string>& lines = hints_->pictures();
    const bool any = lines.size() > 2;
    tools_[4]->setEnabled(any);
    if (!any) {
        if (hintPictures_->isVisible()) {
            hintPictures_->hide();
            if (active_ == 4) setActive(-1);
        }
        return;
    }
    std::vector<pit::DrawOp> ops;
    const pit::PaneSize size = pit::layout_pane(lines, *fonts_, &ops);
    hintPictures_->resize(size.width, size.height);
    hintPictures_->setOps(std::move(ops));
    if (reveal) {
        hintPictures_->show();
        hintPictures_->raise();
    }
}

void ExerciseWindow::end(pit::ExerciseEnd e)
{
    report(e);
    close();
}

void ExerciseWindow::report(pit::ExerciseEnd e)
{
    ended_ = true;
    const int percent = score_.percent(e);
    if (test_) {
        // The clock stops at the last answer; "Wyniki testu" shows it (1030:b72a) [obs: work/m6t].
        endSeconds_ = seconds();
        TestResultDialog dlg(student_, percent, QString::fromStdString(pit::duration_text(pit::clock_text(endSeconds_))),
                             this);
        dlg.exec();
    }
    emit finished(e, percent);
}

void ExerciseWindow::settle()
{
    ended_ = true;
    if (example_) return;  // examples are not scored (1030:e336 preview mode)
    const std::optional<pit::ExerciseEnd> e = score_.leave();
    if (test_) {
        // Leaving a test ends it with what it earned so far (1030:6ce5: always "touched" in test
        // mode) [obs: two answers, then Wyjście: 4 % and the time].
        report(e.value_or(pit::ExerciseEnd::AllWrongLast));
        return;
    }
    if (!e) return;  // nothing touched: no result
    if (*e == pit::ExerciseEnd::Failed) {
        info(cp1250("Ocena za zadanie - niedostateczny"), false);
        emit remark(17);  // ExerciseWin_Niedostateczny (1030:714a); its order to the box is [unconfirmed]
    }
    emit finished(*e, score_.percent(*e));
}

void ExerciseWindow::closeEvent(QCloseEvent* e)
{
    emit closing();
    if (!ended_) settle();
    e->accept();
}

void ExerciseWindow::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.fillRect(rect(), ui::kFace);
    p.setPen(ui::kGroove);
    const int workTop = kWorkTop + (test_ ? kTestShift : 0);
    p.drawLine(0, workTop - 1, width() - 1, workTop - 1);
    if (test_) {
        // The clock and the question counter, capitals from y 37 [obs: work/m6t/b1.png].
        p.setFont(ui::font(13, true));
        p.setPen(Qt::black);
        p.setBackgroundMode(Qt::TransparentMode);
        p.drawText(16, 47, QString::fromStdString(pit::clock_text(seconds())));
        p.drawText(101, 47, QStringLiteral("Zadanie %1/%2").arg(current_ + 1).arg(score_.questions()));
    }
    // The active window's button: a red rectangle one pixel outside it [obs].
    if (active_ >= 0) {
        p.setPen(QColor(255, 0, 0));
        p.drawRect(tools_[static_cast<std::size_t>(active_)]->geometry().adjusted(-1, -1, 0, 0));
    }
    // "Zadanie za N pkt." / "Do uzyskania N pkt." for the current question: a grey box, then each
    // line drawn opaque on the same grey, so the second line's background covers the first one's
    // descenders; the text is cut at the box's edges [obs].
    if (example_) return;  // no points in an example [obs: work/m6x/b2.png]
    const QRect box(QPoint(width() - kPointsFromRight, kPointsTop), kPointsBox);
    p.fillRect(box, QColor(128, 128, 128));
    p.setClipRect(box);
    p.setFont(ui::font(17, true));
    p.setPen(Qt::white);
    p.setBackground(QColor(128, 128, 128));
    p.setBackgroundMode(Qt::OpaqueMode);
    const QFontMetrics fm(p.font());
    const QString rows[2] = {QStringLiteral("Zadanie za %1 pkt.").arg(score_.points(current_)),
                             QStringLiteral("Do uzyskania %1 pkt.").arg(score_.obtainable(current_))};
    for (int i = 0; i < 2; ++i) {
        const int baseline = 15 + 17 * i;  // capitals from 3 and 20 [obs]
        p.fillRect(QRect(box.left() + 11, baseline - fm.ascent(), fm.horizontalAdvance(rows[i]), fm.height()),
                   QColor(128, 128, 128));
        p.drawText(box.left() + 11, baseline, rows[i]);
    }
}
