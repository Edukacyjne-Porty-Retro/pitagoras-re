#pragma once

// The main window "Pitagoras" (docs/ui.md#the-first-screen): the PITMENU menu, the toolbar of
// bitmap buttons, the sound toggle, the clock, the background picture and the Tematy window in it.

#include "exeresources.hpp"
#include "printresults.hpp"
#include "pit/catalog.hpp"
#include "pit/tests.hpp"

#include <QAbstractButton>
#include <QImage>
#include <QMainWindow>
#include <QPointer>

#include <QWidget>

#include <map>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

// The work area below the toolbar: a *.btm picture from the data folder, stretched to the window's
// width and its height less 49 (StretchBlt, 1050:0385), or a plain colour without one.
class Background : public QWidget {
    Q_OBJECT
public:
    // pick: a file name to use instead of a random one (screen tests).
    Background(const QString& folder, const QString& pick, QWidget* parent);
    bool hasPicture() const { return !picture_.isNull(); }
    void setShowPicture(bool on);

protected:
    void paintEvent(QPaintEvent*) override;

private:
    QImage picture_;
    bool show_ = true;
};

class ChooserDialog;
class ExerciseWindow;
class Pomocnik;
class SoundChannel;
namespace ui {
class BitmapButton;
}
class TextbookWindow;
class Session;
class StudentStore;
class TopicsWindow;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    MainWindow(Session& session, const ExeResources& res, const QString& background = {});
    ~MainWindow() override;

    TopicsWindow* topics() const { return topics_; }

    // The student chosen in "Wybór ucznia"; empty before.
    QString student() const { return student_; }
    StudentStore& store() { return *store_; }
    // Chooses a student as OK in "Wybór ucznia" does.
    void setStudent(const QString& name);

    // Restores what the last run left (the window's place and size, the sound, the Pomocnik, the last
    // student) and keeps it from now on (docs/ui.md#kept-between-runs). Without it, as in screen
    // tests, every run starts as the original does.
    void keepSettings();

    // Starts the Pomocnik as the original does once its main window is up (message 0x5a9), unless
    // the last run ended without it.
    void startPomocnik();
    Pomocnik* pomocnik() const;
    bool pomocnikTicked() const;  // Opcje → Pomocnik's check mark
    // The student dialog at start: as chooseStudent, with the Pomocnik's greeting remark 27.
    void chooseStudentAtStart();
    // Sends a remark to the Pomocnik, stopping this window's sound first (docs/media.md#remarks).
    void remark(int number);
    bool soundOn() const { return soundOn_; }

public slots:
    void chooseStudent();
    void openNotes();
    void connectTools(ExerciseWindow* w);  // MBT7 and MBT8
    void openZakres();
    void openTopic(const QString& name, const pit::Line& ids, bool examples);
    // Plik → Wyjście: the summary with a student, then quit on OK.
    void exitProgram();

public:
    // Opens an exercise of the chosen file: at random, or the one with this 0-based index among those
    // with a text. Null when the file has none.
    // With `example`, the window is in example mode (docs/textbook.md#examples) and records nothing.
    ExerciseWindow* openExercise(const QString& topic, const pit::ChooserEntry& entry, int index = -1,
                                 bool example = false);
    // Whether an exercise of this file is open.
    bool isOpen(const pit::ChooserEntry& entry) const;
    // A topic of the Podręcznik tab: its name and ids (docs/textbook.md). Null when nothing opens.
    TextbookWindow* openTextbook(const QString& name, const pit::Line& ids);
    // Opens a test of the Testy tab (docs/tests.md): exercise `row.number` of its file in test mode.
    ExerciseWindow* openTest(const pit::TestRow& row, const QString& section);
    // The Testy tab's rows for the current student and scope.
    std::vector<pit::TestRow> testRows();
    // A menu command by its id (PITMENU), or a toolbar button's own handler (negative ids).
    void command(int id);

protected:
    void closeEvent(QCloseEvent* e) override;
    void keyPressEvent(QKeyEvent* e) override;
    bool eventFilter(QObject* o, QEvent* e) override;

private:
    void keep(const QString& key, const QVariant& value);
    void buildMenu(const ExeResources& res);
    void buildToolbar(const ExeResources& res);
    void refreshTests(bool selectLast = false);
    void chooseStudent(bool atStart);
    QAction* menuAction(int id) const;
    void setSoundOn(bool on);
    void togglePomocnik(bool on);
    void restoreWindows();
public:
    void openAbout();
    QDialog* about() const { return about_; }
    // The page Drukuj wyniki prints.
    ResultsPage resultsPage();
private:
    void tematyRemark(const pit::Line& ids);
    // Places a new exercise window: where the last one closed, or the original's default.
    void placeExercise(ExerciseWindow* w);
    void connectExercise(ExerciseWindow* w, bool example);
    int exerciseCount(const pit::Line& archive, const pit::Line& member);

    Session& session_;
    const ExeResources& res_;
    std::map<std::pair<pit::Line, pit::Line>, int> exerciseCounts_;
    QPointer<TextbookWindow> textbook_;
    QString student_;
    std::unique_ptr<StudentStore> store_;
    bool leaving_ = false;
    Background* background_ = nullptr;
    TopicsWindow* topics_ = nullptr;
    ui::BitmapButton* soundButton_ = nullptr;
    // Dźwięk: on at the first start; the original's never saves it (DS:3cdc).
    bool soundOn_ = true;
    SoundChannel* effects_ = nullptr;
    QStringList correctSounds_, wrongSounds_;  // *.snc and *.snw of the data folder
    QPointer<Pomocnik> pomocnik_;
    bool keepsSettings_ = false;
    bool pomocnikAtStart_ = true;
    bool quitting_ = false;  // the whole program is closing: windows closed now were not closed by the user
    QPointer<QDialog> about_;
    // DS:2dac: set by the student dialog and Zakres; the next Zadania selection sends no remark 14.
    bool tematyQuiet_ = false;
    // The last closed exercise window's place and client size, for this run (wpos.dat in the original).
    QPointer<ChooserDialog> chooser_;  // the only chooser, hidden while its exercise is open
    std::optional<QRect> exercisePlace_;
};
