#include "topicswindow.hpp"

#include "helpwindow.hpp"
#include "exeresources.hpp"
#include "session.hpp"
#include "widgets.hpp"

#include <algorithm>
#include <QFontMetrics>
#include <QKeyEvent>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollBar>

namespace {

// The window: 510 x 568 in the original's 966 x 665 main window, with a 4-pixel frame; children
// relative to the client (docs/ui.md). A higher window has a higher list, and all below it lower.
constexpr int kFrame = 4;
constexpr int kWidth = 510, kHeight = 568;
constexpr int kLessThanMain = 97;  // [obs: 568 in 665, 800 in 897, work/m7t/a.tree]
constexpr int kButtonsY = 522;
constexpr int kRow = 22;
const QRect kListRect(5, 54, 490, 392);
const QRect kPanel(2, 448, 495, 66);

// Text drawn with the top of its capitals at y (Arial 13: capitals are 10 pixels high).
void textAt(QPainter& p, int x, int capTop, const QString& s)
{
    p.drawText(x, capTop + 10, s);
}

} // namespace

// --- TopicList -----------------------------------------------------------------------------------

TopicList::TopicList(const ExeResources& res, QWidget* parent)
    : QAbstractScrollArea(parent), section_(res.bitmap(QStringLiteral("WTR1"))), topic_(res.bitmap(QStringLiteral("WTR2")))
{
    setFrameShape(QFrame::NoFrame);
    setFont(ui::font(13));
    setFocusPolicy(Qt::StrongFocus);
    ui::takesReturn(this);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    verticalScrollBar()->setSingleStep(1);
    connect(verticalScrollBar(), &QScrollBar::valueChanged, viewport(), qOverload<>(&QWidget::update));
    QPalette pal = viewport()->palette();
    pal.setColor(QPalette::Window, ui::kFace);
    viewport()->setPalette(pal);
}

void TopicList::setNodes(std::vector<pit::TreeNode> nodes)
{
    nodes_ = std::move(nodes);
    current_ = 0;
    verticalScrollBar()->setValue(0);
    updateScroll();
    viewport()->update();
}

void TopicList::setCurrent(int row)
{
    if (nodes_.empty()) return;
    current_ = std::clamp(row, 0, static_cast<int>(nodes_.size()) - 1);
    const int visible = viewport()->height() / kRow;
    QScrollBar* sb = verticalScrollBar();
    if (current_ < sb->value()) sb->setValue(current_);
    if (current_ >= sb->value() + visible) sb->setValue(current_ - visible + 1);
    viewport()->update();
    emit currentChanged(current_);
}

void TopicList::updateScroll()
{
    const int visible = std::max(1, viewport()->height() / kRow);
    verticalScrollBar()->setRange(0, std::max(0, static_cast<int>(nodes_.size()) - visible));
    verticalScrollBar()->setPageStep(visible);
}

void TopicList::resizeEvent(QResizeEvent* e)
{
    // The selected row stays in view if it was.
    const QScrollBar* sb = verticalScrollBar();
    const bool seen = current_ >= sb->value() && current_ < sb->value() + sb->pageStep();
    QAbstractScrollArea::resizeEvent(e);
    updateScroll();
    if (seen && current_ >= sb->value() + sb->pageStep()) verticalScrollBar()->setValue(current_ - sb->pageStep() + 1);
}

int TopicList::rowAt(int y) const
{
    const int row = verticalScrollBar()->value() + y / kRow;
    return row < static_cast<int>(nodes_.size()) ? row : -1;
}

void TopicList::paintEvent(QPaintEvent*)
{
    QPainter p(viewport());
    p.fillRect(viewport()->rect(), ui::kFace);
    p.setFont(font());
    const QFontMetrics fm(font());
    const int first = verticalScrollBar()->value();
    for (int row = first; row < static_cast<int>(nodes_.size()); ++row) {
        const int y = (row - first) * kRow;
        if (y > viewport()->height()) break;
        const pit::TreeNode& n = nodes_[static_cast<std::size_t>(row)];
        // Box characters before the marker: each at 10 + the width of the text before it.
        p.setPen(Qt::black);
        for (std::size_t i = 0; i < n.marker; ++i) {
            const auto c = static_cast<unsigned char>(n.raw[i]);
            if (c != '|' && c != 0xC3 && c != 0xC0 && c != 0xDA) continue;
            const int x = 10 + fm.horizontalAdvance(text(n.raw.substr(0, i)));
            const int top = c == 0xDA ? y + 10 : y;
            const int bottom = c == 0xC0 ? y + 10 : y + kRow - 1;
            p.drawLine(x, top, x, bottom);
            if (c != '|') p.drawLine(x, y + 10, x + 9, y + 10);
        }
        if (n.marker == n.raw.size()) continue;
        // The icon at 13 + a space's width per character before the marker [obs].
        const int iconX = 13 + fm.horizontalAdvance(QLatin1Char(' ')) * static_cast<int>(n.marker);
        p.drawImage(iconX, y + 2, n.section ? section_ : topic_);
        // A done test ends its name with '^' and is drawn red (1060:0e79) [obs: work/m6t/e2.png].
        QString label = text(n.label);
        const bool red = label.endsWith(u'^');
        if (red) label.chop(1);
        const int textX = iconX + 21;
        p.setPen(red ? QColor(255, 0, 0) : QColor(Qt::black));
        textAt(p, textX, y + 6, label);
        if (row == current_) {
            p.setPen(Qt::black);
            p.drawRect(textX - 3, y + 1, fm.horizontalAdvance(label) + 4, 19);
        }
    }
}

void TopicList::mousePressEvent(QMouseEvent* e)
{
    const int row = rowAt(e->position().toPoint().y());
    if (row >= 0) setCurrent(row);
    setFocus();
}

void TopicList::mouseDoubleClickEvent(QMouseEvent* e)
{
    const int row = rowAt(e->position().toPoint().y());
    if (row >= 0) {
        setCurrent(row);
        emit activated(row);
    }
}

void TopicList::keyPressEvent(QKeyEvent* e)
{
    const int page = std::max(1, viewport()->height() / kRow);
    switch (e->key()) {
    case Qt::Key_Up: setCurrent(current_ - 1); break;
    case Qt::Key_Down: setCurrent(current_ + 1); break;
    case Qt::Key_PageUp: setCurrent(current_ - page); break;
    case Qt::Key_PageDown: setCurrent(current_ + page); break;
    case Qt::Key_Home: setCurrent(0); break;
    case Qt::Key_End: setCurrent(static_cast<int>(nodes_.size()) - 1); break;
    case Qt::Key_Return:
    case Qt::Key_Enter: emit activated(current_); break;
    default:
        // F2-F10 go to the Tematy window, which drops them (1060:3b0a): the main window's function
        // keys work only when it has the focus itself [code; obs: work/m7k/m-2.png].
        if (e->key() >= Qt::Key_F2 && e->key() <= Qt::Key_F10) return;
        QAbstractScrollArea::keyPressEvent(e);
    }
}

// --- TopicsWindow --------------------------------------------------------------------------------

TopicsWindow::TopicsWindow(Session& session, const ExeResources& res, QWidget* parent)
    : QWidget(parent), session_(session)
{
    resize(kWidth, kHeight);
    setFont(ui::font(13));
    const QPoint c(kFrame, kFrame);  // client origin
    const char* tabNames[3][2] = {{"ZAD1", "ZAD2"}, {"POD1", "POD2"}, {"TST1", "TST2"}};
    for (int t = 0; t < 3; ++t) {
        // The tab bitmaps are 122 x 25 in windows 122 x 24 [obs: the first 24 rows match].
        tabs_[t] = new ui::BitmapButton(res.bitmap(QString::fromLatin1(tabNames[t][0])).copy(0, 0, 122, 24), {}, this);
        tabs_[t]->move(c + QPoint(2 + 125 * t, 22));
        connect(tabs_[t], &QAbstractButton::clicked, this, [this, t] {
            showTab(t);
            if (t == 1) emit podrecznikClicked();
        });
        lists_[t] = new TopicList(res, this);
        connect(lists_[t], &TopicList::currentChanged, this, [this, t] {
            if (t == 0) barsLive_ = true;
            update();
            const TopicList* l = lists_[t];
            if (t == 0 && l->current() >= 0 && l->current() < static_cast<int>(l->nodes().size()))
                emit zadaniaSelected(l->nodes()[static_cast<std::size_t>(l->current())].ids);
        });
        lists_[t]->setVisible(t == 0);
        connect(lists_[t], &TopicList::activated, this, [this, t](int row) { open(t, row, false); });
    }
    examples_ = new ui::BitmapButton(res.bitmap(QStringLiteral("EXAMPLE1")), res.bitmap(QStringLiteral("EXAMPLE2")),
                                    this, ui::kBorder);
    connect(examples_, &QAbstractButton::clicked, this, [this] { open(tab_, lists_[tab_]->current(), true); });
    auto* help = new ui::PushButton(QStringLiteral("Pomoc"), this);
    help_ = help;
    // ZakZad, ZakPod or ZakTest by the tab [code 1060:08ea, 0912, 0925] (docs/help.md).
    connect(help, &QAbstractButton::clicked, this, [this] {
        static const char* topics[] = {"ZakZad", "ZakPod", "ZakTest"};
        Help::topic(QString::fromLatin1(topics[std::clamp(tab_, 0, 2)]));
    });
    placeChildren();
    reload();
}

int TopicsWindow::heightFor(int mainClientHeight)
{
    return std::max(kHeight, mainClientHeight - kLessThanMain);
}

void TopicsWindow::placeChildren()
{
    const QPoint c(kFrame, kFrame);
    const int more = height() - kHeight;
    for (TopicList* l : lists_) l->setGeometry(kListRect.translated(c).adjusted(0, 0, 0, more));
    examples_->move(c + QPoint(5, kButtonsY + more));
    help_->setGeometry(QRect(c + QPoint(363, kButtonsY + more), QSize(124, 27)));
}

void TopicsWindow::resizeEvent(QResizeEvent*)
{
    placeChildren();
}

void TopicsWindow::reload()
{
    lists_[0]->setNodes(session_.zadaniaTree());  // the scope's topics [code 1000:0365; obs: work/m6h/z2.png]
    examples_->setVisible(tab_ != 2 && session_.scope().scope == 1);  // as showTab
    barsLive_ = false;
    lists_[1]->setNodes(pit::parse_tree(session_.bankRecords("MPODR.DAT")));
}

void TopicsWindow::setTests(std::vector<pit::TestRow> rows, bool selectLast)
{
    tests_ = std::move(rows);
    pit::Lines lines;
    for (const auto& r : tests_) lines.push_back(r.line);
    const int keep = selectLast ? static_cast<int>(tests_.size()) - 1 : lists_[2]->current();
    lists_[2]->setNodes(pit::parse_tree(lines));
    // No test in the scope: no Testy tab [obs: work/m6h/z2.png, Klasa V alone].
    tabs_[2]->setVisible(!tests_.empty());
    if (tests_.empty() && tab_ == 2) showTab(0);
    if (keep > 0 && keep < static_cast<int>(tests_.size())) lists_[2]->setCurrent(keep);
    update();
}

void TopicsWindow::showTab(int tab)
{
    tab_ = tab;
    for (int t = 0; t < 3; ++t) lists_[t]->setVisible(t == tab);
    // The Testy tab has no Przykłady [obs: work/m6t/a1.png], and neither tab has it in the advanced
    // scope: Zakres and start-up send 0x9e6 with the scope − 2, which shows the button for scope 1 and
    // hides it for scope 2 (1000:02ff, 1010:0970, 1000:4cd1) [code; obs: work/m6s/a1.png, a2.png].
    examples_->setVisible(tab != 2 && session_.scope().scope == 1);
    update();
    lists_[tab]->setFocus();
}

void TopicsWindow::open(int tab, int row, bool examples)
{
    // A test not yet done opens; a done one (red) opens nothing [obs: work/m6t/i0.png].
    if (tab == 2) {
        if (row < 0 || row >= static_cast<int>(tests_.size())) return;
        const pit::TestRow& t = tests_[static_cast<std::size_t>(row)];
        if (t.number == 0 || t.done) return;
        QString section;
        for (const auto& r : tests_)
            if (r.number == 0 && r.group == t.group) section = text(pit::parse_tree({r.line}).front().label);
        emit testOpened(t, section);
        return;
    }
    // Topics of the Zadania tab open the chooser, those of Podręcznik the textbook; Przykłady lists
    // the selected topic's examples in both tabs [obs: work/m6x/b1, d1]. Sections open nothing
    // [obs].
    const auto& nodes = lists_[tab]->nodes();
    if (row < 0 || row >= static_cast<int>(nodes.size())) return;
    const pit::TreeNode& n = nodes[static_cast<std::size_t>(row)];
    if (n.section || n.marker == n.raw.size()) {
        // A double click on a section does nothing; Przykłady asks for a topic [code 1060:23d7; obs:
        // work/cmp/d1.png, d2.png, i3.png].
        if (examples)
            QMessageBox(QMessageBox::NoIcon, QStringLiteral("Informacja"),
                        QString::fromUtf8("Musisz wybrać konkretny temat z danego działu."), QMessageBox::Ok, this)
                .exec();
        return;
    }
    if (tab == 1 && !examples)
        emit textbookOpened(text(n.label), n.ids);
    else
        emit topicOpened(text(n.label), n.ids, examples);
}

void TopicsWindow::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    ui::thickFrame(p, rect());
    p.translate(kFrame, kFrame);
    p.fillRect(QRect(0, 0, width() - 2 * kFrame, height() - 2 * kFrame), ui::kFace);
    // The caption: a child over the client's top 19 pixels, blue with a navy and a black line.
    const int w = width() - 2 * kFrame;
    p.fillRect(0, 0, w, 17, ui::kCaption);
    p.setPen(QColor(0, 0, 128));
    p.drawLine(0, 17, w - 1, 17);
    p.setPen(Qt::black);
    p.drawLine(0, 18, w - 1, 18);
    p.setFont(ui::font(13));
    textAt(p, 4, 4, QStringLiteral("Tematy"));
    // The page under the tabs: a black and a white line at the top and left.
    // The page's top edge: black right of the tabs, white everywhere but under the open tab [obs].
    // Without the Testy tab the black line starts after Podręcznik [obs: work/m6h/z2.png].
    p.drawLine(tabs_[2]->isVisible() ? 373 : 248, 45, 492, 45);
    const int more = height() - kHeight;
    p.drawLine(2, 45, 2, 446 + more);
    p.setPen(ui::kWhite);
    const int open = 2 + 125 * tab_;
    if (open + 1 > 3) p.drawLine(3, 46, open, 46);
    p.drawLine(open + 124, 46, 490, 46);
    p.drawLine(3, 46, 3, 446 + more);
    // The progress panel: two bars with red titles, at the bottom of the window.
    p.translate(0, more);
    p.setPen(ui::kGroove);
    p.drawLine(3, 447, w - 1, 447);
    p.setPen(ui::kBorder);
    p.drawRect(kPanel.adjusted(0, 0, -1, -1));
    p.setPen(ui::kWhite);
    p.drawLine(3, 449, 494, 449);
    p.drawLine(3, 449, 3, 511);
    p.setPen(ui::kGroove);
    p.drawLine(3, 512, 495, 512);
    p.drawLine(495, 449, 495, 512);
    if (tab_ == 2) {
        // The Testy tab: a done test's score and time, nothing else (TestResult_Paint 1060:0353,
        // at 10,10 / 150,10 / 150,30 in the panel's client) [obs: work/m6t/u1.png].
        const int cur = lists_[2]->current();
        if (cur < 0 || cur >= static_cast<int>(tests_.size())) return;
        const pit::TestRow& t = tests_[static_cast<std::size_t>(cur)];
        if (!t.done) return;
        p.setFont(ui::font(13));
        p.setPen(QColor(255, 0, 0));
        textAt(p, 13, 462, QStringLiteral("Wynik:"));
        textAt(p, 153, 462, QStringLiteral("Czas:"));
        p.setPen(Qt::black);
        textAt(p, 153, 482, QString::fromStdString(pit::duration_text(t.time)));
        ui::drawResultBar(p, QRect(13, 479, 102, 20), t.score);
        return;
    }
    struct {
        const char* title;
        int x;
        int value;
    } bars[] = {{"Rozwiązane", 12, 0}, {"Wynik", 162, 0}};
    // The selected node of the Zadania tree (1090:0ad5 on its ids). At start the panel shows 0 %
    // although ALGEBRA, selected, has results [obs: work/m6w/e1.png, c1.png]; the first change of
    // selection fills it [obs: b3.png, Funkcje 22 % and 57 %].
    const TopicList* zad = lists_[0];
    if (totals && barsLive_ && zad->current() >= 0 && zad->current() < static_cast<int>(zad->nodes().size())) {
        const pit::Totals t = totals("[" + zad->nodes()[static_cast<std::size_t>(zad->current())].ids + "]");
        bars[0].value = t.solved;
        bars[1].value = t.score;
    }
    for (const auto& b : bars) {
        p.setPen(QColor(255, 0, 0));
        p.setFont(ui::font(13));
        textAt(p, b.x + 1, 462, QString::fromUtf8(b.title));
        ui::drawResultBar(p, QRect(b.x + 1, 479, 102, 20), b.value);
    }
}
