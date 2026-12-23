#pragma once

// The help (docs/help.md#the-port): PIT.HLP read by pit::parse_help and shown in a window of the
// port, in place of HLOAD.BIN and WinHelp. Help::topic opens a topic by its context string, as the
// Pomoc buttons and F1 do; Help::contents opens the contents of Pit.cnt, as Pomoc → Pitagoras does.

#include "pit/help.hpp"

#include <QDialog>
#include <QImage>
#include <QPointer>
#include <QWidget>

#include <map>
#include <memory>
#include <vector>

class QAbstractButton;
class QPushButton;
class QScrollArea;
class QTreeWidget;

// The topics of a help file, in the order of the file, with their pictures.
class HelpDocument {
public:
    struct Topic {
        QString title;
        std::uint32_t offset{};          // its TOPICOFFSET (|TTLBTREE)
        std::vector<const pit::HelpLink*> fixed, scrolling;  // the non-scrolling region, then the rest
        std::uint32_t back{}, forward{}; // browse sequence
    };

    // Throws std::runtime_error when the file cannot be read.
    explicit HelpDocument(const QString& path);

    const pit::HelpFile& file() const { return file_; }
    const std::vector<Topic>& topics() const { return topics_; }
    // The topic holding a TOPICOFFSET, or -1.
    int topicAt(std::uint32_t offset) const;
    // The topic of a context string, or -1.
    int topicOf(const QString& context) const;
    // The topic of a context hash (what jumps 0xE2, 0xE3, 0xE6 and 0xE7 hold), or -1.
    int topicOfHash(std::int32_t hash) const;
    // A jump's target: a TOPICOFFSET for 0xE0/0xE1 (WinHelp 3.0), a context hash otherwise.
    int jumpTarget(std::uint8_t kind, std::uint32_t value) const;
    // |bmN as an image (null when missing).
    QImage picture(int number) const;
    // The window definition "main": its place in 1/1024 of the screen, its colours.
    QRect place() const { return place_; }
    QColor background() const { return background_; }
    QColor fixedBackground() const { return fixedBackground_; }
    QString caption() const { return caption_; }

private:
    pit::Bytes data_;
    pit::HelpFile file_;
    std::vector<Topic> topics_;
    mutable std::map<int, QImage> pictures_;
    QRect place_{653, 102, 360, 600};
    QColor background_{Qt::white}, fixedBackground_{Qt::white};
    QString caption_;
};

// One region of a topic, laid out for a width and painted.
class HelpPage : public QWidget {
    Q_OBJECT
public:
    HelpPage(const HelpDocument& doc, QWidget* parent);
    void setLinks(std::vector<const pit::HelpLink*> links, QColor background);
    int heightForWidth(int w) const override;
    bool hasHeightForWidth() const override { return true; }
    // The jumps' targets in reading order (for screen tests).
    std::vector<int> jumps() const;

signals:
    void jump(int topic);

protected:
    void paintEvent(QPaintEvent*) override;
    void resizeEvent(QResizeEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mousePressEvent(QMouseEvent*) override;

public:
    struct Box {
        QRect rect;
        int baseline{};
        QString text;
        int font = -1;      // descriptor; -1 for a picture
        bool hot{};
        int target = -1;  // the jump's topic
        QImage image;
    };
    struct Hot {
        QRect rect;
        int topic = -1;
    };

private:
    int layout(int width, std::vector<Box>* boxes, std::vector<Hot>* hots) const;

    const HelpDocument& doc_;
    std::vector<const pit::HelpLink*> links_;
    QColor background_;
    std::vector<Box> boxes_;
    std::vector<Hot> hots_;
};

// The help window: Spis treści, Wstecz, << and >>, the topic's non-scrolling region, then the rest.
class HelpWindow : public QWidget {
    Q_OBJECT
public:
    explicit HelpWindow(std::shared_ptr<HelpDocument> doc, QWidget* parent = nullptr);
    void showTopic(int topic, bool record = true);
    int current() const { return current_; }
    // Follows the topic's nth jump (1-based, the non-scrolling region first); false when there is none.
    bool followJump(int n);

signals:
    void contentsRequested();

private:
    void sync();

    std::shared_ptr<HelpDocument> doc_;
    HelpPage* fixed_;
    HelpPage* scrolling_;
    QScrollArea* scroll_;
    QPushButton *back_, *prev_, *next_;
    int current_ = -1;
    std::vector<int> history_;
};

// Spis treści: the books and pages of Pit.cnt.
class HelpContents : public QDialog {
    Q_OBJECT
public:
    HelpContents(const HelpDocument& doc, const QString& cntPath, QWidget* parent = nullptr);
    QTreeWidget* tree() const { return tree_; }

signals:
    void topicChosen(int topic);

private:
    void choose();

    const HelpDocument& doc_;
    QTreeWidget* tree_;
};

namespace Help {

// The data folder holding PIT.HLP and Pit.cnt; set once at start.
void setFolder(const QString& folder);
// A topic by its context string (an empty one opens nothing, as in the original).
void topic(const QString& context);
// The contents (Pomoc → Pitagoras, the toolbar's Pomoc).
void contents();
// A window's Pomoc button and F1 open its topic (button may be null: F1 only).
void bind(QWidget* window, QAbstractButton* button, const QString& context);
// The windows, for screen tests.
HelpWindow* window();
HelpContents* contentsDialog();

}  // namespace Help
