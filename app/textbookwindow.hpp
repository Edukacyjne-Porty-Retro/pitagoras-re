#pragma once

// "Podręcznik" (docs/textbook.md): the textbook window a topic of the Podręcznik tab opens. A page of
// the topic's lines with both scroll bars, which scrolls by records, and the Przykłady button when
// the topic links to an exercise set (`.ex code`).

#include "pit/markup.hpp"

#include <QWidget>

#include <memory>

class ExeResources;
class PageFonts;
class QScrollBar;
namespace ui {
class BitmapButton;
}

class TextbookWindow : public QWidget {
    Q_OBJECT
public:
    // lines: the topic's records (with the " " the original appends); label: its name in the tree.
    TextbookWindow(const QString& dataFolder, const ExeResources& res, const QString& label, pit::Lines lines,
                   QWidget* parent);
    ~TextbookWindow() override;

    // The 1-based record at the top of the page, as the original keeps it.
    int first() const { return first_; }
    void scrollTo(int first);
    void lineDown() { scrollTo(first_ + 1); }
    void lineUp() { scrollTo(first_ - 1); }
    void pageDown();
    void pageUp();
    int lastFirst() const;  // the last record that can be at the top

    QString label() const { return label_; }

signals:
    // Przykłady: the linked set's code (looked up in TREE_ID.DAT by the receiver) and the label.
    void examplesRequested(const pit::Line& code, const QString& label);

protected:
    void keyPressEvent(QKeyEvent*) override;
    void wheelEvent(QWheelEvent*) override;
    void paintEvent(QPaintEvent*) override;
    void resizeEvent(QResizeEvent*) override;

private:
    class Page;
    void measure();
    int recordHeight(int record) const;  // 1-based
    int pageRecords() const;  // records with a height passed by one page step
    void relayout();

    std::unique_ptr<PageFonts> fonts_;
    QString label_;
    pit::Lines lines_;
    pit::Line link_;  // the `.ex` code, spaces removed
    std::vector<int> heights_;
    int first_ = 1;
    int wheelRest_ = 0;
    ui::BitmapButton* examples_ = nullptr;
    Page* page_ = nullptr;
    QScrollBar* vbar_ = nullptr;
    QScrollBar* hbar_ = nullptr;
};
