#pragma once

// "O programie..." (308; docs/ui.md#o-programie): the picture n_about.bmp from GPH.RES, which holds
// all the text, and an OK button.

#include <QDialog>
#include <QImage>

class AboutDialog : public QDialog {
    Q_OBJECT
public:
    AboutDialog(const QString& dataFolder, QWidget* parent);

protected:
    void paintEvent(QPaintEvent*) override;

private:
    QImage picture_;
};

// A member of an archive in the data folder (any letter case) as an image; null when missing.
QImage archiveImage(const QString& dataFolder, const QString& archive, const QString& member);
