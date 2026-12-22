#pragma once

// The student and their results (docs/results.md): the student list and each student's results file
// in the original's formats (docs/formats.md#student-files), kept in the port's application data
// folder, never in the data folder. Also the session's own records (Wyniki → Bieżąca sesja) and the
// values at the choice of the student ("Przed" in the exit summary).

#include "pit/catalog.hpp"
#include "pit/results.hpp"
#include "pit/tests.hpp"

#include <QString>

#include <functional>
#include <optional>
#include <vector>

class Session;

class StudentStore {
public:
    explicit StudentStore(Session& session);

    // The folder of userlist.pit and the usrNNNN.DTn files.
    QString folder() const { return folder_; }

    std::vector<pit::StudentEntry> students() const;
    QStringList names() const;
    void removeStudent(const QString& name);

    // Saves the current student and loads this one (added to the list when new), as OK in "Wybór
    // ucznia" does (1018:0002).
    void choose(const QString& name);
    bool active() const { return !stem_.isEmpty(); }
    QString name() const { return name_; }
    // The student's file stem ("usr0001"); empty without a student.
    QString stem() const { return stem_; }

    // Writes the results file; nothing without a student.
    void save();
    // The bank changed (Zakres): the results file has the new bank's extension (EXT.DAT).
    void scopeChanged();

    const std::vector<pit::ResultRecord>& records() const { return results_.records; }
    const std::vector<pit::ResultRecord>& sessionRecords() const { return session_records_; }
    const std::vector<pit::ProgressPoint>& progress() const { return results_.progress; }

    const pit::LevelInfo& levels();
    // A group of topics: a SESSION.DAT or BARS.DAT record, or "[ids]".
    pit::Totals totals(const pit::Line& group);
    // The whole material: the first record of SESSION.DAT.
    pit::Line wholeGroup();
    pit::Totals before() const { return before_; }

    // Groups of a bank member (SESSION.DAT, BARS.DAT): the records up to "/E/" that are not empty.
    pit::Lines groups(const char* member);

    // A finished exercise: the file, its 1-based exercise number, the percentage and the file's tree
    // codes.
    void record(const pit::ChooserEntry& entry, int exercise, int percent, const pit::Line& codes);
    // The exercise to show when the file is opened, 1-based, of `count`.
    int chooseExercise(const pit::ChooserEntry& entry, int count);
    // The chooser's "Poprzedni wynik" for a file.
    const pit::ResultRecord* previous(const pit::ChooserEntry& entry);

    // Today's point of "Postępy w nauce" (1000:21e7, 1090:06e0): the whole material's progress.
    void addProgressToday();

    // Test results (docs/tests.md), in usrNNNN.tst whatever the bank.
    const std::vector<pit::TestItem>& tests() const { return tests_; }
    // The rows of the Testy tab; `exercises` counts a test file's exercises.
    std::vector<pit::TestRow> testRows(const std::function<int(const pit::Line&, const pit::Line&)>& exercises);
    void testStarted(const pit::Line& code, int number);
    void testEnded(const pit::Line& code, int number, int percent, int seconds);

    // Called after records change (the Tematy bars follow).
    std::function<void()> changed;

private:
    QString resultsPath() const;
    QString testsPath() const;
    void load();
    pit::Line levelCode(const pit::Line& archive);

    Session& session_;
    QString folder_;
    QString name_, stem_;
    pit::StudentResults results_;
    std::vector<pit::TestItem> tests_;
    std::vector<pit::ResultRecord> session_records_;
    std::optional<pit::LevelInfo> levels_;
    pit::Totals before_;
};
