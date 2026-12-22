// The tools the original borrows from Windows: Notatnik (notepad.exe), Kalkulator (calc.exe) and the
// picture editor (pbrush.exe). The port starts the platform's own programs instead, by the owner's
// choice (docs/tools.md).
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

namespace tools {

// Creates the text file when it is missing and opens it in the platform's text editor (the
// program that opens .txt files). False when nothing could be started.
bool openTextFile(const QString& path);

// Starts the platform's calculator; false when none is found or it does not start.
bool startCalculator();

// Starts a paint program; false when none is found or it does not start.
bool startPaint();

}  // namespace tools
