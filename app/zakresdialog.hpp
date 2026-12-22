#pragma once

// "Zakres" (docs/ui.md#zakres, docs/catalog.md#zakres): the scope picture, five class check boxes
// for the shown scope, OK and Pomoc.

#include "pit/catalog.hpp"

#include <QDialog>

class ExeResources;
namespace ui {
class BitmapButton;
}

class ZakresDialog : public QDialog {
    Q_OBJECT
public:
    ZakresDialog(const pit::Scope& scope, const ExeResources& res, QWidget* parent);
    const pit::Scope& scope() const { return scope_; }

protected:
    void paintEvent(QPaintEvent*) override;

private:
    void refresh();

    const ExeResources& res_;
    pit::Scope scope_;
    ui::BitmapButton* picture_ = nullptr;
    ui::BitmapButton* boxes_[5] = {};
};
