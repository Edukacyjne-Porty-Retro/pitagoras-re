#pragma once

// The program's state for one run: the data folder, the scope chosen in "Zakres" and what it switches
// on (docs/catalog.md). The original keeps the scope in ZK.DAT, BANK.CFG and PIT.LST in its own
// folder; the port reads them as the starting state and keeps later choices in its settings
// (docs/PLAN.md: user data goes to the application data folder).

#include "pit/catalog.hpp"

#include <QString>

#include <array>

class Session {
public:
    explicit Session(const QString& folder);

    const QString& folder() const { return folder_; }
    pit::DataFolder& data() { return data_; }

    const pit::Scope& scope() const { return scope_; }
    const pit::Line& bank() const { return bank_; }
    const pit::Lines& levels() const { return levels_; }

    // Applies a scope as OK in "Zakres" does: the bank and the levels follow from it. Saved.
    void setScope(const pit::Scope& s);

    // Whether the archive of Zakres's box k is in the data folder; ten boxes, five per scope.
    std::array<bool, 10> installedLevels();

    // A value of PIT.WRD (CONTROL.DAT), as a QString.
    QString word(const char* key);

    // Records of a member of the current bank.
    pit::Lines bankRecords(const char* member);
    // The Zadania tree as Tematy shows it for the scope (pit::shown_tree): topics without exercise
    // files in the switched-on levels left out.
    std::vector<pit::TreeNode> zadaniaTree();

private:
    QString folder_;
    pit::DataFolder data_;
    pit::Scope scope_;
    pit::Line bank_;
    pit::Lines levels_;
    pit::Lines wrd_;
};

// CP1250 text as a QString.
QString text(const pit::Line& line);
