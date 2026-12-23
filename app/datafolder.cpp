#include "datafolder.hpp"

#include "exeresources.hpp"

#include <QDir>
#include <QFileDialog>
#include <QMessageBox>
#include <QSettings>

namespace {

const QString kKey = QStringLiteral("dataFolder");

// Asks for a folder until it holds the original's files or the user gives up.
QString askForFolder(QWidget* parent, QString start)
{
    while (true) {
        QFileDialog dialog(parent, QStringLiteral("Wskaż folder programu Pitagoras 2000"), start);
        dialog.setFileMode(QFileDialog::Directory);
        dialog.setOption(QFileDialog::ShowDirsOnly);
        if (dialog.exec() != QDialog::Accepted) return {};
        const QStringList chosen = dialog.selectedFiles();
        const QString folder = chosen.isEmpty() ? dialog.directory().absolutePath() : chosen.first();
        const QStringList missing = missingDataFiles(folder);
        if (missing.isEmpty()) return QDir(folder).absolutePath();
        QMessageBox box(QMessageBox::Warning, QStringLiteral("Pitagoras 2000"),
                        QStringLiteral("W folderze %1 nie ma plików programu Pitagoras 2000: %2.")
                            .arg(QDir::toNativeSeparators(folder), missing.join(QStringLiteral(", "))),
                        QMessageBox::Retry | QMessageBox::Cancel, parent);
        box.setInformativeText(QStringLiteral("Wskaż folder, w którym zainstalowano program."));
        if (box.exec() != QMessageBox::Retry) return {};
        start = folder;
    }
}

} // namespace

QStringList missingDataFiles(const QString& folder)
{
    QStringList missing;
    if (folder.isEmpty() || !QDir(folder).exists())
        return {QStringLiteral("Pit2000.exe"), QStringLiteral("CONTROL.DAT"), QStringLiteral("GPH.RES"),
                QStringLiteral("PIT-P.BNK")};
    for (const char* name : {"Pit2000.exe", "CONTROL.DAT", "GPH.RES"})
        if (findDataFile(folder, QString::fromLatin1(name)).isEmpty()) missing << QString::fromLatin1(name);
    if (findDataFile(folder, QStringLiteral("PIT-P.BNK")).isEmpty()
        && findDataFile(folder, QStringLiteral("PIT-L.BNK")).isEmpty())
        missing << QStringLiteral("PIT-P.BNK");
    return missing;
}

QString resolveDataFolder(const QString& given, QWidget* parent)
{
    if (!given.isEmpty()) return given;
    QSettings settings;
    const QString saved = settings.value(kKey).toString();
    if (!saved.isEmpty() && missingDataFiles(saved).isEmpty()) return saved;
    // Start where the saved folder was, when that still exists (it may have lost its files).
    const QString chosen = askForFolder(parent, !saved.isEmpty() && QDir(saved).exists() ? saved : QDir::homePath());
    if (!chosen.isEmpty()) settings.setValue(kKey, chosen);
    return chosen;
}
