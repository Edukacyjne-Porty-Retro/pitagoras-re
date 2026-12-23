#pragma once

// "Wybór ucznia" (docs/ui.md#the-first-screen): choose a student from the list or type a new name.
// The list is the port's userlist.pit (StudentStore, in the user's application data, never the data
// folder); the edit field starts with the last student chosen, or else the name in PIT.NAM.

#include <QDialog>

class QLineEdit;
class QListWidget;
class StudentStore;

class StudentDialog : public QDialog {
    Q_OBJECT
public:
    // last: the student chosen last, used while the list still has that name.
    StudentDialog(const QString& folder, StudentStore& store, QWidget* parent, const QString& last = {});
    QString student() const { return student_; }

private:
    void accept() override;
    void removeSelected();

    StudentStore& store_;
    QLineEdit* edit_ = nullptr;
    QListWidget* list_ = nullptr;
    QString student_;
};
