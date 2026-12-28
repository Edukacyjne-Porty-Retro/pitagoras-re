// Qt 6 front end: the main window and the student dialog (M5), and the viewer for checking text,
// maths and pictures against the original (M3):
//
//   pitagoras --data <folder>                       the program
//   pitagoras --data <folder> --screen main|student|zakres --png <file>   one screen, offscreen
//   pitagoras --data <folder> --screen chooser --topic <name> [--question N] --png <file>
//   pitagoras --data <folder> --screen exercise --topic <name> [--question N] [--hint] [--pane] --png <file>
//     (--hint: the hints window after one click on Wskazówka; --pane: the picture pane open)
//
//   pitagoras --data <folder> --show <archive>/<member>[#exercise] [--png <file>]
//   pitagoras --data <folder> --show <archive>/<textbook>.DAT#<topic name or number> [--png <file>]
//   pitagoras --data <folder> --show <archive>/<member>#<exercise> --pane [--png <file>]
//   pitagoras --data <folder> --show <archive>/<member>#<exercise> --hint [--png <file>]
// --ops prints the page's drawing operations, laid out with the real fonts, to stdout.

#include "datafolder.hpp"
#include "exeresources.hpp"
#include "exercisewindow.hpp"
#include "widgets.hpp"
#include "chooserdialog.hpp"
#include "mainwindow.hpp"
#include "session.hpp"
#include "topicswindow.hpp"
#include "helpwindow.hpp"
#include "printresults.hpp"
#include "pomocnik.hpp"
#include "zakresdialog.hpp"
#include "pagelayout.hpp"
#include "pagepainter.hpp"
#include "resultswindows.hpp"
#include "studentdialog.hpp"
#include "studentstore.hpp"
#include "textbookwindow.hpp"

#include "pit/markup.hpp"
#include "pit/mathlayout.hpp"
#include "pit/picture.hpp"
#include "pit/version.hpp"

#include <QAction>
#include <QApplication>
#include <QCommandLineParser>
#include <QDialog>
#include <QElapsedTimer>
#include <QImage>
#include <QKeyEvent>
#include <QWheelEvent>
#include <QMouseEvent>
#include <QLabel>
#include <QMainWindow>
#include <QPainter>
#include <QPixmap>
#include <QScrollArea>
#include <QString>
#include <QMessageBox>
#include <QKeySequence>
#include <QPointer>
#include <QTimer>

#include <algorithm>
#include <cstdio>
#include <memory>
#include <optional>
#include <utility>

namespace {

// Page geometry of the viewer: the text page's first line top is traced (docs/render.md#text-lines);
// the width is a placeholder until the windows are ported.
constexpr int kPageWidth = 640;
constexpr int kTop = 2;

bool printOps = false;  // --ops

void dumpOps(const std::vector<pit::DrawOp>& ops)
{
    if (!printOps) return;
    for (const auto& op : ops) std::printf("%s\n", pit::describe(op).c_str());
}


QImage paintPage(PageFonts& fonts, const std::vector<pit::DrawOp>& ops, int height)
{
    dumpOps(ops);
    QImage img(kPageWidth, std::max(height + kTop, 100), QImage::Format_RGB32);
    img.fill(Qt::white);
    QPainter p(&img);
    paintOps(p, fonts, ops);
    return img;
}

PageFonts openFonts(const QString& data)
{
    PageFonts fonts(data);
    if (!fonts.symbolLoaded()) std::fputs("pitagoras: PIT-SMB.TTF not found, symbols will be wrong\n", stderr);
    return fonts;
}

bool endsWithDat(const std::string& name)
{
    return QString::fromStdString(name).endsWith(QStringLiteral(".DAT"), Qt::CaseInsensitive);
}

QImage renderTopic(const QString& data, const std::string& archive, const std::string& member,
                   const QString& which)
{
    const std::vector<pit::Topic> topics =
        pit::parse_textbook(pit::member_records(data.toStdString(), archive, member));
    bool isNumber = false;
    const int number = which.toInt(&isNumber);
    const pit::Topic* topic = nullptr;
    for (std::size_t i = 0; i < topics.size() && !topic; ++i) {
        const bool hit = isNumber ? static_cast<int>(i) + 1 == number
                                  : QString::fromStdString(topics[i].first).trimmed().compare(which, Qt::CaseInsensitive) == 0;
        if (hit) topic = &topics[i];
    }
    if (!topic) throw pit::FormatError("no topic " + which.toStdString() + " in " + member);
    PageFonts fonts = openFonts(data);
    std::vector<pit::DrawOp> ops;
    pit::Rgb color;
    const int y = layoutBlock(topic->second, kTop, fonts, ops, color, pit::PictureAdvance::Lowest);
    return paintPage(fonts, ops, y);
}

// The picture pane of the exercise's first question with pictures, as its client area: the outer
// window size from layout_pane less the 4-pixel frame on each side (ui.md). The caption, a child
// window over the client's top, is not drawn.
QImage renderPane(const QString& data, const std::string& archive, const std::string& member, int number)
{
    const pit::ExerciseFile f = pit::parse_exf(pit::member_records(data.toStdString(), archive, member));
    if (number < 1 || static_cast<std::size_t>(number) > f.exercises.size() || !f.exercises[number - 1])
        throw pit::FormatError("no exercise " + std::to_string(number) + " in " + member);
    for (const auto& q : f.exercises[number - 1]->questions) {
        if (!q.pictures) continue;
        PageFonts fonts = openFonts(data);
        std::vector<pit::DrawOp> ops;
        const pit::PaneSize size = pit::layout_pane(*q.pictures, fonts, &ops);
        dumpOps(ops);
        constexpr int kFrame = 4;
        QImage img(size.width - 2 * kFrame, size.height - 2 * kFrame, QImage::Format_RGB32);
        img.fill(Qt::white);
        QPainter p(&img);
        paintOps(p, fonts, ops);
        return img;
    }
    throw pit::FormatError("exercise " + std::to_string(number) + " in " + member + " has no pictures");
}

// The hints page ("Wskazówki") of the exercise's first question with a help block, or of question
// `question` (1-based) when it is not 0: the whole block as one page, pictures advancing by the
// window rule (render.md#the-block).
QImage renderHint(const QString& data, const std::string& archive, const std::string& member, int number,
                  int question)
{
    const pit::ExerciseFile f = pit::parse_exf(pit::member_records(data.toStdString(), archive, member));
    if (number < 1 || static_cast<std::size_t>(number) > f.exercises.size() || !f.exercises[number - 1])
        throw pit::FormatError("no exercise " + std::to_string(number) + " in " + member);
    int index = 0;
    for (const auto& q : f.exercises[number - 1]->questions) {
        ++index;
        if (!q.help || (question != 0 && index != question)) continue;
        PageFonts fonts = openFonts(data);
        std::vector<pit::DrawOp> ops;
        pit::Rgb color;
        int y = layoutBlock(*q.help, kTop, fonts, ops, color, pit::PictureAdvance::Window);
        // The revealed part of the hints ends with the same rule as a [NX] page break
        // (render.md#text-lines); the whole block is shown here, so it closes the block.
        if (q.help->empty() || pit::classify(q.help->back()).cls != pit::LineClass::Page) y = pageRule(y, ops, kPageWidth);
        return paintPage(fonts, ops, y);
    }
    throw pit::FormatError("exercise " + std::to_string(number) + " in " + member + " has no help");
}

QImage renderExercise(const QString& data, const std::string& archive, const std::string& member, int number)
{
    const pit::ExerciseFile f = pit::parse_exf(pit::member_records(data.toStdString(), archive, member));
    if (number < 1 || static_cast<std::size_t>(number) > f.exercises.size() || !f.exercises[number - 1])
        throw pit::FormatError("no exercise " + std::to_string(number) + " in " + member);
    const pit::Exercise& ex = *f.exercises[number - 1];

    PageFonts fonts = openFonts(data);
    std::vector<pit::DrawOp> ops;
    pit::Rgb color;
    int y = kTop;
    if (ex.text) y = layoutBlock(*ex.text, y, fonts, ops, color);
    for (const auto& q : ex.questions) {
        if (!q.text) continue;
        y += 20;
        y = layoutBlock(*q.text, y, fonts, ops, color);
    }
    return paintPage(fonts, ops, y);
}

} // namespace

int main(int argc, char** argv)
{
    // HiDPI (docs/ui.md#hidpi): the original's windows are pixel art, so the screen's scale factor is
    // rounded down to a whole number (1.25 and 1.5 give 1, 1.75 to 2.9 give 2): every pixel becomes
    // a square of whole pixels, and the fixed-size windows still fit the screen. The environment
    // variable QT_SCALE_FACTOR_ROUNDING_POLICY (e.g. PassThrough) chooses otherwise.
    if (qEnvironmentVariableIsEmpty("QT_SCALE_FACTOR_ROUNDING_POLICY"))
        QGuiApplication::setHighDpiScaleFactorRoundingPolicy(Qt::HighDpiScaleFactorRoundingPolicy::RoundPreferFloor);
    QApplication app(argc, argv);
    ui::installOriginalKeys();  // Escape, Tab and Return as in the original's windows (docs/ui.md#keyboard)
    QApplication::setApplicationName(QStringLiteral("Pitagoras"));
    QApplication::setApplicationVersion(QString::fromUtf8(pit::port_version().data(),
                                                          static_cast<qsizetype>(pit::port_version().size())));

    QCommandLineParser cli;
    cli.addHelpOption();
    cli.addVersionOption();
    // Without --data the app uses the folder chosen on first run (datafolder.hpp); --show still
    // defaults to "Pitagoras 2000" in the current folder.
    const QCommandLineOption dataOpt(QStringLiteral("data"), QStringLiteral("The original's folder."),
                                     QStringLiteral("folder"), QStringLiteral("Pitagoras 2000"));
    const QCommandLineOption showOpt(QStringLiteral("show"),
                                     QStringLiteral("Show an exercise, <archive>/<member>[#number], or a textbook topic, <archive>/<member>.DAT#<name or number>."),
                                     QStringLiteral("exercise"));
    const QCommandLineOption pngOpt(QStringLiteral("png"), QStringLiteral("Save the page as PNG and quit."),
                                    QStringLiteral("file"));
    const QCommandLineOption paneOpt(QStringLiteral("pane"),
                                     QStringLiteral("Show the exercise's picture pane instead of its text."));
    const QCommandLineOption opsOpt(QStringLiteral("ops"),
                                    QStringLiteral("Print the drawing operations (real fonts) to stdout."));
    const QCommandLineOption hintOpt(QStringLiteral("hint"),
                                     QStringLiteral("Show the exercise's hints page instead of its text."));
    const QCommandLineOption questionOpt(QStringLiteral("question"),
                                         QStringLiteral("With --hint: the question (1-based) instead of the first with hints."),
                                         QStringLiteral("number"), QStringLiteral("0"));
    const QCommandLineOption screenOpt(QStringLiteral("screen"),
                                       QStringLiteral("Draw one screen (main, pomocnik, student, zakres, chooser, exercise, summary, overall, session, progress, testy, test, testresult, tests, textbook, example) offscreen; with --png."),
                                       QStringLiteral("name"));
    const QCommandLineOption backgroundOpt(QStringLiteral("background"),
                                           QStringLiteral("Use this *.btm instead of a random one."),
                                           QStringLiteral("file"));
    const QCommandLineOption dateOpt(QStringLiteral("date"), QStringLiteral("With --screen printout: the date (yyyy-mm-dd)."),
                                     QStringLiteral("date"));
    const QCommandLineOption topicOpt(QStringLiteral("topic"), QStringLiteral("The topic for --screen chooser or exercise."),
                                      QStringLiteral("name"));
    const QCommandLineOption typeOpt(QStringLiteral("type"),
                                     QStringLiteral("With --screen exercise: a step typed into the answer field (repeatable)."),
                                     QStringLiteral("step"));
    const QCommandLineOption itemOpt(QStringLiteral("item"),
                                     QStringLiteral("With --screen chooser or exercise: the list's file N (1-based) instead of the first."),
                                     QStringLiteral("number"));
    const QCommandLineOption revealsOpt(QStringLiteral("reveals"),
                                        QStringLiteral("With --screen exercise: open the hints and click Wskazówka N times."),
                                        QStringLiteral("number"));
    const QCommandLineOption studentOpt(QStringLiteral("student"),
                                        QStringLiteral("With --screen: choose this student first (the port's student files)."),
                                        QStringLiteral("name"));
    const QCommandLineOption percentOpt(QStringLiteral("percent"),
                                        QStringLiteral("With --screen testresult: the score."), QStringLiteral("number"),
                                        QStringLiteral("0"));
    const QCommandLineOption secondsOpt(QStringLiteral("seconds"),
                                        QStringLiteral("With --screen testresult: the time in seconds."),
                                        QStringLiteral("number"), QStringLiteral("0"));
    const QCommandLineOption pagesOpt(QStringLiteral("pages"),
                                      QStringLiteral("With --screen textbook: Page Down N times."), QStringLiteral("number"),
                                      QStringLiteral("0"));
    const QCommandLineOption linesOpt(QStringLiteral("lines"),
                                      QStringLiteral("With --screen textbook: the down arrow N times, before --pages."),
                                      QStringLiteral("number"), QStringLiteral("0"));
    const QCommandLineOption commandOpt(QStringLiteral("command"),
                                        QStringLiteral("With --screen: run a menu command by its id first (repeatable; "
                                                       "-306 is the toolbar's Kalkulat.)."),
                                        QStringLiteral("id"));
    const QCommandLineOption toolOpt(QStringLiteral("tool"),
                                     QStringLiteral("With --screen exercise: click the toolbar button at this position "
                                                    "(1-based from the left; repeatable), after --type."),
                                     QStringLiteral("position"));
    const QCommandLineOption tipOpt(QStringLiteral("tip"), QStringLiteral("Draw a button's tip with this text; with --png."),
                                    QStringLiteral("text"));
    const QCommandLineOption keyOpt(QStringLiteral("key"),
                                    QStringLiteral("With --screen: press KEY (Escape, Return, Tab, F9, ...) in the first modal "
                                                   "window that opens, or else in the main window; repeatable."),
                                    QStringLiteral("KEY"));
    const QCommandLineOption sizeOpt(QStringLiteral("size"), QStringLiteral("With --screen: resize the window to WxH before drawing it."),
                                     QStringLiteral("WxH"));
    const QCommandLineOption wheelOpt(QStringLiteral("wheel"),
                                      QStringLiteral("With --screen: turn the wheel N notches down (negative: up) at X,Y of the window."),
                                      QStringLiteral("N,X,Y"));
    const QCommandLineOption keepOpt(QStringLiteral("keep-settings"),
                                     QStringLiteral("With --screen main: restore and save the window and options as a normal run "
                                                    "does, and close the main window at the end."));
    const QCommandLineOption closeHelperOpt(QStringLiteral("close-pomocnik"),
                                            QStringLiteral("With --screen main: start the Pomocnik and close it by its own button."));
    cli.addOptions({keyOpt, sizeOpt, wheelOpt, keepOpt, closeHelperOpt});
    cli.addOptions({dataOpt, showOpt, pngOpt, paneOpt, opsOpt, hintOpt, questionOpt, screenOpt, backgroundOpt, topicOpt, dateOpt,
                    typeOpt, itemOpt, revealsOpt, tipOpt, studentOpt, percentOpt, secondsOpt, pagesOpt, linesOpt, commandOpt, toolOpt});
    cli.process(app);
    printOps = cli.isSet(opsOpt);

    if (cli.isSet(tipOpt)) {
        ui::showTip(cli.value(tipOpt), QPoint(0, 0));
        QApplication::processEvents();
        return ui::tipWidget()->grab().save(cli.value(pngOpt)) ? 0 : 1;
    }

    if (!cli.isSet(showOpt)) {
        QApplication::setOrganizationName(QStringLiteral("pitagoras-re"));
        // With --screen, dialogs opened before the main window close at once as if OK was pressed,
        // so the first-run folder dialog takes the folder it starts in.
        QTimer early;
        if (cli.isSet(screenOpt)) {
            QObject::connect(&early, &QTimer::timeout, [] {
                if (auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
                    if (auto* box = qobject_cast<QMessageBox*>(d))
                        std::fprintf(stderr, "message: %s: %s\n", qPrintable(box->windowTitle()), qPrintable(box->text()));
                    d->accept();
                }
            });
            early.start(10);
        }
        const QString data = resolveDataFolder(cli.isSet(dataOpt) ? cli.value(dataOpt) : QString());
        early.stop();
        if (data.isEmpty()) {
            std::fprintf(stderr, "pitagoras: no data folder chosen\n");
            return 1;
        }
        try {
            const ExeResources res(data);
            Session session(data);
            Help::setFolder(data);
            MainWindow main(session, res, cli.value(backgroundOpt));
            if (cli.isSet(screenOpt)) {
                const QString name = cli.value(screenOpt);
                QWidget* w = &main;
                if (cli.isSet(keepOpt)) {
                    main.keepSettings();
                    main.startPomocnik();
                }
                if (cli.isSet(studentOpt))
                    main.setStudent(cli.value(studentOpt));
                StudentDialog dlg(data, main.store(), &main);
                ZakresDialog zakres(session.scope(), session.installedLevels(), res, &main);
                std::unique_ptr<QDialog> results;
                std::unique_ptr<ChooserDialog> chooser;
                ExerciseWindow* exercise = nullptr;
                bool exerciseAlive = true;
                // Message boxes opened by typed answers close at once, as if OK was pressed.
                QTimer closer;
                // --key: pressed once in the first modal window, which reports whether it closed.
                const QStringList pressKeys = cli.values(keyOpt);
                bool keysPressed = pressKeys.isEmpty();
                auto press = [&pressKeys](QWidget* target) {
                    for (const QString& k : pressKeys) {
                        const QKeySequence seq = QKeySequence::fromString(k);
                        if (seq.isEmpty()) continue;
                        QWidget* to = target->focusWidget() ? target->focusWidget() : target;
                        QKeyEvent ev(QEvent::KeyPress, seq[0].key(), seq[0].keyboardModifiers());
                        QApplication::sendEvent(to, &ev);
                    }
                };
                QObject::connect(&closer, &QTimer::timeout, [&] {
                    if (!keysPressed)
                        if (QWidget* m = QApplication::activeModalWidget()) {
                            keysPressed = true;
                            const QString title = m->windowTitle();
                            QPointer<QWidget> alive(m);
                            press(m);
                            std::fprintf(stderr, "keys: %s: %s\n", qPrintable(title),
                                         alive && alive->isVisible() ? "still open" : "closed");
                        }
                    if (QWidget* m = QApplication::activeModalWidget()) {
                        // A message box's title and text go to stderr, for checking.
                        if (auto* box = qobject_cast<QMessageBox*>(m))
                            std::fprintf(stderr, "message: %s: %s\n", qPrintable(box->windowTitle()), qPrintable(box->text()));
                        else if (!pressKeys.isEmpty())
                            std::fprintf(stderr, "window: %s\n", qPrintable(m->windowTitle()));
                        if (auto* d = qobject_cast<QDialog*>(m)) d->accept();
                    }
                });
                closer.start(10);
                // --command: menu commands (by id; -306 is the toolbar's Kalkulat.), run in order.
                for (const QString& c : cli.values(commandOpt)) {
                    // A menu item as a click on it, which also flips its check mark.
                    QAction* item = nullptr;
                    for (QAction* a : main.findChildren<QAction*>())
                        if (a->data().isValid() && a->data().toInt() == c.toInt()) item = a;
                    if (item) item->trigger();
                    else main.command(c.toInt());
                }
                if (!keysPressed && name == QLatin1String("main")) {
                    keysPressed = true;
                    press(&main);
                }
                // --type steps: text typed into the answer field, or :left :right :up :down :bs :del
                // :frac :root :pow :clear :ret, or :click:X,Y in the field.
                auto typeSteps = [&](ExerciseWindow* target) {
                    AnswerEditor* ed = target->answerEditor();
                    for (const QString& step : cli.values(typeOpt)) {
                        const std::pair<const char*, int> keys[] = {
                            {":left", Qt::Key_Left}, {":right", Qt::Key_Right}, {":up", Qt::Key_Up},
                            {":down", Qt::Key_Down}, {":bs", Qt::Key_Backspace}, {":del", Qt::Key_Delete},
                            {":ret", Qt::Key_Return}, {":f1", Qt::Key_F1}};
                        const std::pair<const char*, int> buttons[] = {
                            {":frac", 0}, {":root", 1}, {":pow", 2}, {":clear", 11}};
                        bool done = false;
                        for (const auto& [kname, key] : keys)
                            if (step == QLatin1String(kname)) {
                                QKeyEvent ev(QEvent::KeyPress, key, Qt::NoModifier);
                                QApplication::sendEvent(ed, &ev);
                                done = true;
                            }
                        for (const auto& [bname, i] : buttons)
                            if (step == QLatin1String(bname)) {
                                ed->keyButton(i)->click();
                                done = true;
                            }
                        if (!done && step.startsWith(QStringLiteral(":click:"))) {
                            const QStringList xy = step.mid(7).split(u',');
                            const QPointF at(xy.value(0).toInt(), xy.value(1).toInt());
                            QMouseEvent ev(QEvent::MouseButtonPress, at, ed->mapToGlobal(at), Qt::LeftButton,
                                           Qt::LeftButton, Qt::NoModifier);
                            QApplication::sendEvent(ed, &ev);
                            done = true;
                        }
                        if (!done)
                            for (const QChar c : step) {
                                QKeyEvent ev(QEvent::KeyPress, 0, Qt::NoModifier, QString(c));
                                QApplication::sendEvent(ed, &ev);
                            }
                    }
                };
                if (name == QStringLiteral("printout")) {
                    // Drukuj wyniki's page on A4 at 150 dpi (1240 × 1754 pixels), white.
                    QImage page(1240, 1754, QImage::Format_RGB32);
                    page.fill(Qt::white);
                    QPainter p(&page);
                    p.setRenderHint(QPainter::Antialiasing, false);
                    ResultsPage printed = main.resultsPage();
                    if (cli.isSet(dateOpt)) printed.date = QDate::fromString(cli.value(dateOpt), Qt::ISODate);
                    paintResultsPage(p, page.width(), page.height(), printed);
                    p.end();
                    return page.save(cli.value(pngOpt)) ? 0 : 1;
                }
                if (name == QStringLiteral("about")) {
                    main.openAbout();
                    w = main.about();
                } else if (name == QStringLiteral("help") || name == QStringLiteral("helpcontents")) {
                    // A help topic by its context string (--topic), or the contents of Pit.cnt.
                    if (name == QStringLiteral("help")) {
                        Help::topic(cli.value(topicOpt));
                        w = Help::window();
                        // --item N follows the topic's Nth jump.
                        if (w && cli.isSet(itemOpt) && !Help::window()->followJump(cli.value(itemOpt).toInt())) {
                            std::fputs("pitagoras: the topic has no such jump\n", stderr);
                            return 1;
                        }
                    } else {
                        Help::contents();
                        w = Help::contentsDialog();
                    }
                    if (!w) {
                        std::fputs("pitagoras: no such help topic\n", stderr);
                        return 1;
                    }
                } else if (name == QStringLiteral("pomocnik")) {
                    // The Pomocnik's window as it starts (z-s, first frame).
                    main.startPomocnik();
                    w = main.pomocnik();
                } else if (name == QStringLiteral("student")) w = &dlg;
                else if (name == QStringLiteral("zakres")) w = &zakres;
                else if (name == QStringLiteral("summary")) w = (results = std::make_unique<SummaryDialog>(session, main.store(), &main)).get();
                else if (name == QStringLiteral("overall")) w = (results = std::make_unique<OverallDialog>(session, main.store(), &main)).get();
                else if (name == QStringLiteral("session")) w = (results = std::make_unique<SessionDialog>(session, main.store(), &main)).get();
                else if (name == QStringLiteral("progress")) w = (results = std::make_unique<ProgressDialog>(main.store(), res, &main)).get();
                else if (name == QStringLiteral("tests")) w = (results = std::make_unique<TestsDialog>(main.testRows(), &main)).get();
                else if (name == QStringLiteral("testresult")) {
                    const QString who = cli.isSet(studentOpt) ? cli.value(studentOpt) : QString::fromUtf8("Uczeń");
                    const std::string time = pit::duration_text(pit::clock_text(cli.value(secondsOpt).toInt()));
                    w = (results = std::make_unique<TestResultDialog>(who, cli.value(percentOpt).toInt(),
                                                                       QString::fromStdString(time), &main)).get();
                } else if (name == QStringLiteral("testy") || name == QStringLiteral("test")) {
                    // The Testy tab, its row --item (1-based) selected; "test" opens that row's test.
                    main.topics()->showTab(2);
                    const auto& rows = main.topics()->tests();
                    const int row = cli.isSet(itemOpt) ? cli.value(itemOpt).toInt() - 1 : 0;
                    if (row >= 0 && row < static_cast<int>(rows.size())) main.topics()->list(2)->setCurrent(row);
                    if (name == QStringLiteral("test")) {
                        if (row < 0 || row >= static_cast<int>(rows.size()) || rows[static_cast<std::size_t>(row)].number == 0) {
                            std::fputs("pitagoras: --screen test needs --item with a test row\n", stderr);
                            return 2;
                        }
                        const pit::TestRow t = rows[static_cast<std::size_t>(row)];
                        QString section;
                        for (const auto& r : rows)
                            if (r.number == 0 && r.group == t.group)
                                section = text(pit::parse_tree({r.line}).front().label);
                        exercise = main.openTest(t, section);
                        if (exercise)
                            QObject::connect(exercise, &QObject::destroyed, [&exerciseAlive] { exerciseAlive = false; });
                        if (!exercise) {
                            std::fputs("pitagoras: no test to show\n", stderr);
                            return 1;
                        }
                        typeSteps(exercise);
                        w = exercise;
                    }
                }
                else if (name == QStringLiteral("textbook")) {
                    // --topic: a topic of the Podręcznik tree.
                    const auto& nodes = main.topics()->list(1)->nodes();
                    const auto it = std::find_if(nodes.begin(), nodes.end(), [&](const pit::TreeNode& n) {
                        return text(n.label) == cli.value(topicOpt);
                    });
                    TextbookWindow* tb = it == nodes.end() ? nullptr : main.openTextbook(text(it->label), it->ids);
                    if (!tb) {
                        std::fputs("pitagoras: --screen textbook needs --topic with a Podręcznik topic\n", stderr);
                        return 2;
                    }
                    for (int k = 0; k < cli.value(linesOpt).toInt(); ++k) tb->lineDown();
                    for (int k = 0; k < cli.value(pagesOpt).toInt(); ++k) tb->pageDown();
                    w = tb;
                } else if (name == QStringLiteral("example")) {
                    // --topic: a Zadania topic; its examples' file --item (1-based) in example mode.
                    const auto& nodes = main.topics()->list()->nodes();
                    const auto it = std::find_if(nodes.begin(), nodes.end(), [&](const pit::TreeNode& n) {
                        return text(n.label) == cli.value(topicOpt);
                    });
                    if (it == nodes.end()) {
                        std::fputs("pitagoras: --screen example needs --topic with a topic name\n", stderr);
                        return 2;
                    }
                    chooser = std::make_unique<ChooserDialog>(session, text(it->label), it->ids, true, &main);
                    if (cli.isSet(itemOpt)) chooser->selectRow(cli.value(itemOpt).toInt() - 1);
                    exercise = chooser->chosen() ? main.openExercise(text(it->label), *chooser->chosen(), -1, true) : nullptr;
                    if (!exercise) {
                        std::fputs("pitagoras: the topic has no examples\n", stderr);
                        return 1;
                    }
                    for (int k = 0; k < cli.value(revealsOpt).toInt(); ++k) exercise->revealHint();
                    w = exercise;
                } else if (name == QStringLiteral("chooser") || name == QStringLiteral("exercise")) {
                    // --topic: a topic name of the Zadania tree; --question picks the preview exercise.
                    const auto& nodes = main.topics()->list()->nodes();
                    const auto it = std::find_if(nodes.begin(), nodes.end(), [&](const pit::TreeNode& n) {
                        return text(n.label) == cli.value(topicOpt);
                    });
                    if (it == nodes.end()) {
                        std::fputs("pitagoras: --screen chooser needs --topic with a topic name\n", stderr);
                        return 2;
                    }
                    chooser = std::make_unique<ChooserDialog>(session, text(it->label), it->ids, false, &main);
                    chooser->previous = [&main](const pit::ChooserEntry& e) { return main.store().previous(e); };
                    const int index = cli.isSet(questionOpt) ? cli.value(questionOpt).toInt() - 1 : -1;
                    if (cli.isSet(questionOpt)) chooser->setPreviewIndex(index);
                    if (cli.isSet(itemOpt)) chooser->selectRow(cli.value(itemOpt).toInt() - 1);
                    w = chooser.get();
                    if (name == QStringLiteral("chooser") && !keysPressed) {
                        keysPressed = true;
                        chooser->show();
                        chooser->activateWindow();
                        press(chooser.get());
                        std::fprintf(stderr, "keys: %s: %s\n", qPrintable(chooser->windowTitle()),
                                     chooser->isVisible() ? "still open"
                                     : chooser->result() == QDialog::Accepted ? "accepted" : "rejected");
                    }
                    if (name == QStringLiteral("exercise")) {
                        // The chooser's first file, its exercise --question (1-based) or a random one.
                        if (!chooser->chosen()) {
                            std::fputs("pitagoras: the topic has no exercise files\n", stderr);
                            return 1;
                        }
                        exercise = main.openExercise(text(it->label), *chooser->chosen(), index);
                        if (exercise)
                            QObject::connect(exercise, &QObject::destroyed, [&exerciseAlive] { exerciseAlive = false; });
                        if (!exercise) {
                            std::fputs("pitagoras: no exercise to show\n", stderr);
                            return 1;
                        }
                        if (cli.isSet(hintOpt) || cli.isSet(revealsOpt)) {
                            // The hints window after one click on Wskazówka, or --reveals clicks.
                            exercise->openHints();
                            const int n = cli.isSet(revealsOpt) ? cli.value(revealsOpt).toInt() : 1;
                            for (int k = 0; k < n; ++k) exercise->revealHint();
                        }
                        if (cli.isSet(paneOpt)) exercise->openPictures();
                        typeSteps(exercise);
                        for (const QString& position : cli.values(toolOpt))
                            if (exerciseAlive) exercise->clickTool(position.toInt());
                        w = exercise;
                    }
                } else if (name != QStringLiteral("main")) {
                    std::fputs("pitagoras: --screen expects main, about, printout, help, helpcontents, pomocnik, student, zakres, chooser, exercise, summary, overall, session, progress, testy, test, testresult, tests, textbook or example\n", stderr);
                    return 2;
                }
                // Typed to the end, the exercise closed: the main window instead.
                if (exercise && (!exerciseAlive || exercise->isHidden())) w = &main;
                w->show();
                QApplication::processEvents();
                if (cli.isSet(sizeOpt)) {
                    const QStringList wh = cli.value(sizeOpt).split(u'x');
                    if (wh.size() != 2 || wh[0].toInt() <= 0 || wh[1].toInt() <= 0) {
                        std::fputs("pitagoras: --size expects WIDTHxHEIGHT\n", stderr);
                        return 2;
                    }
                    w->resize(wh[0].toInt(), wh[1].toInt());
                    QApplication::processEvents();
                }
                if (cli.isSet(wheelOpt)) {
                    const QStringList v = cli.value(wheelOpt).split(u',');
                    const QPoint at(v.value(1).toInt(), v.value(2).toInt());
                    QWidget* to = w->childAt(at) ? w->childAt(at) : w;
                    const int step = v.value(0).toInt() < 0 ? 120 : -120;
                    for (int k = 0; k < std::abs(v.value(0).toInt()); ++k) {
                        // Up to the first widget that takes it, as Qt does itself only for the platform's events.
                        for (QWidget* t = to; t; t = t->isWindow() ? nullptr : t->parentWidget()) {
                            QWheelEvent ev(t->mapFrom(w, QPointF(at)), w->mapToGlobal(QPointF(at)), {}, QPoint(0, step),
                                           Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
                            ev.ignore();
                            QApplication::sendEvent(t, &ev);
                            if (ev.isAccepted()) break;
                        }
                    }
                }
                if (cli.isSet(closeHelperOpt)) {
                    if (!main.pomocnik()) main.startPomocnik();
                    if (main.pomocnik()) main.pomocnik()->close();
                }
                const bool saved = w->grab().save(cli.value(pngOpt));
                if (cli.isSet(keepOpt)) {
                    std::fprintf(stderr, "main: %d,%d %dx%d, sound %s, Pomocnik %s\n", main.x(), main.y(), main.width(), main.height(),
                                 main.soundOn() ? "on" : "off", main.pomocnikTicked() ? "on" : "off");
                    // As the user closes it; with a student the summary comes first.
                    main.close();
                    QElapsedTimer t;
                    t.start();
                    while (main.isVisible() && t.elapsed() < 5000) QApplication::processEvents(QEventLoop::AllEvents, 20);
                }
                return saved ? 0 : 1;
            }
            main.keepSettings();
            main.show();
            main.startPomocnik();
            QTimer::singleShot(0, &main, [&main] {
                main.chooseStudentAtStart();
                if (main.student().isEmpty()) main.close();
            });
            return QApplication::exec();
        } catch (const std::exception& e) {
            std::fprintf(stderr, "pitagoras: %s\n", e.what());
            return 1;
        }
    }

    QMainWindow window;
    window.setWindowTitle(QStringLiteral("Pitagoras 2000"));
    window.resize(kPageWidth + 20, 480);

    if (cli.isSet(showOpt)) {
        const QString spec = cli.value(showOpt);
        const qsizetype slash = spec.indexOf(u'/'), hash = spec.indexOf(u'#');
        if (slash < 0) {
            std::fputs("pitagoras: --show expects <archive>/<member>[#number]\n", stderr);
            return 2;
        }
        const QString archive = spec.left(slash);
        const QString member = spec.mid(slash + 1, hash < 0 ? -1 : hash - slash - 1);
        const QString which = hash < 0 ? QStringLiteral("1") : spec.mid(hash + 1);
        QImage page;
        try {
            if (endsWithDat(member.toStdString()))
                page = renderTopic(cli.value(dataOpt), archive.toStdString(), member.toStdString(), which);
            else if (cli.isSet(hintOpt))
                page = renderHint(cli.value(dataOpt), archive.toStdString(), member.toStdString(), which.toInt(),
                                  cli.value(questionOpt).toInt());
            else if (cli.isSet(paneOpt))
                page = renderPane(cli.value(dataOpt), archive.toStdString(), member.toStdString(), which.toInt());
            else
                page = renderExercise(cli.value(dataOpt), archive.toStdString(), member.toStdString(), which.toInt());
        } catch (const std::exception& e) {
            std::fprintf(stderr, "pitagoras: %s\n", e.what());
            return 1;
        }
        if (cli.isSet(pngOpt)) return page.save(cli.value(pngOpt)) ? 0 : 1;
        auto* label = new QLabel;
        label->setPixmap(QPixmap::fromImage(page));
        auto* scroll = new QScrollArea;
        scroll->setWidget(label);
        window.setCentralWidget(scroll);
    }
    window.show();
    return QApplication::exec();
}
