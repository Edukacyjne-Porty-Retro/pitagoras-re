#pragma once

// The results windows (docs/results.md#windows): the exit summary "Rezultaty sesji dla:", "Wyniki
// ogólne", the session chart "Sesja" and "Postępy w nauce". Geometry as recorded in the original
// (work/m6w trees); drawing rules from 1090:06e0, 1090:1bbc, 1090:43db, 1090:3806 and 1090:4a78.

#include "pit/results.hpp"
#include "pit/tests.hpp"

#include <QDialog>

#include <functional>

class ExeResources;
class QComboBox;
class Session;
class StudentStore;

// Plik → Wyjście with a student: before and after, for the whole material. OK saves and quits.
class SummaryDialog : public QDialog {
    Q_OBJECT
public:
    SummaryDialog(Session& session, StudentStore& store, QWidget* parent);

protected:
    void paintEvent(QPaintEvent*) override;

private:
    Session& session_;
    pit::Totals before_, after_;
};

// Wyniki → Wyniki ogólne: each group of BARS.DAT, files solved and score.
class OverallDialog : public QDialog {
    Q_OBJECT
public:
    OverallDialog(Session& session, StudentStore& store, QWidget* parent);

protected:
    void paintEvent(QPaintEvent*) override;

private:
    Session& session_;
    pit::Lines groups_;
    std::vector<pit::Totals> totals_;
};

// The chart frame and axes shared by Sesja and Postępy w nauce.
class ChartDialog : public QDialog {
    Q_OBJECT
public:
    ChartDialog(int width, int height, QWidget* parent);

protected:
    void paintFrame(QPainter& p);
    int width_, height_;  // the window's size, which the original's frames use
};

// Wyniki → Bieżąca sesja: the session's scores in a group of SESSION.DAT.
class SessionDialog : public ChartDialog {
    Q_OBJECT
public:
    SessionDialog(Session& session, StudentStore& store, QWidget* parent);
    // The Pomocnik's remark for the group shown (14, 25 or 26; 0 for none), sent when the window
    // opens and when the group changes (docs/media.md).
    std::function<void(int)> remark;

protected:
    void paintEvent(QPaintEvent*) override;
    void showEvent(QShowEvent*) override;

private:
    int remarkNumber();

    StudentStore& store_;
    pit::Lines groups_;
    QComboBox* combo_ = nullptr;
};

// Wyniki → Postępy w nauce: one point per day, 18 at a time, with six buttons to page.
class ProgressDialog : public ChartDialog {
    Q_OBJECT
public:
    ProgressDialog(StudentStore& store, const ExeResources& res, QWidget* parent);

protected:
    void paintEvent(QPaintEvent*) override;

private:
    void page(int to);

    StudentStore& store_;
    int start_ = 1;  // 1-based first point shown
};

// The end of a test (1030:b72a): the student, the score and the time it took.
class TestResultDialog : public QDialog {
    Q_OBJECT
public:
    TestResultDialog(const QString& student, int percent, const QString& duration, QWidget* parent);

protected:
    void paintEvent(QPaintEvent*) override;

private:
    QString student_, duration_;
    int percent_;
};

// Wyniki → Wyniki testów (1090:229b, 1090:2937): per section of the Testy tab, the share of its tests
// done, the mean and the best score.
class TestsDialog : public QDialog {
    Q_OBJECT
public:
    TestsDialog(const std::vector<pit::TestRow>& rows, QWidget* parent);

protected:
    void paintEvent(QPaintEvent*) override;

private:
    std::vector<QString> names_;
    std::vector<pit::TestFigures> figures_;
    int height_ = 0;  // the window's height
};
