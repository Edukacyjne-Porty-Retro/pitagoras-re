#include "resultswindows.hpp"

#include "helpwindow.hpp"
#include "exeresources.hpp"
#include "session.hpp"
#include "studentstore.hpp"
#include "widgets.hpp"

#include <QComboBox>
#include <QPainter>

#include <algorithm>

namespace {

// Text with its cell's top at y, as TextOut puts it (Arial 13: capitals 3 pixels lower).
void textOut(QPainter& p, int x, int y, const QString& s)
{
    p.drawText(x, y + 3 + 10, s);
}

void setFace(QWidget* w)
{
    w->setAutoFillBackground(true);
    QPalette pal = w->palette();
    pal.setColor(QPalette::Window, ui::kFace);
    w->setPalette(pal);
}

ui::PushButton* button(QWidget* parent, const QString& text, const QRect& r)
{
    auto* b = new ui::PushButton(text, parent);
    b->setGeometry(r);
    return b;
}

// A sunken frame (10a0:367c): 120 along the top and left, white along the bottom and right.
void sunkenBox(QPainter& p, int left, int top, int right, int bottom)
{
    p.setPen(ui::kGroove);
    p.drawLine(left, top, right - 1, top);
    p.drawLine(left, top, left, bottom - 1);
    p.setPen(ui::kWhite);
    p.drawLine(left, bottom, right - 1, bottom);
    p.drawLine(right, top, right, bottom);
}

// A raised frame (10a0:3752): white along the top and left, 120 along the bottom and right.
void raisedBox(QPainter& p, int left, int top, int right, int bottom)
{
    p.setPen(ui::kWhite);
    p.drawLine(left, top, right - 1, top);
    p.drawLine(left, top, left, bottom - 1);
    p.setPen(ui::kGroove);
    p.drawLine(left, bottom, right - 1, bottom);
    p.drawLine(right, top, right, bottom);
}

// A line as MoveTo and LineTo draw it: the last point is left out.
void lineTo(QPainter& p, int x1, int y1, int x2, int y2)
{
    if (x1 == x2 && y1 == y2)
        return;
    const int dx = x2 > x1 ? 1 : x2 < x1 ? -1 : 0, dy = y2 > y1 ? 1 : y2 < y1 ? -1 : 0;
    p.drawLine(x1, y1, x2 - dx, y2 - dy);
}

QString str(const pit::Line& l)
{
    return text(l);
}

}  // namespace

// --- SummaryDialog --------------------------------------------------------------------------------

SummaryDialog::SummaryDialog(Session& session, StudentStore& store, QWidget* parent)
    : QDialog(parent), session_(session)
{
    ui::useOriginalKeys(this);
    // W_RESULT and the student's name; client 361 × 353 (work/m6w/e1.tree).
    setWindowTitle(session.word("W_RESULT") + store.name());
    setFixedSize(361, 353);
    setFace(this);
    // The point of today goes in when the window opens (1090:06e0); OK saves.
    store.addProgressToday();
    before_ = store.before();
    after_ = store.totals(store.wholeGroup());
    auto* ok = button(this, QStringLiteral("OK"), QRect(80, 325, 80, 24));
    ok->setDefault(true);
    connect(ok, &QPushButton::clicked, this, &QDialog::accept);
    connect(button(this, QStringLiteral("Anuluj"), QRect(170, 325, 80, 24)), &QPushButton::clicked, this,
            &QDialog::reject);
    Help::bind(this, button(this, QStringLiteral("Pomoc"), QRect(260, 325, 80, 24)), QStringLiteral("OkWynKoniec"));  // [code 1090:0145, 1055]
}

void SummaryDialog::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    // The window is 367 × 385 (client 361 × 353); the frames' bottom lines fall below the client.
    sunkenBox(p, 3, 3, 367 - 8, 385 - 28);
    raisedBox(p, 4, 4, 367 - 9, 385 - 29);
    p.setFont(ui::font(13));
    const char* titles[] = {"Rozwiązane zadania", "Osiągnięty wynik", "Postępy w nauce"};
    const int values[3][2] = {{before_.solved, after_.solved}, {before_.score, after_.score},
                              {before_.progress, after_.progress}};
    for (int g = 0; g < 3; ++g) {
        const int y = 40 + 100 * g;
        p.setPen(QColor(255, 0, 0));
        textOut(p, 100, y - 25, QString::fromUtf8(titles[g]));
        for (int k = 0; k < 2; ++k) {
            const int by = y + 40 * k;
            p.setPen(Qt::black);
            p.setFont(ui::font(13));
            textOut(p, 40, by + 3, session_.word(k == 0 ? "W_BEF" : "W_AFT"));
            ui::drawResultBar(p, QRect(100, by, 202, 24), values[g][k]);
        }
    }
}

// --- OverallDialog --------------------------------------------------------------------------------

OverallDialog::OverallDialog(Session& session, StudentStore& store, QWidget* parent)
    : QDialog(parent), session_(session)
{
    ui::useOriginalKeys(this);
    setWindowTitle(QStringLiteral("Wyniki ogólne"));
    setFixedSize(604, 313);  // window 610 × 345 (work/m6w/w1.tree)
    setFace(this);
    groups_ = store.groups("BARS.DAT");
    for (const auto& g : groups_)
        totals_.push_back(store.totals(g));
    auto* ok = button(this, QStringLiteral("OK"), QRect(340, 288, 120, 24));
    ok->setDefault(true);
    connect(ok, &QPushButton::clicked, this, &QDialog::accept);
    Help::bind(this, button(this, QStringLiteral("Pomoc"), QRect(470, 288, 120, 24)), QStringLiteral("OkWynOg"));  // [code 1090:0fac, 1714]
}

void OverallDialog::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    sunkenBox(p, 3, 3, 610 - 8, 345 - 28);
    raisedBox(p, 4, 4, 610 - 9, 345 - 29);
    // Two columns: the first half of the groups (rounded up) at x 10, the rest at x 310; per group the
    // name 25 pixels above, "Zadania" and "Wynik" with their bars 70 pixels to the right in the first
    // column and 80 in the second (1090:1bbc; [obs: work/m6w/w1.png], bars at x 80 and 390).
    const int n = static_cast<int>(groups_.size());
    const int left = (n + 1) / 2;
    for (int i = 0; i < n; ++i) {
        const bool first = i < left;
        const int x = first ? 10 : 310;
        const int bar = x + (first ? 70 : 80);
        int y = 40 + 84 * (first ? i : i - left);
        QString name = str(pit::group_name(groups_[static_cast<std::size_t>(i)]));
        if (first && name == QStringLiteral("GEOMETRIA"))
            name = QStringLiteral("GEOMETRIA ŁĄCZNIE");
        p.setFont(ui::font(13));
        p.setPen(Qt::black);
        textOut(p, x, y - 25, name);
        const pit::Totals& t = totals_[static_cast<std::size_t>(i)];
        p.setPen(QColor(255, 0, 0));
        textOut(p, x, y, session_.word("W_EXERS"));
        ui::drawResultBar(p, QRect(bar, y, 202, 16), t.solved);
        y += 24;
        p.setFont(ui::font(13));
        p.setPen(QColor(255, 0, 0));
        textOut(p, x, y, session_.word("W_SCORE"));
        ui::drawResultBar(p, QRect(bar, y, 202, 16), t.score);
    }
}

// --- the charts -----------------------------------------------------------------------------------

ChartDialog::ChartDialog(int width, int height, QWidget* parent) : QDialog(parent), width_(width), height_(height)
{
    ui::useOriginalKeys(this);
    setFace(this);
}

void ChartDialog::paintFrame(QPainter& p)
{
    sunkenBox(p, 3, 3, width_ - 8, height_ - 28);
    raisedBox(p, 4, 4, width_ - 9, height_ - 29);
    // The axes, arrows, ticks, dotted lines and the percentages (1090:4a78).
    p.setPen(Qt::black);
    lineTo(p, 50, 25, 50, 325);
    lineTo(p, 50, 325, 570, 325);
    lineTo(p, 50, 25, 55, 30);
    lineTo(p, 50, 25, 45, 30);
    lineTo(p, 570, 325, 565, 320);
    lineTo(p, 570, 325, 565, 330);
    for (int y = 55; y <= 295; y += 30)
        lineTo(p, 48, y, 52, y);
    // Three pixels on, three off, from x 48 [obs: work/m6w/c1.png].
    for (int y = 25; y <= 295; y += 30)
        for (int x = 48; x < 570; x += 6)
            p.drawLine(x, y, std::min(x + 2, 569), y);
    p.setFont(ui::font(13));
    for (int i = 0; i <= 10; ++i)
        textOut(p, 10, 17 + 30 * i, QString::number(100 - 10 * i) + QLatin1Char('%'));
}

SessionDialog::SessionDialog(Session& session, StudentStore& store, QWidget* parent)
    : ChartDialog(600, 440, parent), store_(store)
{
    setWindowTitle(QStringLiteral("Sesja"));
    setFixedSize(594, 408);  // work/m6w/b3.tree
    groups_ = store.groups("SESSION.DAT");
    combo_ = new QComboBox(this);
    combo_->setGeometry(20, 370, 270, 24);
    for (const auto& g : groups_)
        combo_->addItem(str(pit::group_name(g)));
    connect(combo_, &QComboBox::currentIndexChanged, this, qOverload<>(&QWidget::update));
    connect(combo_, &QComboBox::currentIndexChanged, this, [this] {
        if (remark && isVisible()) remark(remarkNumber());
    });
    auto* ok = button(this, QStringLiteral("OK"), QRect(315, 370, 120, 24));
    ok->setDefault(true);
    connect(ok, &QPushButton::clicked, this, &QDialog::accept);
    Help::bind(this, button(this, QStringLiteral("Pomoc"), QRect(450, 370, 120, 24)), QStringLiteral("OkWynSes"));  // [code 1090:101b, 16e8]
    (void)session;
}

int SessionDialog::remarkNumber()
{
    // Session_Paint (1090:4512): at most one record in the session, 14; otherwise, when the group
    // has two plotted scores or more, their mean (integer division) below 40 gives 26 and above
    // 80 gives 25.
    const auto& recs = store_.sessionRecords();
    if (recs.size() <= 1) return 14;
    if (combo_->currentIndex() < 0) return 0;
    const auto scores =
        pit::session_scores(recs, groups_[static_cast<std::size_t>(combo_->currentIndex())], store_.levels());
    if (scores.size() < 2) return 0;
    long sum = 0;
    for (const int s : scores) sum += s;
    const long mean = sum / static_cast<long>(scores.size());
    return mean < 40 ? 26 : mean > 80 ? 25 : 0;
}

void SessionDialog::showEvent(QShowEvent* e)
{
    ChartDialog::showEvent(e);
    if (remark) remark(remarkNumber());
}

void SessionDialog::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    paintFrame(p);
    sunkenBox(p, 19, 369, 290, 394);
    const auto& recs = store_.sessionRecords();
    // Fewer than two exercises in the session: an empty chart (and the Pomocnik's remark 14).
    if (recs.size() < 2 || combo_->currentIndex() < 0)
        return;
    const auto scores =
        pit::session_scores(recs, groups_[static_cast<std::size_t>(combo_->currentIndex())], store_.levels());
    if (scores.size() < 2)
        return;
    const int step = pit::session_step(static_cast<int>(scores.size()));
    QPen pen(QColor(255, 0, 0));
    pen.setWidth(2);
    p.setPen(pen);
    int x = 51;
    for (std::size_t i = 0; i + 1 < scores.size(); ++i) {
        p.drawLine(x, 324 - 3 * scores[i], x + step, 324 - 3 * scores[i + 1]);
        x += step;
    }
    // The first and the last record of the session, whatever the group (1090:4103).
    p.setPen(Qt::black);
    p.setFont(ui::font(13));
    textOut(p, 50, 335, QString::fromStdString(pit::result_date_time(recs.front())));
    textOut(p, 440, 335, QString::fromStdString(pit::result_date_time(recs.back())));
}

ProgressDialog::ProgressDialog(StudentStore& store, const ExeResources& res, QWidget* parent)
    : ChartDialog(600, 450, parent), store_(store)
{
    setWindowTitle(QStringLiteral("Postępy w nauce"));
    setFixedSize(594, 418);  // work/m6w/c1.tree
    // Today's point goes in first (1000:21e7).
    store.addProgressToday();
    auto* ok = button(this, QStringLiteral("OK"), QRect(320, 388, 120, 24));
    ok->setDefault(true);
    connect(ok, &QPushButton::clicked, this, &QDialog::accept);
    Help::bind(this, button(this, QStringLiteral("Pomoc"), QRect(450, 388, 120, 24)), QStringLiteral("OkWynPost"));  // [code 1090:0fe4, 2e52]
    // |<  <<  <  >  >>  >| (1090:3264, 32ba, …, 3382, 33f9, 34b4)
    for (int k = 0; k < 6; ++k) {
        const QString n = QStringLiteral("NAV%1").arg(k + 1);
        auto* b = new ui::BitmapButton(res.bitmap(n + QLatin1Char('A')), res.bitmap(n + QLatin1Char('B')), this);
        b->setGeometry(55 + 30 * k, 390, 25, 20);
        b->setTabStop();
        connect(b, &QAbstractButton::clicked, this, [this, k] {
            const int count = static_cast<int>(store_.progress().size());
            const int last = std::max(1, count - 17);
            switch (k) {
            case 0: page(1); break;
            case 1: page(start_ - 17 < 1 ? 1 : start_ - 17); break;
            case 2: page(std::max(1, start_ - 1)); break;
            case 3: if (count > 17 && start_ + 17 < count) page(start_ + 1); break;
            case 4: if (count > 17 && start_ != count - 17) page(start_ + 17 > count - 17 ? count - 17 : start_ + 17); break;
            default: if (count > 17) page(last); break;
            }
        });
    }
}

void ProgressDialog::page(int to)
{
    if (to == start_)
        return;
    start_ = to;
    update();
}

void ProgressDialog::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    paintFrame(p);
    raisedBox(p, 50, 385, 55 + 180, 390 + 25 - 1);
    for (int k = 0; k < 6; ++k)
        sunkenBox(p, 55 + 30 * k - 1, 389, 55 + 30 * k + 25, 410);
    const auto& pts = store_.progress();
    const int count = static_cast<int>(pts.size());
    if (count < 2)
        return;
    const int last = std::min(start_ + 16, count - 1);
    QPen pen(QColor(255, 0, 0));
    pen.setWidth(2);
    p.setPen(pen);
    int x = 51;
    for (int a = start_; a <= last; ++a) {
        p.drawLine(x, 324 - 3 * pts[static_cast<std::size_t>(a - 1)].percent, x + 30,
                   324 - 3 * pts[static_cast<std::size_t>(a)].percent);
        x += 30;
    }
    p.setPen(Qt::black);
    p.setFont(ui::font(13));
    const auto& f = pts[static_cast<std::size_t>(start_ - 1)];
    const auto& l = pts[static_cast<std::size_t>(last)];
    textOut(p, 51, 340, QString::fromStdString(pit::result_date(f.day, f.month, f.year)));
    textOut(p, 490, 340, QString::fromStdString(pit::result_date(l.day, l.month, l.year)));
}

// --- TestResultDialog -----------------------------------------------------------------------------

TestResultDialog::TestResultDialog(const QString& student, int percent, const QString& duration, QWidget* parent)
    : QDialog(parent), student_(student), duration_(duration), percent_(percent)
{
    ui::useOriginalKeys(this);
    setWindowTitle(QStringLiteral("Wyniki testu"));
    setFixedSize(247, 248);  // window 253 × 280 (work/m6t/e1.tree)
    setFace(this);
    auto* ok = button(this, QStringLiteral("OK"), QRect(71, 210, 110, 24));
    ok->setDefault(true);
    connect(ok, &QPushButton::clicked, this, &QDialog::accept);
}

void TestResultDialog::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    sunkenBox(p, 3, 3, 253 - 8, 280 - 28);
    raisedBox(p, 4, 4, 253 - 9, 280 - 29);
    p.setFont(ui::font(13));
    p.setPen(QColor(192, 0, 0));
    textOut(p, 25, 17, QString::fromUtf8("Uczeń:"));
    textOut(p, 25, 75, QString::fromUtf8("Osiągnięty wynik:"));
    textOut(p, 25, 145, QString::fromUtf8("Czas rozwiązywania:"));
    p.setPen(Qt::black);
    textOut(p, 25, 37, student_);
    textOut(p, 25, 165, duration_);
    ui::drawResultBar(p, QRect(25, 100, 202, 24), percent_);
}

// --- TestsDialog ----------------------------------------------------------------------------------

TestsDialog::TestsDialog(const std::vector<pit::TestRow>& rows, QWidget* parent) : QDialog(parent)
{
    ui::useOriginalKeys(this);
    setWindowTitle(QString::fromUtf8("Wyniki testów"));
    for (const auto& r : rows) {
        if (r.number != 0) continue;
        // The section's name: between '*' and '[' (1090:229b).
        const pit::TreeNode n = pit::parse_tree({r.line}).front();
        names_.push_back(str(n.label));
        figures_.push_back(pit::test_figures(rows, r.group));
    }
    // The height follows the sections: 85 per pair, plus 135 (1090:229b); 580 wide.
    const int pairs = (static_cast<int>(names_.size()) + 1) / 2;
    height_ = pairs * 85 + 135;
    setFixedSize(580 - 6, height_ - 32);
    setFace(this);
    auto* ok = button(this, QStringLiteral("OK"), QRect(310, height_ - 57, 120, 24));
    ok->setDefault(true);
    connect(ok, &QPushButton::clicked, this, &QDialog::accept);
    Help::bind(this, button(this, QStringLiteral("Pomoc"), QRect(440, height_ - 57, 120, 24)), QStringLiteral("OkWynTest"));  // [code 1090:225d, 228b]
}

void TestsDialog::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    sunkenBox(p, 3, 3, 580 - 8, height_ - 28);
    raisedBox(p, 4, 4, 580 - 9, height_ - 29);
    // The first half of the sections (rounded up) at x 10, bars at 130; the rest at x 310, bars at
    // 440; from y 40, 24 between the rows and 60 more to the next section (1090:2937).
    const int n = static_cast<int>(names_.size());
    const int left = (n + 1) / 2;
    const char* labels[] = {"Ilość wykonanych", "Średni wynik", "Najlepszy wynik"};
    for (int i = 0; i < n; ++i) {
        const bool first = i < left;
        const int x = first ? 10 : 310, bar = first ? 130 : 440;
        int y = 40 + 108 * (first ? i : i - left);
        p.setFont(ui::font(13));
        p.setPen(Qt::black);
        textOut(p, x, y - 25, names_[static_cast<std::size_t>(i)]);
        const pit::TestFigures& f = figures_[static_cast<std::size_t>(i)];
        const int values[] = {f.done, f.mean, f.best};
        for (int k = 0; k < 3; ++k, y += 24) {
            p.setFont(ui::font(13));
            p.setPen(QColor(255, 0, 0));
            textOut(p, x, y, QString::fromUtf8(labels[k]));
            ui::drawResultBar(p, QRect(bar, y, 102, 16), values[k]);
        }
    }
}
