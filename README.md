# Pitagoras 2000 port

A reimplementation of **Pitagoras 2000**, a Polish mathematics tutor for schools by Nahlik Soft
(Windows 3.1/95, 2000), for current Windows, Linux and macOS. It keeps the original's look and
rules: the exercises with their hints and answer checking, the textbook (Podręcznik) and its
examples, the tests (Testy), the student results and their charts, the help file and the
Pomocnik.

This is an independent project, not affiliated with Nahlik Soft. **It contains none of the
original's files**: no exercises, pictures, sounds or texts. To use it you need your own installed
copy of Pitagoras 2000; the port reads that folder and never writes into it.

## Download

Ready-made packages are on the repository's **Releases** page:

- **continuous**: built from the latest commit, replaced on every push.
- **vX.Y.Z**: a tagged version, when there is one.

| System | File | How to start it |
|---|---|---|
| Windows 10 or later, 64-bit | `pitagoras-…-windows-x64.zip` | Unpack the zip anywhere and run `pitagoras.exe`. The program is not signed, so SmartScreen may warn about it: *More info → Run anyway*. |
| macOS 12 or later (Apple silicon and Intel) | `pitagoras-…-macos.dmg` | Open the disk image and drag **pitagoras** to Applications. The program is not notarised (the project has no Apple developer account), so the first start is blocked: open *System Settings → Privacy & Security* and click *Open Anyway*, or run `xattr -dr com.apple.quarantine /Applications/pitagoras.app` in Terminal. |
| Linux, x86-64 (glibc 2.35 or later, e.g. Ubuntu 22.04) | `pitagoras-…-linux-x86_64.AppImage` | `chmod +x` the file and run it. It needs FUSE 2 (`libfuse2`); without it, run it with `--appimage-extract-and-run`. |

## First start

The port asks once for the folder of your installed Pitagoras 2000, the one that holds
`Pit2000.exe`, `CONTROL.DAT`, `GPH.RES` and `PIT-P.BNK` or `PIT-L.BNK` (on Windows usually
`C:\Program Files\Pitagoras 2000` or wherever the installer put it). It remembers the folder; if
the folder moves, it asks again. The original's installer runs only on Windows: on Linux or macOS,
copy the installed folder from a Windows machine, or install it with Wine and point the port at
the folder inside the Wine prefix.

`pitagoras --data FOLDER` uses another folder for one run.

## Where the port keeps its data

Students and their results are the port's own files, in the original's formats, kept apart from
the original's folder:

- Windows: `%APPDATA%\pitagoras-re\Pitagoras\students`
- macOS: `~/Library/Application Support/pitagoras-re/Pitagoras/students`
- Linux: `~/.local/share/pitagoras-re/Pitagoras/students`

The settings (the data folder, window places, sound) are in the platform's usual place for
application settings, under `pitagoras-re/Pitagoras`.

## Using it

It works like the original: choose a student, then a topic in Tematy (Zadania, Podręcznik,
Testy). As in the original, the main window's function keys open its windows when the main window
has the focus (click its background): F2 Wyniki ogólne, F3 Bieżąca sesja, F4 Postępy w nauce,
F5 Notatnik, F6 Zakres, F7 Wybór ucznia, F8 sound on or off, F9 O programie; F1 opens the help in
the program's windows. Notatnik, Kalkulator and the picture editor start the system's own text
editor, calculator and paint program.

On high-resolution screens the windows are scaled by a whole number (1, 2, 3, …) so that the
original's pixel graphics stay sharp; on a screen scaled to 125 % or 150 % they therefore keep
their original size. Set the environment variable `QT_SCALE_FACTOR_ROUNDING_POLICY=PassThrough`
to scale by the exact factor instead.

## Building from source

Needs CMake 3.21 or later, a C++20 compiler and Qt 6.5 or later (Widgets, PrintSupport, and
Multimedia for sounds).

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
build/app/pitagoras
```

The core library and the command-line tool `pit-tool` (file dumps, answer checking, layout) build
without Qt with `-DPIT_BUILD_APP=OFF`. `cpack --config build/CPackConfig.cmake` packs a zip (Windows)
or a disk image (macOS); the release workflow in `.github/workflows/release.yml` shows the whole
packaging, the AppImage included ([docs/packaging.md](docs/packaging.md)).

## How it was made

The port is written from rules recorded in `docs/`, gathered from the original's data files, its
behaviour (run under Wine) and the analysis of its executable; no code was translated from the
original. [docs/PLAN.md](docs/PLAN.md) has the plan and status, and
[docs/PORTING_GUIDELINES.md](docs/PORTING_GUIDELINES.md) the process rules. `tools/check.sh` runs
every test layer, part of which needs an installed copy of the original in `Pitagoras 2000/`.

## Licence

GPL-3.0-or-later ([LICENSE](LICENSE)). The program includes Wine's System font
(`third_party/wine-fonts`, LGPL-2.1-or-later), whose licence, authors and source come with every
package. Pitagoras 2000 itself belongs to its authors and is not part of this project.
