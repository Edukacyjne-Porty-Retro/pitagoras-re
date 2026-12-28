#include "mainwindow.hpp"

#include "aboutdialog.hpp"
#include "helpwindow.hpp"
#include "printresults.hpp"
#include "exercisewindow.hpp"

#include "chooserdialog.hpp"
#include "pomocnik.hpp"
#include "sounds.hpp"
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
#include <QApplication>
#include <QCloseEvent>
#include <QDir>
#include <QLabel>
#include <QKeyEvent>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QSettings>
#include <QPainter>
#include <QRandomGenerator>
#include <QTime>
#include <QScreen>
#include <QSignalBlocker>
#include <QTimer>

#include <algorithm>
#include <cstdio>
#include <cctype>
#include <functional>

namespace {

// The main window's client area below the menu as it starts, and the toolbar strip (docs/ui.md).
constexpr int kClientWidth = 966;
constexpr int kClientHeight = 665;
constexpr int kToolbarHeight = 49;
// The smallest client area: the toolbar with the clock, and the Tematy window with its margin.
constexpr int kMinWidth = 640;
constexpr int kMinHeight = kToolbarHeight + 10 + 568 + 5;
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
constexpr int kCmdStdWindows = 515;  // Opcje → Standardowe ustawienia okien
constexpr int kCmdAbout = 308;       // Pomoc → O programie...
constexpr int kCmdPrint = 370;       // Wyniki → Drukuj wyniki... and the toolbar's Drukuj
constexpr int kCmdHelp = 307;        // Pomoc → Pitagoras and the toolbar's Pomoc
constexpr int kCmdPomocnik = 520;    // Opcje → Pomocnik
constexpr int kCmdSound = 521;       // Opcje → Dźwięk
constexpr int kCmdNotes = 305;       // Narzędzia → Notatnik, also the toolbar's Notes
constexpr int kCmdCalculator = 306;  // Narzędzia → Kalkulator
// The toolbar's Kalkulat. has a handler of its own, which warns when the calculator does not start
// (docs/tools.md); not a menu id.
constexpr int kCmdCalculatorButton = -306;

// Settings kept between runs (docs/ui.md#kept-between-runs).
const QString kKeyGeometry = QStringLiteral("mainWindow");
const QString kKeySound = QStringLiteral("sound");
const QString kKeyBackground = QStringLiteral("background");
const QString kKeyPomocnik = QStringLiteral("pomocnik");
const QString kKeyStudent = QStringLiteral("student");

// Exercises open at once, each with its chooser waiting (DS:3a7e, 1000:3b1b).
constexpr int kMostExercises = 5;

// The file an exercise window shows, for isOpen().
constexpr char kFileProperty[] = "pitFile";

QByteArray fileKey(const pit::Line& archive, const pit::Line& member)
{
    return (QByteArray::fromStdString(archive) + '/' + QByteArray::fromStdString(member)).toUpper();
}

// The client area: the button face, with a white line along its top and left edges [obs]. The work
// area follows its size.
class Client : public QWidget {
public:
    using QWidget::QWidget;
    void setWorkArea(QWidget* w, TopicsWindow* topics)
    {
        workArea_ = w;
        topics_ = topics;
        placeWorkArea();
    }
    QSize sizeHint() const override { return {kClientWidth, kClientHeight}; }

protected:
    void resizeEvent(QResizeEvent*) override { placeWorkArea(); }
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.fillRect(rect(), kFace);
        p.setPen(Qt::white);
        p.drawLine(0, 0, width() - 1, 0);
        p.drawLine(0, 0, 0, height() - 1);
    }

private:
    // As high as the whole client area, so its last 49 rows are out of sight (docs/ui.md).
    void placeWorkArea()
    {
        if (!workArea_) return;
        workArea_->setGeometry(0, kToolbarHeight, width(), height());
        topics_->resize(topics_->width(), TopicsWindow::heightFor(height()));
    }

    QWidget* workArea_ = nullptr;
    TopicsWindow* topics_ = nullptr;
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
    // The work area is the main window's own client area: a click there gives the main window the
    // keyboard, and with it the function keys (docs/ui.md#keyboard).
    setFocusPolicy(Qt::ClickFocus);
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
    ui::useOriginalKeys(this);
    const QString& folder = session.folder();
    setWindowTitle(QStringLiteral("Pitagoras"));
    auto* client = new Client(this);
    client->setMinimumSize(kMinWidth, kMinHeight);
    client->resize(kClientWidth, kClientHeight);
    setCentralWidget(client);

    background_ = new Background(folder, background, client);
    topics_ = new TopicsWindow(session, res, background_);
    topics_->move(5, 10);
    client->setWorkArea(background_, topics_);
    connect(topics_, &TopicsWindow::topicOpened, this, &MainWindow::openTopic);
    topics_->totals = [this](const pit::Line& group) { return store_->totals(group); };
    connect(topics_, &TopicsWindow::testOpened, this, &MainWindow::openTest);
    connect(topics_, &TopicsWindow::textbookOpened, this, &MainWindow::openTextbook);
    connect(topics_, &TopicsWindow::zadaniaSelected, this, &MainWindow::tematyRemark);
    connect(topics_, &TopicsWindow::podrecznikClicked, this, [this] { remark(29); });  // 1060:0939
    // The answer sounds: every *.snc and *.snw of the data folder (1000:51d8).
    effects_ = new SoundChannel(this);
    const QDir dir(folder);
    for (const QString& f : dir.entryList({QStringLiteral("*.snc")}, QDir::Files, QDir::Name | QDir::IgnoreCase))
        correctSounds_ << dir.filePath(f);
    for (const QString& f : dir.entryList({QStringLiteral("*.snw")}, QDir::Files, QDir::Name | QDir::IgnoreCase))
        wrongSounds_ << dir.filePath(f);
    store_->changed = [this] {
        refreshTests();
        topics_->update();
    };
    refreshTests();
    buildMenu(res);
    buildToolbar(res);
    resize(sizeHint());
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
    // Dźwięk: pressed (state 1) when the sound is off (1000:4ec8, 1000:22c9).
    soundButton_ = new ui::BitmapButton(res.bitmap(QStringLiteral("SND1")), res.bitmap(QStringLiteral("SND2")), client);
    soundButton_->setCheckable(true);
    soundButton_->move(496, 10);
    connect(soundButton_, &QAbstractButton::toggled, this, [this](bool pressed) { setSoundOn(!pressed); });

    auto* clock = new Clock(client);
    clock->setGeometry(560, 19, 70, 15);
}

void MainWindow::command(int id)
{
    if (id == kCmdExit)
        exitProgram();
    else if (id == kCmdSession) {
        SessionDialog dlg(session_, *store_, this);
        dlg.remark = [this](int n) { remark(n); };
        dlg.exec();
    } else if (id == kCmdTests) {
        // Both the menu item and the toolbar's Testy first turn Tematy to its Testy tab [obs:
        // work/iss/e0.png, g0.png].
        // With no test in the scope only a message [code 1000:0084; obs: work/cmp/f2.png].
        if (testRows().empty()) {
            QMessageBox::information(this, QStringLiteral("Informacja"),
                                     QString::fromUtf8("Aby zobaczyć wyniki testów musisz włączyć je w zakresie."));
            return;
        }
        topics_->showTab(2);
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
        if (QAction* a = menuAction(kCmdBackground)) {
            background_->setShowPicture(a->isChecked());
            keep(kKeyBackground, a->isChecked());
        }
    } else if (id == kCmdSound) {
        // 1000:13a6: the flag, the check mark and the toggle.
        setSoundOn(!soundOn_);
    } else if (id == kCmdPomocnik) {
        QAction* a = menuAction(kCmdPomocnik);
        togglePomocnik(a ? a->isChecked() : !pomocnik_);
    } else if (id == kCmdStdWindows)
        restoreWindows();
    else if (id == kCmdHelp)
        Help::contents();
    else if (id == kCmdAbout)
        openAbout();
    else if (id == kCmdPrint)
        printResults(this, resultsPage());  // hload.bin pit.hlp hlpindex: Help Topics [code 1000:2cf6, 2dcd] (docs/help.md)
}

void MainWindow::keyPressEvent(QKeyEvent* e)
{
    // The main window's function keys (1000:493c), each the same code as its menu command: F1 asks
    // for the empty help topic, so nothing opens; F8 clicks the sound toggle (DS:4144)
    // [code; obs: work/m7k] (docs/ui.md#keyboard).
    switch (e->key()) {
    case Qt::Key_F2: command(kCmdOverall); break;
    case Qt::Key_F3: command(kCmdSession); break;
    case Qt::Key_F4: command(kCmdProgress); break;
    case Qt::Key_F5: command(kCmdNotes); break;
    case Qt::Key_F6: command(kCmdZakres); break;
    case Qt::Key_F7: command(kCmdStudent); break;
    case Qt::Key_F8: command(kCmdSound); break;
    case Qt::Key_F9: command(kCmdAbout); break;
    default: QMainWindow::keyPressEvent(e); return;
    }
}

void MainWindow::openAbout()
{
    // Modeless, as the original creates and shows it [code 1000:243d].
    if (!about_) {
        about_ = new AboutDialog(session_.folder(), this);
        about_->setAttribute(Qt::WA_DeleteOnClose);
    }
    about_->show();
    about_->raise();
}

ResultsPage MainWindow::resultsPage()
{
    ResultsPage page;
    page.student = student_;
    page.date = QDate::currentDate();
    for (const pit::TreeNode& n : session_.zadaniaTree())  // as Tematy shows it [code 1060:436f]
        page.tree.push_back(n.raw);
    page.totals = [this](const pit::Line& group) { return store_->totals(group); };
    return page;
}

QAction* MainWindow::menuAction(int id) const
{
    for (QAction* a : menuBar()->findChildren<QAction*>())
        if (a->data().toInt() == id && a->isCheckable()) return a;
    return nullptr;
}

void MainWindow::keepSettings()
{
    const QSettings settings;
    restoreGeometry(settings.value(kKeyGeometry).toByteArray());
    setSoundOn(settings.value(kKeySound, true).toBool());
    pomocnikAtStart_ = settings.value(kKeyPomocnik, true).toBool();
    const bool picture = settings.value(kKeyBackground, true).toBool();
    background_->setShowPicture(picture);
    if (QAction* a = menuAction(kCmdBackground)) a->setChecked(picture);
    keepsSettings_ = true;
    qApp->installEventFilter(this);
}

void MainWindow::keep(const QString& key, const QVariant& value)
{
    if (keepsSettings_) QSettings().setValue(key, value);
}

bool MainWindow::eventFilter(QObject* o, QEvent* e)
{
    // Quitting closes every window, the Pomocnik perhaps before this one.
    if (o == qApp && e->type() == QEvent::Quit) quitting_ = true;
    return QMainWindow::eventFilter(o, e);
}

void MainWindow::setSoundOn(bool on)
{
    soundOn_ = on;
    keep(kKeySound, on);
    if (QAction* a = menuAction(kCmdSound)) a->setChecked(on);
    if (soundButton_ && soundButton_->isChecked() == on) {
        const QSignalBlocker block(soundButton_);
        soundButton_->setChecked(!on);
        soundButton_->update();
    }
}

void MainWindow::startPomocnik()
{
    // Message 0x5a9 (1000:01b3): run the Pomocnik and check Opcje → Pomocnik.
    togglePomocnik(pomocnikAtStart_);
}

Pomocnik* MainWindow::pomocnik() const
{
    return pomocnik_;
}

bool MainWindow::pomocnikTicked() const
{
    const QAction* a = menuAction(kCmdPomocnik);
    return a && a->isChecked();
}

void MainWindow::togglePomocnik(bool on)
{
    // 1000:1464. Off: stop its sound and close it. On: start it unless it is there.
    if (QAction* a = menuAction(kCmdPomocnik)) a->setChecked(on);
    keep(kKeyPomocnik, on);
    if (on) {
        if (!pomocnik_) {
            pomocnik_ = new Pomocnik(session_.folder(), !soundOn_, this);
            pomocnik_->closed = [this] {
                if (QAction* a = menuAction(kCmdPomocnik)) a->setChecked(false);
                if (!quitting_) keep(kKeyPomocnik, false);
            };
            pomocnik_->show();
        }
    } else if (pomocnik_) {
        pomocnik_->stopVoice();
        pomocnik_->close();
    }
}

void MainWindow::remark(int number)
{
    // Every send stops this window's sound first; lParam is the toggle's state (sound off).
    effects_->stop();
    if (number > 0 && qEnvironmentVariableIntValue("PIT_TRACE_SOUND"))
        std::fprintf(stderr, "remark: %d%s\n", number, pomocnik_ ? "" : " (no Pomocnik)");
    if (pomocnik_ && number > 0) pomocnik_->remark(number, !soundOn_);
}

void MainWindow::tematyRemark(const pit::Line& ids)
{
    // 1000:2576: the panel's score and solved bars decide; remark 14 only when the student dialog
    // or Zakres has not run since the last selection.
    if (!topics_->totals) return;
    const pit::Totals t = topics_->totals("[" + ids + "]");
    if (t.score < 40 && t.solved != 0)
        remark(10);
    else if (t.score >= 40 && t.score <= 79)
        remark(11);
    else if (t.score >= 80)
        remark(12);
    if (t.solved == 0 && !tematyQuiet_) remark(14);
    tematyQuiet_ = false;
}

void MainWindow::restoreWindows()
{
    // 1000:4d08: only with no exercise window or chooser open.
    bool open = chooser_ && chooser_->isVisible();
    for (ExerciseWindow* w : findChildren<ExerciseWindow*>())
        if (w->isVisible()) open = true;
    if (open) {
        QMessageBox::information(this, QStringLiteral("Problem"),
                                 QString::fromUtf8("Aby zmiany odniosły skutek, okna z zadaniami muszą być zamknięte."));
        return;
    }
    QMessageBox::information(this, QStringLiteral("Informacja"),
                             QString::fromUtf8("Zostały przywrócone standardowe ustawienia okien."));
    exercisePlace_.reset();
    // The port keeps the main window's place and size too.
    if (isMaximized() || isFullScreen()) showNormal();
    resize(sizeHint());
    move(25, 25);
}

void MainWindow::placeExercise(ExerciseWindow* w)
{
    // 1030:db56: without a saved place, 50 pixels from the screen's right edge and 115 from its top,
    // down to 50 above its bottom.
    if (exercisePlace_) {
        w->openAt(exercisePlace_->size());
        w->move(exercisePlace_->topLeft());
        return;
    }
    const QScreen* s = this->screen();
    const QRect screen = s ? s->geometry() : QRect(0, 0, 1024, 768);
    w->openAt(ExerciseWindow::openingSize(screen, s ? s->availableGeometry() : screen));
    w->move(screen.right() + 1 - (w->width() + 8) - 50, screen.top() + 115);
}

void MainWindow::connectExercise(ExerciseWindow* w, bool example)
{
    connectTools(w);
    connect(w, &ExerciseWindow::remark, this, &MainWindow::remark);
    connect(w, &ExerciseWindow::answerSound, this, [this](bool correct) {
        // A random file of the list, when the sound is on (1030:71f7, 1030:7f17).
        const QStringList& list = correct ? correctSounds_ : wrongSounds_;
        if (soundOn_ && !list.isEmpty())
            effects_->play(list.at(static_cast<int>(QRandomGenerator::global()->bounded(list.size()))));
    });
    // The place and size are kept when the window closes (1030:deca), for the next one.
    connect(w, &ExerciseWindow::closing, this, [this, w] {
        exercisePlace_ = w->isMaximized() ? w->normalGeometry() : QRect(w->pos(), w->size());
    });
    placeExercise(w);
    (void)example;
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
    chooseStudent(false);
}

void MainWindow::chooseStudentAtStart()
{
    chooseStudent(true);
}

void MainWindow::chooseStudent(bool atStart)
{
    tematyQuiet_ = true;  // 1028:1056
    StudentDialog dlg(session_.folder(), *store_, this,
                      !student_.isEmpty() ? student_
                      : keepsSettings_    ? QSettings().value(kKeyStudent).toString()
                                          : QString());
    if (atStart) remark(27);  // 1028:1a8d
    if (dlg.exec() == QDialog::Accepted) {
        // The student already chosen: nothing happens, the session goes on [code 1028:147a; obs:
        // work/cmp/p3.png]. Another one: first the summary of the session that ends, whose OK and
        // Anuluj both go on to the new student [code 1028:14f0; obs: work/cmp/r2.png, s2.png].
        if (store_->active() && dlg.student() == student_ && store_->names().contains(student_)) return;
        if (store_->active() && dlg.student() != student_) {
            SummaryDialog summary(session_, *store_, this);
            summary.exec();
        }
        setStudent(dlg.student());
        keep(kKeyStudent, dlg.student());
    }
}

void MainWindow::setStudent(const QString& name)
{
    student_ = name;
    store_->choose(name);
    refreshTests(true);  // the last row [obs: work/iss/e0.png]
    if (chooser_) chooser_->update();  // the new student's previous result
}

void MainWindow::exitProgram()
{
    // "Do zobaczenia!" (1000:3627), before the summary [obs: work/m6p/b2.png].
    remark(28);
    if (store_->active()) {
        SummaryDialog dlg(session_, *store_, this);
        if (dlg.exec() != QDialog::Accepted) {
            quitting_ = false;
            return;
        }
        store_->save();
    }
    leaving_ = true;
    close();
}

void MainWindow::closeEvent(QCloseEvent* e)
{
    if (leaving_ || !store_->active()) {
        store_->save();
        keep(kKeyGeometry, saveGeometry());
        // Message 0x4c7 ends the Pomocnik (1000:3287).
        quitting_ = true;
        if (pomocnik_) pomocnik_->close();
        e->accept();
        return;
    }
    e->ignore();
    QTimer::singleShot(0, this, &MainWindow::exitProgram);
}

void MainWindow::openZakres()
{
    tematyQuiet_ = true;  // 1010:02ab
    ZakresDialog dlg(session_.scope(), session_.installedLevels(), res_, this);
    if (dlg.exec() != QDialog::Accepted) return;
    const pit::Lines levels = session_.levels();
    session_.setScope(dlg.scope());
    // The original leaves open choosers as they are; the port closes them, also those waiting behind
    // an exercise, as their files may no longer be in the scope.
    if (session_.levels() != levels)
        for (ChooserDialog* c : findChildren<ChooserDialog*>()) c->deleteLater();
    store_->scopeChanged();
    topics_->reload();
    refreshTests(true);  // the last row [obs: work/iss/i1.png]
}

void MainWindow::openTopic(const QString& name, const pit::Line& ids, bool examples)
{
    // The chooser is not modal: another topic, or Przykłady, refills the visible one. While its
    // exercise is open it is hidden, then it comes back; meanwhile another topic gets a chooser of its
    // own, up to five [code 1000:3b05, 1000:45f6; obs: work/iss, work/cmp/c1.tree]
    // (docs/ui.md#the-chooser-lista-zadań).
    int waiting = 0;
    for (const ChooserDialog* c : findChildren<ChooserDialog*>())
        if (c != chooser_) ++waiting;
    if (waiting >= kMostExercises) {
        QMessageBox::warning(this, QStringLiteral("Komunikat"), QString::fromUtf8("Masz za dużo otwartych zadań."));
        return;
    }
    auto* dlg = new ChooserDialog(session_, name, ids, examples, this);
    dlg->setAttribute(Qt::WA_DeleteOnClose, false);
    dlg->previous = [this](const pit::ChooserEntry& e) { return store_->previous(e); };
    dlg->remark = [this](int n) { remark(n); };
    if (dlg->empty()) {
        delete dlg;
        if (examples) {
            // [code 1000:3c51; obs: work/cmp/i1.png]
            QMessageBox::information(
                this, QStringLiteral("Komunikat"),
                QString::fromUtf8("Brak przykładów przy aktualnie wybranym zakresie zadaniowym."));
            return;
        }
        // W_NO1 + " " + W_NO2 in a box titled W_ERR (1020:1be7).
        QMessageBox::warning(this, session_.word("W_ERR"),
                             session_.word("W_NO1") + QLatin1Char(' ') + session_.word("W_NO2"));
        return;
    }
    connect(dlg, &QDialog::rejected, dlg, &QObject::deleteLater);
    connect(dlg, &QDialog::accepted, this, [this, dlg, name, examples] {
        ExerciseWindow* w = nullptr;
        if (dlg->chosen() && isOpen(*dlg->chosen())) {
            // [code 1000:3839; obs: work/cmp/a5.png]
            QMessageBox box(QMessageBox::NoIcon, QStringLiteral("Uwaga!"), QStringLiteral("Zadanie aktualnie otwarte."),
                            QMessageBox::Ok, this);
            box.exec();
        } else if (dlg->chosen()) {
            w = openExercise(name, *dlg->chosen(), -1, examples);
        }
        if (!w) {
            dlg->comeBack();
            return;
        }
        // It waits behind the exercise until that has closed and its result is recorded; then it is
        // the visible one, in place of a chooser opened since.
        if (chooser_ == dlg) chooser_ = nullptr;
        connect(w, &ExerciseWindow::closing, dlg, [this, dlg] {
            if (leaving_) return;
            if (chooser_ && chooser_ != dlg) {
                chooser_->hide();
                chooser_->deleteLater();
            }
            chooser_ = dlg;
            dlg->comeBack();
        }, Qt::QueuedConnection);
    });
    if (chooser_) {
        dlg->move(chooser_->pos());
        chooser_->hide();
        chooser_->deleteLater();
    } else {
        // At 464,210 with the main window at 25,25, beside most of Tematy [obs: work/iss/a0.tree].
        QPoint at = pos() + QPoint(439, 185);
        if (const QScreen* s = screen()) {
            const QRect r = s->availableGeometry();
            at.setX(std::max(r.left(), std::min(at.x(), r.right() - dlg->width() - 8)));
            at.setY(std::max(r.top(), std::min(at.y(), r.bottom() - dlg->height() - 40)));
        }
        dlg->move(at);
    }
    chooser_ = dlg;
    dlg->announce();
    dlg->show();
    dlg->raise();
    dlg->activateWindow();
}

bool MainWindow::isOpen(const pit::ChooserEntry& entry) const
{
    // By file, not by exercise: the original compares the file's name (DS:4118).
    for (const ExerciseWindow* w : findChildren<ExerciseWindow*>())
        if (w->isVisible() && w->property(kFileProperty) == fileKey(entry.archive, entry.member)) return true;
    return false;
}

ExerciseWindow* MainWindow::openExercise(const QString& topic, const pit::ChooserEntry& entry, int index,
                                         bool example)
{
    // The exercise is chosen again, apart from the chooser's preview: the student's record of the file
    // decides (docs/results.md#which-exercise-a-file-opens-with).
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
    w->setProperty(kFileProperty, fileKey(entry.archive, entry.member));
    connectExercise(w, example);
    if (example)
        w->setExample(topic);
    else
        connect(w, &ExerciseWindow::finished, this, [this, entry, number, codes](pit::ExerciseEnd, int percent) {
            store_->record(entry, number, percent, codes);
        });
    w->setAttribute(Qt::WA_DeleteOnClose);
    w->show();
    if (!example) remark(30);  // "Powodzenia!" (1030:d76c)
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

void MainWindow::refreshTests(bool selectLast)
{
    if (topics_) topics_->setTests(testRows(), selectLast);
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
    w->setProperty(kFileProperty, fileKey(row.archive, row.member));
    w->setTest(section, store_->name());
    connectExercise(w, false);
    // The start goes in at once: a test left unfinished is not offered again (docs/tests.md).
    store_->testStarted(row.code, row.number);
    const pit::Line code = row.code;
    const int number = row.number;
    connect(w, &ExerciseWindow::finished, this, [this, w, code, number](pit::ExerciseEnd, int percent) {
        store_->testEnded(code, number, percent, w->seconds());
    });
    w->setAttribute(Qt::WA_DeleteOnClose);
    w->show();
    remark(30);  // test mode is not example mode (1030:d76c)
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
