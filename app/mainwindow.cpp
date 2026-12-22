#include "mainwindow.hpp"

#include "exercisewindow.hpp"

#include "chooserdialog.hpp"
#include "resultswindows.hpp"
#include "session.hpp"
#include "studentstore.hpp"
#include "studentdialog.hpp"
#include "systemtools.hpp"
#include "textbookwindow.hpp"
#include "topicswindow.hpp"
#include "widgets.hpp"
#include "zakresdialog.hpp"

#include "pit/results.hpp"

#include <QAction>
#include <QCloseEvent>
#include <QDir>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPainter>
#include <QRandomGenerator>
#include <QTime>
#include <QScreen>
#include <QTimer>

#include <algorithm>
#include <cctype>
#include <functional>

namespace {

// The main window's client area below the menu, and the toolbar strip (docs/ui.md).
constexpr int kClientWidth = 966;
constexpr int kClientHeight = 665;
constexpr int kToolbarHeight = 49;
const QColor kFace(192, 192, 192);
const QColor kNoPicture(101, 145, 190);  // the brush 1050:0385 paints without a picture

// Menu ids of PITMENU (docs/formats.md#executables).
constexpr int kCmdZakres = 301;
constexpr int kCmdExit = 302;
constexpr int kCmdSession = 303;   // Wyniki → Bieżąca sesja
constexpr int kCmdOverall = 304;   // Wyniki → Wyniki ogólne
constexpr int kCmdStudent = 310;
constexpr int kCmdProgress = 311;  // Wyniki → Postępy w nauce
constexpr int kCmdTests = 912;     // Wyniki → Wyniki testów (also the toolbar's Testy)
constexpr int kCmdBackground = 525;
constexpr int kCmdNotes = 305;       // Narzędzia → Notatnik, also the toolbar's Notes
constexpr int kCmdCalculator = 306;  // Narzędzia → Kalkulator
// The toolbar's Kalkulat. has a handler of its own, which warns when the calculator does not start
// (docs/tools.md); not a menu id.
constexpr int kCmdCalculatorButton = -306;

// The client area: the button face, with a white line along its top and left edges [obs].
class Client : public QWidget {
public:
    using QWidget::QWidget;

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.fillRect(rect(), kFace);
        p.setPen(Qt::white);
        p.drawLine(0, 0, width() - 1, 0);
        p.drawLine(0, 0, 0, height() - 1);
    }
};

// The clock: HH:MM:SS in aliased Arial 13 px, 2 px from the left, digits from 3 px below the top
// of its 70 x 15 window [obs: matches the original's pixels].
class Clock : public QWidget {
public:
    explicit Clock(QWidget* parent) : QWidget(parent)
    {
        QFont f(QStringLiteral("Arial"));
        f.setPixelSize(13);
        f.setStyleStrategy(QFont::NoAntialias);
        setFont(f);
        auto* timer = new QTimer(this);
        connect(timer, &QTimer::timeout, this, qOverload<>(&QWidget::update));
        timer->start(1000);
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setPen(Qt::black);
        p.drawText(2, 3 + QFontMetrics(font()).ascent() - 2, QTime::currentTime().toString(QStringLiteral("HH:mm:ss")));
    }
};

}  // namespace

Background::Background(const QString& folder, const QString& pick, QWidget* parent) : QWidget(parent)
{
    // Every *.btm in the data folder, one of them at random (1050:0090).
    const QStringList files = QDir(folder).entryList({QStringLiteral("*.btm")}, QDir::Files, QDir::Name | QDir::IgnoreCase);
    QString file = pick;
    if (file.isEmpty() && !files.isEmpty())
        file = files.at(static_cast<int>(QRandomGenerator::global()->bounded(files.size())));
    if (!file.isEmpty())
        picture_ = QImage(findDataFile(folder, file), "BMP");
}

void Background::setShowPicture(bool on)
{
    show_ = on;
    update();
}

void Background::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    if (show_ && !picture_.isNull()) {
        p.setRenderHint(QPainter::SmoothPixmapTransform, false);
        p.drawImage(QRect(0, 0, width(), height() - kToolbarHeight), picture_);
    } else {
        p.fillRect(rect(), kNoPicture);
    }
}

MainWindow::MainWindow(Session& session, const ExeResources& res, const QString& background)
    : session_(session), res_(res), store_(std::make_unique<StudentStore>(session))
{
    const QString& folder = session.folder();
    setWindowTitle(QStringLiteral("Pitagoras"));
    auto* client = new Client(this);
    client->setFixedSize(kClientWidth, kClientHeight);
    setCentralWidget(client);

    background_ = new Background(folder, background, client);
    background_->setGeometry(0, kToolbarHeight, kClientWidth, kClientHeight);
    topics_ = new TopicsWindow(session, res, background_);
    topics_->move(5, 10);
    connect(topics_, &TopicsWindow::topicOpened, this, &MainWindow::openTopic);
    topics_->totals = [this](const pit::Line& group) { return store_->totals(group); };
    connect(topics_, &TopicsWindow::testOpened, this, &MainWindow::openTest);
    connect(topics_, &TopicsWindow::textbookOpened, this, &MainWindow::openTextbook);
    store_->changed = [this] {
        refreshTests();
        topics_->update();
    };
    refreshTests();
    buildMenu(res);
    buildToolbar(res);
    move(25, 25);
}

MainWindow::~MainWindow()
{
    store_->changed = nullptr;
}

void MainWindow::buildMenu(const ExeResources& res)
{
    const auto menu = res.menu(QStringLiteral("PITMENU"));
    if (!menu)
        return;
    // MF_GRAYED 0x01, MF_DISABLED 0x02, MF_CHECKED 0x08, MF_POPUP 0x10; an item with id 0 and no text
    // is a separator.
    std::function<void(QMenu*, const std::vector<pit::MenuItem>&)> fill = [&](QMenu* m, const auto& items) {
        for (const auto& it : items) {
            const QString text = fromCp1250(it.text);
            if (it.flags & 0x10) {
                fill(m->addMenu(text), it.children);
            } else if (it.id == 0 && it.text.empty()) {
                m->addSeparator();
            } else {
                QAction* a = m->addAction(text);
                a->setData(it.id);
                a->setEnabled(!(it.flags & 0x03));
                if (it.flags & 0x08) {
                    a->setCheckable(true);
                    a->setChecked(true);
                }
                const int id = it.id;
                connect(a, &QAction::triggered, this, [this, id] { command(id); });
            }
        }
    };
    for (const auto& top : menu->items) {
        const QString text = fromCp1250(top.text);
        if (top.flags & 0x10)
            fill(menuBar()->addMenu(text), top.children);
    }
}

void MainWindow::buildToolbar(const ExeResources& res)
{
    QWidget* client = centralWidget();
    // Buttons in the order of the original's toolbar, at the recorded places (docs/ui.md); each
    // bitmap D17xx matches the original's button pixel for pixel; D37xx is assumed to be the
    // pressed face.
    struct Tool {
        const char* id;
        int x, y, command;
    };
    static const Tool tools[] = {
        {"33", 10, 2, 301}, {"11", 57, 2, 304},  {"17", 104, 2, 303}, {"30", 151, 2, 311}, {"34", 198, 2, 912},
        {"32", 245, 2, 370}, {"16", 292, 2, kCmdNotes}, {"31", 339, 2, kCmdCalculatorButton}, {"14", 386, 2, kCmdExit}, {"13", 433, 1, 307},
    };
    for (const Tool& t : tools) {
        auto* b = new ui::BitmapButton(res.bitmap(QStringLiteral("D17") + t.id), res.bitmap(QStringLiteral("D37") + t.id), client);
        b->move(t.x, t.y);
        const int id = t.command;
        connect(b, &QAbstractButton::clicked, this, [this, id] { command(id); });
    }
    auto* sound = new ui::BitmapButton(res.bitmap(QStringLiteral("SND1")), res.bitmap(QStringLiteral("SND2")), client);
    sound->setCheckable(true);
    sound->move(496, 10);

    auto* clock = new Clock(client);
    clock->setGeometry(560, 19, 70, 15);
}

void MainWindow::command(int id)
{
    if (id == kCmdExit)
        exitProgram();
    else if (id == kCmdSession) {
        SessionDialog dlg(session_, *store_, this);
        dlg.exec();
    } else if (id == kCmdTests) {
        TestsDialog dlg(testRows(), this);
        dlg.exec();
    } else if (id == kCmdOverall) {
        OverallDialog dlg(session_, *store_, this);
        dlg.exec();
    } else if (id == kCmdProgress && store_->active()) {
        ProgressDialog dlg(*store_, res_, this);
        dlg.exec();
    }
    else if (id == kCmdNotes)
        openNotes();
    else if (id == kCmdCalculator)
        tools::startCalculator();
    else if (id == kCmdCalculatorButton) {
        if (!tools::startCalculator())
            QMessageBox::warning(this, QStringLiteral("Problem"), QStringLiteral("Brak kalkulatora."));
    }
    else if (id == kCmdZakres)
        openZakres();
    else if (id == kCmdStudent)
        chooseStudent();
    else if (id == kCmdBackground) {
        for (QAction* a : menuBar()->findChildren<QAction*>())
            if (a->data().toInt() == kCmdBackground)
                background_->setShowPicture(a->isChecked());
    }
}

void MainWindow::openNotes()
{
    // The student's notes: the stem with .txt, created when missing, in the editor (1000:2e9d). The
    // original always has a student; the port opens nothing without one.
    if (store_->active())
        tools::openTextFile(store_->folder() + QLatin1Char('/') + store_->stem() + QStringLiteral(".txt"));
}

void MainWindow::connectTools(ExerciseWindow* w)
{
    // MBT7: "zadanie.txt", one file for every student (the original's is in its own folder);
    // MBT8: the paint program (1030:97da, 1030:2800).
    connect(w, &ExerciseWindow::notesRequested, this, [this] {
        tools::openTextFile(store_->folder() + QStringLiteral("/zadanie.txt"));
    });
    connect(w, &ExerciseWindow::paintRequested, this, [] { tools::startPaint(); });
}

void MainWindow::chooseStudent()
{
    StudentDialog dlg(session_.folder(), *store_, this);
    if (dlg.exec() == QDialog::Accepted)
        setStudent(dlg.student());
}

void MainWindow::setStudent(const QString& name)
{
    student_ = name;
    store_->choose(name);
}

void MainWindow::exitProgram()
{
    if (store_->active()) {
        SummaryDialog dlg(session_, *store_, this);
        if (dlg.exec() != QDialog::Accepted)
            return;
        store_->save();
    }
    leaving_ = true;
    close();
}

void MainWindow::closeEvent(QCloseEvent* e)
{
    if (leaving_ || !store_->active()) {
        store_->save();
        e->accept();
        return;
    }
    e->ignore();
    QTimer::singleShot(0, this, &MainWindow::exitProgram);
}

void MainWindow::openZakres()
{
    ZakresDialog dlg(session_.scope(), res_, this);
    if (dlg.exec() != QDialog::Accepted) return;
    session_.setScope(dlg.scope());
    store_->scopeChanged();
    topics_->reload();
    refreshTests();
}

void MainWindow::openTopic(const QString& name, const pit::Line& ids, bool examples)
{
    ChooserDialog dlg(session_, name, ids, examples, this);
    dlg.previous = [this](const pit::ChooserEntry& e) { return store_->previous(e); };
    if (dlg.empty()) {
        // W_NO1 + " " + W_NO2 in a box titled W_ERR (1020:1be7).
        QMessageBox::warning(this, session_.word("W_ERR"),
                             session_.word("W_NO1") + QLatin1Char(' ') + session_.word("W_NO2"));
        return;
    }
    if (dlg.exec() != QDialog::Accepted || !dlg.chosen()) return;
    openExercise(name, *dlg.chosen(), -1, examples);
}

ExerciseWindow* MainWindow::openExercise(const QString& topic, const pit::ChooserEntry& entry, int index,
                                         bool example)
{
    // The exercise is chosen again, apart from the chooser's preview: the student's record of the file
    // decides (docs/results.md#the-exercise-shown).
    std::optional<pit::Exercise> ex;
    pit::Line codes;
    int number = 0;
    try {
        const pit::ExerciseFile file = pit::parse_exf(session_.data().records(entry.archive, entry.member));
        codes = file.code;
        const int count = countExercises(file);
        if (index < 0 && count > 0)
            index = store_->chooseExercise(entry, count) - 1;
        ex = pickExercise(file, index);
        number = index + 1;
    } catch (const pit::FormatError&) {
    }
    if (!ex) return nullptr;
    auto* w = new ExerciseWindow(session_.folder(), res_, topic, std::move(*ex), this);
    connectTools(w);
    if (example)
        w->setExample(topic);
    else
        connect(w, &ExerciseWindow::finished, this, [this, entry, number, codes](pit::ExerciseEnd, int percent) {
            store_->record(entry, number, percent, codes);
        });
    w->setAttribute(Qt::WA_DeleteOnClose);
    // At 335,115 on the screen while the main window is at 25,25 [obs].
    w->move(pos() + QPoint(310, 90));
    w->show();
    return w;
}

int MainWindow::exerciseCount(const pit::Line& archive, const pit::Line& member)
{
    const auto key = std::make_pair(archive, member);
    const auto it = exerciseCounts_.find(key);
    if (it != exerciseCounts_.end()) return it->second;
    int n = 0;
    try {
        n = countExercises(pit::parse_exf(session_.data().records(archive, member)));
    } catch (const pit::FormatError&) {
    }
    exerciseCounts_[key] = n;
    return n;
}

std::vector<pit::TestRow> MainWindow::testRows()
{
    return store_->testRows([this](const pit::Line& a, const pit::Line& m) { return exerciseCount(a, m); });
}

void MainWindow::refreshTests()
{
    if (topics_) topics_->setTests(testRows());
}

ExerciseWindow* MainWindow::openTest(const pit::TestRow& row, const QString& section)
{
    std::optional<pit::Exercise> ex;
    try {
        ex = pickExercise(pit::parse_exf(session_.data().records(row.archive, row.member)), row.number - 1);
    } catch (const pit::FormatError&) {
    }
    if (!ex) return nullptr;
    auto* w = new ExerciseWindow(session_.folder(), res_, section, std::move(*ex), this);
    w->setTest(section, store_->name());
    connectTools(w);
    // The start goes in at once: a test left unfinished is not offered again (docs/tests.md).
    store_->testStarted(row.code, row.number);
    const pit::Line code = row.code;
    const int number = row.number;
    connect(w, &ExerciseWindow::finished, this, [this, w, code, number](pit::ExerciseEnd, int percent) {
        store_->testEnded(code, number, percent, w->seconds());
    });
    w->setAttribute(Qt::WA_DeleteOnClose);
    w->move(pos() + QPoint(310, 90));
    w->show();
    // The list keeps the test until it ends [obs: work/m6t/b1.png].
    return w;
}

namespace {

pit::Line foldName(pit::Line s)
{
    // Spaces removed and letters upper-cased, on both sides of the name comparison (1000:19a5).
    s.erase(std::remove(s.begin(), s.end(), ' '), s.end());
    for (auto& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

}  // namespace

TextbookWindow* MainWindow::openTextbook(const QString& name, const pit::Line& ids)
{
    // The tree's ids name the topic through PODRLS.DAT ("10=Obliczenia_liczbowe"); a node whose ids
    // are not listed (a section) opens nothing (1000:19a5).
    pit::Line topic;
    for (const auto& r : session_.bankRecords("PODRLS.DAT")) {
        if (r == "/E/") break;
        const std::size_t eq = r.find('=');
        if (eq == pit::Line::npos) continue;
        pit::Line key = r.substr(0, eq), want = ids;
        key.erase(std::remove(key.begin(), key.end(), ' '), key.end());
        want.erase(std::remove(want.begin(), want.end(), ' '), want.end());
        if (key != want) continue;
        topic = r.substr(eq + 1);
        topic.erase(std::remove(topic.begin(), topic.end(), ' '), topic.end());
        break;
    }
    if (topic.empty()) return nullptr;
    // The topic's lines in PODR.DAT, found by name (through GPOS.DAT in the original), then " ".
    pit::Lines lines;
    bool found = false;
    for (const auto& [tname, tlines] : pit::parse_textbook(session_.bankRecords("PODR.DAT"))) {
        if (foldName(tname) != foldName(topic)) continue;
        lines = tlines;
        found = true;
        break;
    }
    if (!found) {
        QMessageBox::information(this, QStringLiteral("Informacja"), QStringLiteral("Brak tematu."));
        return nullptr;
    }
    lines.push_back(" ");
    // A new topic replaces the open one at its place; the first opens 50 pixels from the screen's
    // right and bottom edges, 560 wide and 240 less high than the screen (1000:19a5).
    const QRect screen = this->screen() ? this->screen()->geometry() : QRect(0, 0, 1024, 768);
    QPoint at(screen.right() + 1 - 560 - 50, 0);
    const int height = screen.height() - 240;
    at.setY(screen.bottom() + 1 - height - 50);
    if (textbook_) {
        at = textbook_->pos();
        textbook_->close();
    }
    auto* w = new TextbookWindow(session_.folder(), res_, name, std::move(lines), this);
    w->setAttribute(Qt::WA_DeleteOnClose);
    // The window's frame is 4 pixels and its caption 26 more (work/m6x/a2.tree: client at 4,30).
    w->resize(560 - 8, height - 34);
    w->move(at);
    connect(w, &TextbookWindow::examplesRequested, this, [this](const pit::Line& code, const QString& label) {
        // The set's topic ids from TREE_ID.DAT, one per comma-separated code (1030:5c45).
        const auto values = pit::topic_ids(code, session_.bankRecords("TREE_ID.DAT"));
        const auto commas = static_cast<std::size_t>(std::count(code.begin(), code.end(), ','));
        const std::size_t count = std::min(values.size(), commas + 1);
        pit::Line setIds;
        for (std::size_t k = 0; k < count; ++k) setIds += (k ? "," : "") + std::to_string(values[k]);
        openTopic(label, setIds, true);
    });
    textbook_ = w;
    w->show();
    return w;
}
