#pragma once

// The chooser "Lista zadań" (docs/ui.md#the-chooser, docs/catalog.md#the-chooser): the exercise
// files of one topic, a preview of one exercise's text, the previous result, OK, Anuluj, Pomoc.

#include "pit/catalog.hpp"

#include <QDialog>
#include <QImage>

#include <memory>
#include <vector>

class QListWidget;
class Session;
class PageFonts;

class ChooserDialog : public QDialog {
    Q_OBJECT
public:
    // examples: the "Przykłady" list (files marked \ex) instead of the exercises.
    ChooserDialog(Session& session, const QString& topic, const pit::Line& ids, bool examples, QWidget* parent);
    ~ChooserDialog() override;

    bool empty() const { return entries_.empty(); }
    // The chosen file, after OK.
    const pit::ChooserEntry* chosen() const;

    // Picks the preview exercise with this index instead of a random one (screen tests).
    void setPreviewIndex(int index);
    // Selects the list's row (0-based), as a click on it does (screen tests).
    void selectRow(int row);

protected:
    void paintEvent(QPaintEvent*) override;

private:
    void preview(int row);

    Session& session_;
    QString topic_;
    std::vector<pit::ChooserEntry> entries_;
    QListWidget* list_ = nullptr;
    QImage preview_;
    int previewIndex_ = -1;
    std::unique_ptr<PageFonts> fonts_;
};
