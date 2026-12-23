#pragma once

// Where the user's copy of the original lives (docs/ui.md#the-data-folder): the port ships none of
// its files, so it asks for the folder on first run and remembers it.

#include <QString>
#include <QStringList>

class QWidget;

// The files the port cannot run without that are missing from folder (names as the original
// spells them; a bank counts when either PIT-P.BNK or PIT-L.BNK is there). Empty: the folder will do.
QStringList missingDataFiles(const QString& folder);

// The data folder to use: `given` (from --data) when set, else the one saved in the settings when
// it still holds the original's files, else the user's choice in the platform's folder dialog,
// which is then saved. Empty when the user gives up.
QString resolveDataFolder(const QString& given, QWidget* parent = nullptr);
