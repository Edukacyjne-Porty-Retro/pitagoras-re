#pragma once

// "Tematy" (docs/ui.md#after-choosing-a-student): an inner window of the background with the tabs
// Zadania, Podręcznik and Testy, the topic tree of the current bank, the progress panel, Przykłady
// and Pomoc.

#include "pit/catalog.hpp"
#include "pit/results.hpp"
#include "pit/tests.hpp"

#include <QAbstractScrollArea>
#include <QImage>
#include <QWidget>

#include <functional>
#include <vector>

class ExeResources;
class Session;
namespace ui {
class BitmapButton;
}

// The owner-drawn tree of MTREE.DAT or MPODR.DAT (docs/catalog.md#the-topic-tree): one 22-pixel row
// per line, the box characters drawn as lines, a section or topic icon and the name.
class TopicList : public QAbstractScrollArea {
    Q_OBJECT
public:
    TopicList(const ExeResources& res, QWidget* parent);
    void setNodes(std::vector<pit::TreeNode> nodes);
    const std::vector<pit::TreeNode>& nodes() const { return nodes_; }
    int current() const { return current_; }
    void setCurrent(int row);

signals:
    void activated(int row);  // Return or a double click
    void currentChanged(int row);

protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseDoubleClickEvent(QMouseEvent*) override;
    void keyPressEvent(QKeyEvent*) override;
    void resizeEvent(QResizeEvent*) override;

private:
    int rowAt(int y) const;
    void updateScroll();

    std::vector<pit::TreeNode> nodes_;
    int current_ = 0;
    QImage section_, topic_;
};

class TopicsWindow : public QWidget {
    Q_OBJECT
public:
    // Its height in a main window with this client height below the menu (ui.md, Tematy).
    static int heightFor(int mainClientHeight);
    TopicsWindow(Session& session, const ExeResources& res, QWidget* parent);
    void reload();  // after the scope changed
    // The Testy tab's rows (docs/tests.md#the-testy-tab); the selection is kept by row, or moved to
    // the last row, as after choosing a student or a scope.
    void setTests(std::vector<pit::TestRow> rows, bool selectLast = false);
    TopicList* list(int tab = 0) const { return lists_[tab]; }
    const std::vector<pit::TestRow>& tests() const { return tests_; }
    void showTab(int tab);
    // The progress panel's values for a group "[ids]" (the selected node of Zadania).
    std::function<pit::Totals(const pit::Line& group)> totals;

signals:
    // A topic was opened: its name and ids; examples for the Przykłady button.
    void topicOpened(const QString& name, const pit::Line& ids, bool examples);
    // A topic of the Podręcznik tab was opened: its name and ids (docs/textbook.md).
    void textbookOpened(const QString& name, const pit::Line& ids);
    // A test not yet done was opened in the Testy tab: its row and its section's name.
    void testOpened(const pit::TestRow& row, const QString& section);
    // The selection of the Zadania tree moved to the node with these ids (the Pomocnik's remarks
    // 10, 11, 12 and 14, docs/media.md).
    void zadaniaSelected(const pit::Line& ids);
    // The Podręcznik tab was clicked (remark 29).
    void podrecznikClicked();

protected:
    void resizeEvent(QResizeEvent*) override;
    void paintEvent(QPaintEvent*) override;

private:
    void placeChildren();
    void open(int tab, int row, bool examples);

    Session& session_;
    ui::BitmapButton* tabs_[3] = {};
    TopicList* lists_[3] = {};
    QWidget* help_ = nullptr;
    ui::BitmapButton* examples_ = nullptr;
    int tab_ = 0;
    bool barsLive_ = false;  // the panel shows 0 % until the Zadania selection changes
    std::vector<pit::TestRow> tests_;
};
