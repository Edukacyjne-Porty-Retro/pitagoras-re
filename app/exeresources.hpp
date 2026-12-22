#pragma once

// Bitmaps and menus read from the user's own Pit2000.exe (docs/formats.md#executables). The port
// ships none of the original's pictures; it takes them from the installed copy at run time.

#include "pit/ne.hpp"

#include <QHash>
#include <QImage>
#include <QString>

#include <optional>

class ExeResources {
public:
    // Reads <folder>/Pit2000.exe (any letter case). Throws pit::FormatError or std::runtime_error.
    explicit ExeResources(const QString& folder);

    // A BITMAP resource by name ("D1733") or "#id"; a null image when there is none.
    QImage bitmap(const QString& name) const;

    // A MENU resource by name ("PITMENU").
    std::optional<pit::Menu> menu(const QString& name) const;

private:
    pit::Bytes exe_;
    pit::NeModule module_;
    mutable QHash<QString, QImage> cache_;
};

// A file in the data folder, whatever its letter case; empty when missing.
QString findDataFile(const QString& folder, const QString& name);

// CP1250 bytes as a QString.
QString fromCp1250(const pit::Bytes& text);
