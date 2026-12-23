// SPDX-License-Identifier: GPL-3.0-or-later
#include "systemtools.hpp"

#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QUrl>

namespace tools {

namespace {

#if !defined(Q_OS_WIN) && !defined(Q_OS_MACOS)
// The first program of the list found on the PATH, started detached.
bool startFirst(std::initializer_list<const char*> programs)
{
    for (const char* name : programs) {
        const QString path = QStandardPaths::findExecutable(QString::fromLatin1(name));
        if (!path.isEmpty() && QProcess::startDetached(path, {}))
            return true;
    }
    return false;
}
#endif

#ifdef Q_OS_MACOS
// An application bundle started through `open -a`, when it is installed.
bool startApp(const char* name)
{
    const QString app = QString::fromLatin1(name);
    for (const QString& dir : {QStringLiteral("/Applications"), QStringLiteral("/System/Applications"),
                               QDir::homePath() + QStringLiteral("/Applications")})
        if (QFileInfo::exists(dir + QLatin1Char('/') + app + QStringLiteral(".app")))
            return QProcess::startDetached(QStringLiteral("/usr/bin/open"), {QStringLiteral("-a"), app});
    return false;
}
#endif

}  // namespace

bool openTextFile(const QString& path)
{
    if (!QFileInfo::exists(path)) {
        QDir().mkpath(QFileInfo(path).absolutePath());
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly)) return false;
    }
#ifdef Q_OS_WIN
    // As the original: Notepad on the file.
    if (QProcess::startDetached(QStringLiteral("notepad.exe"), {QDir::toNativeSeparators(path)}))
        return true;
#endif
    return QDesktopServices::openUrl(QUrl::fromLocalFile(path));
}

bool startCalculator()
{
#if defined(Q_OS_WIN)
    return QProcess::startDetached(QStringLiteral("calc.exe"), {});
#elif defined(Q_OS_MACOS)
    return startApp("Calculator");
#else
    return startFirst({"gnome-calculator", "kcalc", "qalculate-qt", "qalculate-gtk", "mate-calc",
                       "galculator", "xcalc"});
#endif
}

bool startPaint()
{
#if defined(Q_OS_WIN)
    return QProcess::startDetached(QStringLiteral("mspaint.exe"), {});
#elif defined(Q_OS_MACOS)
    return startApp("Paintbrush");
#else
    return startFirst({"kolourpaint", "pinta", "drawing", "mtpaint", "gimp"});
#endif
}

}  // namespace tools
