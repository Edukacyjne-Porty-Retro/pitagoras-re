#include "textbookwindow.hpp"

#include "exeresources.hpp"
#include "helpwindow.hpp"
#include "pagelayout.hpp"
#include "pagepainter.hpp"
#include "widgets.hpp"

#include <QKeyEvent>
#include <QPainter>
#include <QScrollBar>
#include <QWheelEvent>

#include <algorithm>

namespace {

// Geometry of the original (docs/textbook.md#the-window) [obs: work/m6x/a2.tree].
constexpr QPoint kExamples(5, 5);      // Przykłady, 124 × 27
constexpr QPoint kPage(5, 35);         // the page: the client less 15 wide and 50 high
constexpr int kPageNarrower = 15, kPageLower = 50;
constexpr int kBar = 17;               // the page's scroll bars
constexpr int kTop = 2, kLeft = 10;    // the first line, as on every text page (render.md)
// Scrolling (docs/textbook.md#scrolling), fitted to four page heights: a page step passes one
// record with a height per 30 pixels of the page window, and the last record that can be at the top
// leaves one record per 20 pixels of its client area, less 7, from it to the end.
constexpr int kPagePerRecord = 30;
constexpr int kEndPerRecord = 20, kEndLess = 7;

}  // namespace

// The page: a 1-pixel border, the white client and the scroll bars along its right and bottom.
class TextbookWindow::Page : public QWidget {
public:
    Page(const PageFonts& fonts, QWidget* parent) : QWidget(parent), fonts_(fonts) {}
    std::vector<pit::DrawOp> ops;
    int dx = 0;
    QRect client() const { return QRect(1, 1, width() - 2 - kBar, height() - 2 - kBar); }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setPen(ui::kBorder);  // the child's 1-pixel border, 158 [obs: work/m6x/a2.png]
        p.drawRect(rect().adjusted(0, 0, -1, -1));
        const QRect c = client();
        p.fillRect(c, Qt::white);
        // The corner between the bars.
        p.fillRect(QRect(c.right() + 1, c.bottom() + 1, kBar, kBar), ui::kFace);
        p.setClipRect(c);
        p.translate(c.topLeft() - QPoint(dx, 0));
        paintOps(p, fonts_, ops);
    }

private:
    const PageFonts& fonts_;
};

TextbookWindow::TextbookWindow(const QString& dataFolder, const ExeResources& res, const QString& label,
                               pit::Lines lines, QWidget* parent)
    : QWidget(parent, Qt::Window),
      fonts_(std::make_unique<PageFonts>(dataFolder)),
      label_(label),
      lines_(std::move(lines))
{
    ui::useOriginalKeys(this);
    setWindowTitle(QString::fromUtf8("Podręcznik"));
    setAutoFillBackground(true);
    QPalette pal = palette();
    pal.setColor(QPalette::Window, ui::kFace);
    setPalette(pal);

    // The link to an exercise set: the line less ".ex ", spaces removed (1030:4b2b). Painting the
    // line shows Przykłady (message 0x709, 1030:5c14); the line is the topic's first, so the button
    // shows when the window opens.
    for (const auto& l : lines_) {
        if (pit::classify(l).cls != pit::LineClass::ExLink) continue;
        pit::Line code = l.size() > 4 ? l.substr(4) : pit::Line();
        code.erase(std::remove(code.begin(), code.end(), ' '), code.end());
        link_ = code;
        break;
    }
    examples_ = new ui::BitmapButton(res.bitmap(QStringLiteral("EXAMPLE1")), res.bitmap(QStringLiteral("EXAMPLE2")),
                                     this, ui::kBorder);
    examples_->move(kExamples);
    examples_->setVisible(!link_.empty());
    connect(examples_, &QAbstractButton::clicked, this, [this] { emit examplesRequested(link_, label_); });

    page_ = new Page(*fonts_, this);
    vbar_ = new QScrollBar(Qt::Vertical, page_);
    hbar_ = new QScrollBar(Qt::Horizontal, page_);
    connect(vbar_, &QScrollBar::actionTriggered, this, [this](int action) {
        // The arrows step one record, the track a page (1030:3c0a); the thumb goes straight there.
        switch (action) {
        case QAbstractSlider::SliderSingleStepAdd: lineDown(); break;
        case QAbstractSlider::SliderSingleStepSub: lineUp(); break;
        case QAbstractSlider::SliderPageStepAdd: pageDown(); break;
        case QAbstractSlider::SliderPageStepSub: pageUp(); break;
        default: return;
        }
        vbar_->setSliderPosition(first_ - 1);
    });
    connect(vbar_, &QScrollBar::valueChanged, this, [this](int v) { scrollTo(v + 1); });
    connect(hbar_, &QScrollBar::valueChanged, this, [this](int v) {
        page_->dx = v;
        page_->update();
    });
    setFocusPolicy(Qt::StrongFocus);
    measure();
}

TextbookWindow::~TextbookWindow() = default;

int TextbookWindow::pageRecords() const
{
    return std::max(1, page_->height() / kPagePerRecord);
}

int TextbookWindow::lastFirst() const
{
    const int shown = page_->client().height() / kEndPerRecord - kEndLess;
    return std::max(1, static_cast<int>(lines_.size()) - shown + 1);
}

void TextbookWindow::measure()
{
    // Each record's height in the page laid out from the top (pictures and colours as there).
    heights_.clear();
    int prev = kTop;
    for (std::size_t end = 1; end <= lines_.size(); ++end) {
        const pit::Lines part(lines_.begin(), lines_.begin() + static_cast<std::ptrdiff_t>(end));
        std::vector<pit::DrawOp> ops;
        pit::Rgb color;
        const int y = layoutBlock(part, kTop, *fonts_, ops, color, pit::PictureAdvance::Lowest, kLeft);
        heights_.push_back(y - prev);
        prev = y;
    }
}

int TextbookWindow::recordHeight(int record) const
{
    return record >= 1 && record <= static_cast<int>(heights_.size()) ? heights_[static_cast<std::size_t>(record - 1)]
                                                                      : 0;
}

void TextbookWindow::pageDown()
{
    // A page passes pageRecords() records that take room; records without height (colour lines)
    // go along free [obs: work/m6x/d3, e1, e2; work/m6y at 700, 900 and 1000 pixels high].
    int left = pageRecords(), next = first_;
    while (next <= static_cast<int>(heights_.size()) && (left > 0 || recordHeight(next) == 0)) {
        if (recordHeight(next) > 0) --left;
        ++next;
    }
    // The records without height after the last counted one are passed as well: the new top is a
    // record with height [obs: every observed step ends on one].
    scrollTo(std::max(next, first_ + 1));
}

void TextbookWindow::pageUp()
{
    // Backwards by the same rule [unconfirmed].
    int left = pageRecords(), prev = first_;
    while (prev > 1 && left > 0) {
        if (recordHeight(--prev) > 0) --left;
    }
    scrollTo(std::min(prev, first_ - 1));
}

void TextbookWindow::scrollTo(int first)
{
    first = std::clamp(first, 1, lastFirst());
    if (first == first_ && !page_->ops.empty()) return;
    first_ = first;
    relayout();
}

void TextbookWindow::relayout()
{
    // The colour in force at the top record: the last colour line before it (work/m6x/e2: a heading
    // after its colour line stays red).
    pit::Rgb color;
    for (int k = 0; k + 1 < first_; ++k)
        if (const auto c = parseColor(lines_[static_cast<std::size_t>(k)])) color = *c;
    const pit::Lines part(lines_.begin() + first_ - 1, lines_.end());
    page_->ops.clear();
    layoutBlock(part, kTop, *fonts_, page_->ops, color, pit::PictureAdvance::Lowest, kLeft, page_->client().width());
    const QSignalBlocker block(vbar_);
    vbar_->setValue(first_ - 1);
    const int right = opsRight(page_->ops, *fonts_);
    hbar_->setRange(0, std::max(0, right + kLeft - page_->client().width()));
    page_->update();
}

void TextbookWindow::paintEvent(QPaintEvent*)
{
    // A sunken line around the page: 120 above and left, white below and right [obs: a2.png].
    QPainter p(this);
    ui::sunken(p, page_->geometry());
}

void TextbookWindow::keyPressEvent(QKeyEvent* e)
{
    // Page Down and Page Up page [obs: work/m6x/d3]; End does nothing [obs: work/m6x/f1].
    switch (e->key()) {
    case Qt::Key_PageDown: pageDown(); break;
    case Qt::Key_PageUp: pageUp(); break;
    case Qt::Key_Down: lineDown(); break;
    case Qt::Key_Up: lineUp(); break;
    // F1: the textbook is the same window as the hints, its page's +0x8d clear (its rules are drawn,
    // docs/render.md), so Rozzad [code 1030:2a2e] (docs/help.md).
    case Qt::Key_F1: Help::topic(QStringLiteral("Rozzad")); break;
    default: QWidget::keyPressEvent(e); return;
    }
}

void TextbookWindow::wheelEvent(QWheelEvent* e)
{
    // The port's own: a line of the wheel is one record, as an arrow step, and a notch passes no
    // more than a page.
    const int page = pageRecords();
    if (const int lines = std::clamp(ui::wheelLines(*e, wheelRest_), -page, page)) scrollTo(first_ + lines);
    e->accept();
}

void TextbookWindow::resizeEvent(QResizeEvent* e)
{
    QWidget::resizeEvent(e);
    page_->setGeometry(QRect(kPage, QSize(width() - kPageNarrower, height() - kPageLower)));
    const QRect c = page_->client();
    vbar_->setGeometry(c.right() + 1, 1, kBar, c.height());
    hbar_->setGeometry(1, c.bottom() + 1, c.width(), kBar);
    vbar_->setRange(0, lastFirst() - 1);
    vbar_->setPageStep(std::max(1, c.height() / 20));
    relayout();
}
