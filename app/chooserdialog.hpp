#pragma once

// The chooser "Lista zadań" (docs/ui.md#the-chooser-lista-zadań, docs/catalog.md#the-chooser): the exercise
// files of one topic, a preview of one exercise's text, the previous result, OK, Anuluj, Pomoc.

#include "pit/catalog.hpp"
#include "pit/results.hpp"

#include <QDialog>
#include <QImage>

#include <functional>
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

    // The student's previous result for a file ("Poprzedni wynik"), or none.
    std::function<const pit::ResultRecord*(const pit::ChooserEntry&)> previous;
    // The Pomocnik's remarks (docs/media.md): 21 to 24 for the selected file's previous result, 31
    // for the Przykłady list. Set `remark`, then call announce() once for the list as it opens.
    std::function<void(int)> remark;
    void announce();

    // Shows the list again after its exercise: the same row, with a new preview and result.
    void comeBack();

protected:
    void paintEvent(QPaintEvent*) override;

private:
    void preview(int row);
    void remarkFor(int row);

    Session& session_;
    QString topic_;
    std::vector<pit::ChooserEntry> entries_;
    QListWidget* list_ = nullptr;
    QImage preview_;
    int previewIndex_ = -1;
    bool examples_ = false;
    bool announced_ = false;
    std::unique_ptr<PageFonts> fonts_;
};
