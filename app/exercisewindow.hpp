#pragma once

// The exercise window "Zadanie - <topic>" (docs/ui.md#the-exercise-window): a toolbar of eleven bitmap
// buttons, the points box, and a work area with the inner windows Pytanie (the question), Odpowiedź
// (the formula editor, docs/answers.md#the-answer-field), Wskazówki (the hints, paid page by page)
// and Obrazki (the question's pictures). Answers are checked and scored as in docs/answers.md.

#include "pit/answerfield.hpp"
#include "pit/markup.hpp"
#include "pit/scoring.hpp"

#include <QAbstractButton>
#include <QImage>
#include <QTimer>
#include <QElapsedTimer>
#include <QWidget>

#include <functional>
#include <memory>
#include <optional>
#include <vector>

class ExeResources;
class PageFonts;
class QScrollBar;
namespace ui {
class BitmapButton;
class PushButton;
}

// An inner window of the work area: the thick frame (4 pixels, or 3 for Odpowiedź), a client area
// and over the client's top 19 pixels the blue caption with its close button (ui.md#window-anatomy).
class InnerWindow : public QWidget {
    Q_OBJECT
public:
    InnerWindow(const QString& title, int frame, QWidget* parent);
    QRect clientRect() const;
    void setTitle(const QString& title);

    // How far the user can move the window in the work area (ui.md#resizing-the-exercise-window):
    // wholly inside it, or until 60 pixels of it are left at the right and bottom.
    enum class Reach { Inside, Overhang };
    void setReach(Reach r) { reach_ = r; }
    // Lets the user drag its frame's edges, down to this size.
    void setResizable(QSize smallest);

signals:
    void closed();

protected:
    void paintEvent(QPaintEvent*) override;
    void resizeEvent(QResizeEvent*) override;
    void showEvent(QShowEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mouseReleaseEvent(QMouseEvent*) override;
    bool eventFilter(QObject* o, QEvent* e) override;
    // Paints the client area, translated so that 0,0 is its top-left corner.
    virtual void paintClient(QPainter& p);

private:
    class Caption;
    void startDrag(QPoint global, Qt::Edges edges);  // no edges: moves the window
    void dragTo(QPoint global);
    QPoint within(QPoint at, QSize size) const;
    Qt::Edges edgesAt(QPoint at) const;

    Caption* caption_;
    int frame_;
    Reach reach_ = Reach::Overhang;
    QSize smallest_;  // empty: not resizable
    bool dragging_ = false;
    Qt::Edges dragEdges_;
    QPoint dragFrom_;
    QRect dragStart_;
};

// A text page drawn from layout operations, white, at the client's origin.
class PageWindow : public InnerWindow {
    Q_OBJECT
public:
    PageWindow(const QString& title, const PageFonts& fonts, QWidget* parent);
    void setOps(std::vector<pit::DrawOp> ops);
    // Pytanie shows a grey line down its client's left edge, from below the caption to 4 pixels
    // above the bottom; what draws it is not known [obs].
    void setLeftRule(bool on) { leftRule_ = on; }

protected:
    void paintClient(QPainter& p) override;

private:
    const PageFonts& fonts_;
    std::vector<pit::DrawOp> ops_;
    bool leftRule_ = false;
};

// The client area of Odpowiedź: the field of docs/answers.md#the-answer-field with its keys.
class AnswerEditor : public QWidget {
    Q_OBJECT
public:
    AnswerEditor(const PageFonts& fonts, const ExeResources& res, QWidget* parent);
    pit::AnswerField& field() { return field_; }
    void reset();  // the next question: "||"
    // The twelve keys left to right: fraction, root, power, π, ∞, ∪, ∅, ≤, ≥, T, N, C.
    QAbstractButton* keyButton(int i) const { return keys_.at(static_cast<std::size_t>(i)); }

signals:
    void submitted();  // OK or Return
    void helpRequested();

protected:
    void paintEvent(QPaintEvent*) override;
    void keyPressEvent(QKeyEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void focusInEvent(QFocusEvent*) override;
    void focusOutEvent(QFocusEvent*) override;

private:
    void changed();
    const PageFonts& fonts_;
    const ExeResources& res_;
    pit::AnswerField field_;
    std::vector<QAbstractButton*> keys_;
    QTimer blink_;
    bool cursorOn_ = true;
};

class AnswerWindow : public InnerWindow {
    Q_OBJECT
public:
    AnswerWindow(const PageFonts& fonts, const ExeResources& res, QWidget* parent);
    AnswerEditor* editor() const { return editor_; }

private:
    AnswerEditor* editor_;
};

// Wskazówki: the Wskazówka button reveals the next page of the question's help.
class HintsWindow : public InnerWindow {
    Q_OBJECT
public:
    HintsWindow(const PageFonts& fonts, const ExeResources& res, QWidget* parent);
    // paging: the question's pages; revealed: paid pages shown so far.
    void show(const pit::HintPaging* paging, std::size_t revealed);
    // Examples: "Rozwiązanie zadania" with the button "Dalej >>" (docs/textbook.md#examples).
    void setSolution();
    // The picture lines the shown pages handed over (help without `\inside`).
    const std::vector<std::string>& pictures() const { return pictures_; }

signals:
    void hintRequested();

protected:
    void paintClient(QPainter& p) override;
    void resizeEvent(QResizeEvent*) override;
    void keyPressEvent(QKeyEvent*) override;
    void wheelEvent(QWheelEvent*) override;

private:
    class Page;
    void layoutText();  // the shown pages, at the page's width
    ui::PushButton* button_;
    ui::BitmapButton* up_;
    ui::BitmapButton* down_;
    std::vector<std::string> pictures_;
    Page* page_;
    pit::Lines shown_;  // the lines of the pages shown
    bool inside_ = false;  // `\inside`: the pictures stay on the page
    int bottom_ = 0;  // where the shown text ends
    int wheelRest_ = 0;
    QScrollBar* hbar_;
    const PageFonts& fonts_;
};

// One of the file's exercises that has a text, at random, or the one with this 0-based index among
// them; none when the file has no such exercise or cannot be read.
std::optional<pit::Exercise> pickExercise(const pit::ExerciseFile& file, int index = -1);
// The exercises pickExercise chooses from.
int countExercises(const pit::ExerciseFile& file);

class ExerciseWindow : public QWidget {
    Q_OBJECT
public:
    // dataFolder: the original's folder, for the page fonts.
    ExerciseWindow(const QString& dataFolder, const ExeResources& res, const QString& topic, pit::Exercise exercise,
                   QWidget* parent);
    ~ExerciseWindow() override;

    // The client size a window opens with on this screen: 631 wide, the frame ending 50 pixels above
    // the screen's bottom.
    static QSize openingSize(const QRect& screen, const QRect& available);
    // Gives the window its size before it is shown, and places the inner windows for it.
    void openAt(QSize client);

    // Opens the hints window, as the fourth toolbar button does (screen tests).
    void openHints();
    void openPictures();
    void revealHint();  // a click on Wskazówka
    // A click on the toolbar's button at this position, 1-based from the left (screen tests).
    void clickTool(int position);
    AnswerEditor* answerEditor() const;

    // Test mode (docs/tests.md#the-test-window): "Test - " and the section in the title, the clock
    // and "Zadanie k/n" above the work area, no "niedostateczny" box, and the end shows "Wyniki
    // testu" for the student. Call before showing the window.
    void setTest(const QString& section, const QString& student);
    bool isTest() const { return test_; }
    // Example mode (docs/textbook.md#examples): "Przykład - " and the topic in the title, no answer
    // window and no points, the solution open on its first page, nothing scored or recorded. Call
    // before showing the window.
    void setExample(const QString& topic);
    bool isExample() const { return example_; }
    int seconds() const;  // the test's clock

signals:
    // The exercise ended (every question done, or left after touching it): how, and the percentage.
    void finished(pit::ExerciseEnd end, int percent);
    // Notes (MBT7) and the picture editor (MBT8), handled by the main window (docs/tools.md).
    void notesRequested();
    void paintRequested();
    // A correct (true) or wrong answer's sound, before its message box (docs/media.md#dźwięk).
    void answerSound(bool correct);
    // A remark for the Pomocnik (docs/media.md#remarks).
    void remark(int number);
    // The window is closing; its place is still valid (Standardowe ustawienia okien).
    void closing();

protected:
    void paintEvent(QPaintEvent*) override;
    void closeEvent(QCloseEvent*) override;
    void keyPressEvent(QKeyEvent*) override;
    void resizeEvent(QResizeEvent*) override;

private:
    void placeWork();
    void placeInner();
    void showQuestion(int q);
    void syncHintPictures(bool reveal);
    void open(InnerWindow* w, int tool);
    void setActive(int tool);  // the red frame; -1 for none
    void submit();
    void settle();  // closing before the end (docs/answers.md#points-and-score, leaving early)
    void end(pit::ExerciseEnd e);
    void report(pit::ExerciseEnd e);  // the result: "Wyniki testu" in a test, then finished()
    void info(const QString& text, bool warning);

    std::unique_ptr<PageFonts> fonts_;
    const ExeResources& res_;
    pit::Exercise exercise_;
    pit::ExerciseScore score_;
    std::vector<pit::HintPaging> paging_;
    std::vector<std::size_t> revealed_;
    int current_ = 0;
    int active_ = -1;
    bool ended_ = false;

    QWidget* work_ = nullptr;
    PageWindow* question_ = nullptr;
    AnswerWindow* answer_ = nullptr;
    HintsWindow* hints_ = nullptr;
    PageWindow* pictures_ = nullptr;
    PageWindow* hintPictures_ = nullptr;  // "Wskazówki - rysunki"
    std::vector<ui::BitmapButton*> tools_;

    bool test_ = false;
    bool example_ = false;
    QString student_;
    QElapsedTimer clock_;
    int endSeconds_ = -1;
};
