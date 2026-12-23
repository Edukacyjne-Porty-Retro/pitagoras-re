# Pitagoras 2000 port

Reimplementation of Pitagoras 2000 (Nahlik Soft, Win16, Borland Pascal 7) as a Qt 6 application for
Windows, Linux and macOS. Licence: GPL-3.0-or-later.

Read first:

- [docs/PORTING_GUIDELINES.md](docs/PORTING_GUIDELINES.md): process rules (never commit the original's
  files; reimplement from written rules, never translate decompiled code; label every claim with its
  evidence).
- [docs/PLAN.md](docs/PLAN.md): decisions, findings, architecture, milestones, open questions.
- [docs/re-notes.md](docs/re-notes.md): reverse-engineering notes with Ghidra addresses.
- [docs/formats.md](docs/formats.md): file formats and the canonical dump.
- [docs/markup.md](docs/markup.md): how the exercises, textbook and glossary are read.
- [docs/render.md](docs/render.md): text page and maths layout.
- [docs/answers.md](docs/answers.md): the expression evaluator and answer checking.
- [docs/ui.md](docs/ui.md): screens and windows of the original, with their geometry.
- [docs/catalog.md](docs/catalog.md): topic trees, the scope (Zakres) and the chooser's lists.
- [docs/results.md](docs/results.md): student files, recorded results, totals and the Wyniki windows.
- [docs/tests.md](docs/tests.md): the Testy tab, test mode and its clock, `usr*.tst`, Wyniki testów.
- [docs/textbook.md](docs/textbook.md): the Podręcznik window and its scrolling, Przykłady, example mode.
- [docs/tools.md](docs/tools.md): Notatnik, Kalkulator and the picture editor (the platform's programs).
- [docs/media.md](docs/media.md): the Pomocnik (HELP.BIN), sounds, Dźwięk, Standardowe ustawienia okien.
- [docs/help.md](docs/help.md): how the original opens PIT.HLP (HLOAD.BIN, topics per window) and the WinHelp format.
- [docs/packaging.md](docs/packaging.md): install rules, the Windows zip, macOS disk image and Linux AppImage, the release workflow.

Every reader in `core/` has a Python twin (`tools/pitfmt.py` for formats, `tools/pitmarkup.py` for
markup); change both together and keep `tools/check.sh` green (identical dumps, also on damaged input).

## Layout

- `core/`: C++20, no Qt (formats, markup, math layout, answer checking).
- `cli/`: `pit-tool`, dumps and checks; links only the core.
- `app/`: Qt 6 Widgets front end.
- `tests/`: CTest tests.
- `tools/`: Python reference readers and the Wine harness. Run Python with `-I`.
- `third_party/wine-fonts/`: Wine's System font (LGPL-2.1-or-later) with its source, built into the app.
- `Pitagoras 2000/`: the user's installed copy of the original (git-ignored, read only).
- `work/`: Ghidra project, Wine prefix, traces, screenshots (git-ignored).

## Commands

Every test layer in one command (build, unit tests, C++ vs Python dumps, damaged-input test):

```bash
tools/check.sh
```

Canonical dump of the original (`docs/formats.md`); keep dumps in `work/`, never commit them:

```bash
build/cli/pit-tool dump "Pitagoras 2000" > work/dump-cpp.txt
```

Parse trees of the markup, and the self-test (unknown commands, unresolved references):

```bash
build/cli/pit-tool markup "Pitagoras 2000" > work/markup-cpp.txt
```

```bash
build/cli/pit-tool selftest "Pitagoras 2000"
```

Drawing operations of text lines (fixed metrics), and an exercise page rendered by the port:

```bash
build/cli/pit-tool layout 'Wzór: $\frac{1}{2}$'
```

```bash
QT_QPA_PLATFORM=offscreen build/app/pitagoras --show 'PIT-L3.RES/FU-PO-07.EXF#1' --png work/page.png
```

Read an expression as the original does, and check a typed answer against correct answers (`/C/` lines):

```bash
build/cli/pit-tool eval '2s(3)' 'SQRT(2)/2'
```

```bash
build/cli/pit-tool check --evaluate '1/2' '0.5'
```

Replay hints, answers and leaving on one exercise and print the points and the score:

```bash
build/cli/pit-tool score "Pitagoras 2000" 'PIT-L1.RES/FU-TR-09.EXF#3' answer:1:1 answer:1:30,150 hint:2 answer:2:120,300
```

A textbook topic (by name or number), and one picture block as drawing operations:

```bash
QT_QPA_PLATFORM=offscreen build/app/pitagoras --show 'PIT-P.BNK/PODR.DAT#Czworokat' --png work/page.png
```

Add `--ops` to print the drawing operations with the real fonts, for comparing with a relay trace
of the original (`docs/render.md#checked-against-the-original`).

An exercise's picture pane ("Obrazki"), drawn as its client area:

```bash
QT_QPA_PLATFORM=offscreen build/app/pitagoras --show 'PIT-P7.RES/7SYM-01.EXF#4' --pane --png work/pane.png
```

The hints page ("Wskazówki") of an exercise, the whole help block at once:

```bash
QT_QPA_PLATFORM=offscreen build/app/pitagoras --show 'PIT-P7.RES/7SYM-01.EXF#2' --hint --png work/hint.png
```

Add `--question N` to take question N's hints instead of the first question with hints.

```bash
build/cli/pit-tool picture --textbook '\window 3,1,63,9' '\scale 0,0,3,1' '\draw 0.2,0.8,0.8,0.8'
```

Build and test:

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug && cmake --build build && ctest --test-dir build --output-on-failure
```

Core only, without Qt:

```bash
cmake -S . -B build-core -DPIT_BUILD_APP=OFF && cmake --build build-core
```

The main window or the student dialog drawn by the port, for comparing with a screenshot of the
original (`--background` picks the `*.btm` instead of a random one, `--size WxH` resizes the window first):

```bash
QT_QPA_PLATFORM=offscreen build/app/pitagoras --data "Pitagoras 2000" --screen main --background tlopit2.btm --png work/main.png
```

`--wheel N,X,Y` turns the wheel N notches down at X,Y of the window drawn. With `--screen main`,
`--keep-settings` restores and saves the window and options as a normal run does and prints them
(use a scratch `XDG_CONFIG_HOME`), and `--close-pomocnik` closes the Pomocnik as its own button does.

A results window (`summary`, `overall`, `session`, `progress`) for a student; `--student NAME` loads
the student from `userlist.pit` in the app's data folder (point `XDG_DATA_HOME` at a scratch folder
holding `pitagoras-re/Pitagoras/students/` to use a test file; `tools/studentfixtures.py` writes
made-up ones):

```bash
QT_QPA_PLATFORM=offscreen build/app/pitagoras --data "Pitagoras 2000" --student 'Uczeń' --screen overall --png work/overall.png
```

The Testy tab (`testy`, `--item N` selects row N), a test (`test`, row N's test; `--type` answers it,
message boxes close by themselves), Wyniki testów (`tests`), or Wyniki testu (`testresult` with
`--percent` and `--seconds`); with a scratch `XDG_CONFIG_HOME` the scope is the original's:

```bash
QT_QPA_PLATFORM=offscreen build/app/pitagoras --data "Pitagoras 2000" --student 'Uczeń' --screen testy --item 2 --png work/testy.png
```

A textbook topic in its window (`--lines N` arrow steps, then `--pages N` Page Downs), or the first
example of a Zadania topic in example mode (`--item N` picks the file, `--reveals N` clicks Dalej). The
window's height follows the screen; for comparing with the original's 1024 × 768 run, give the
offscreen platform a screen of that size with a JSON file
(`{"screens":[{"name":"s0","x":0,"y":0,"width":1024,"height":768,"logicalDpi":96,"logicalBaseDpi":96,"dpr":1}]}`):

```bash
QT_QPA_PLATFORM="offscreen:configfile=$PWD/work/screen.json" build/app/pitagoras --data "Pitagoras 2000" --screen textbook --topic 'Obliczenia liczbowe' --pages 2 --png work/textbook.png
```

Press keys with `--key KEY` (repeatable; in the first modal window, which reports whether it closed, or
in the main window; `docs/ui.md#keyboard`). Run menu commands first with `--command ID` (repeatable;
`-306` is the toolbar's Kalkulat.), or with `--screen exercise` click toolbar buttons with `--tool N`
(1-based from the left; 6 Notes, 7 the picture editor); message boxes close by themselves and print
their title and text. Stand-in programs on the PATH show what is
started (`docs/tools.md`):

```bash
QT_QPA_PLATFORM=offscreen build/app/pitagoras --data "Pitagoras 2000" --student 'Uczeń' --screen main --command=-306 --png work/main.png
```

Topics, levels and chooser lists of both scopes (compared with the Python twin by `check.sh`):

```bash
build/cli/pit-tool catalog "Pitagoras 2000" > work/catalog-cpp.txt
```

The Zakres dialog, or a topic's chooser (`--question N` fixes the preview's exercise):

```bash
QT_QPA_PLATFORM=offscreen build/app/pitagoras --data "Pitagoras 2000" --screen chooser --topic Symetria --question 2 --png work/chooser.png
```

Type keys into the answer field's formula editor and print the text, cursor and stop after each step
(`:left :right :up :down :bs :del :frac :root :clear :click:X,Y`):

```bash
build/cli/pit-tool type 12+3 :left :left :bs
```

The exercise window of a topic (`--question N` fixes the exercise; `--hint` opens the hints after one
click on Wskazówka, `--pane` the picture pane; `--type STEP`, repeatable, types into the answer field
with the same steps plus `:pow` and `:ret`; `--item N` takes the list's Nth file, `--reveals N` clicks
Wskazówka N times, which opens the hint pictures when a page has them; the window's height follows the
screen, 569 on one 768 high, and `--size WxH` gives another client size):

```bash
QT_QPA_PLATFORM=offscreen build/app/pitagoras --data "Pitagoras 2000" --screen exercise --topic Symetria --question 2 --type 12+3 --png work/exercise.png
```

A help topic by its context string (`--item N` follows its Nth jump), or the contents
(`--screen helpcontents`); `PIT_TRACE_HELP=1` prints each topic a button or F1 opens:

```bash
QT_QPA_PLATFORM=offscreen build/app/pitagoras --data "Pitagoras 2000" --screen help --topic MenuPasek --png work/help.png
```

O programie, or Drukuj wyniki's page on A4 at 150 dpi (`--date` fixes the date):

```bash
QT_QPA_PLATFORM=offscreen build/app/pitagoras --data "Pitagoras 2000" --student 'Uczeń' --screen printout --date 2026-12-23 --png work/print.png
```

A button's tip, as the original draws it:

```bash
QT_QPA_PLATFORM=offscreen build/app/pitagoras --tip 'wstaw potęgę' --png work/tip.png
```

Run the app headless; without `--data` it uses the folder chosen on first run, asking with the
platform's folder dialog when none is saved yet (`docs/ui.md#the-data-folder`; `--show` still
defaults to `Pitagoras 2000` in the current folder):

```bash
QT_QPA_PLATFORM=offscreen build/app/pitagoras --data "Pitagoras 2000"
```

Install the port into a scratch tree, or pack it into a zip or (on macOS) a disk image
(`docs/packaging.md`; on Windows add `-C Release`):

```bash
DESTDIR=work/inst cmake --install build --prefix /usr
```

```bash
cpack --config build/CPackConfig.cmake -B work/package
```

File manifest of the original (names, sizes, hashes only):

```bash
python3 -I tools/manifest.py > docs/manifest.tsv
```

Run the original headless and take a screenshot. Always through the 32-bit Wine container (build the
image once with `tools/wine/container.sh build`; needs rootless Podman):

```bash
tools/wine/container.sh tools/wine/run.sh --shot work/shot.png --wait 20
```

`--steps FILE` drives the UI afterwards (`click X Y`, `dclick X Y`, `move X Y`, `drag X1 Y1 X2 Y2`, `size CLASS W H`, `focus`, `key K`, `type T`,
`sleep N`, `shot FILE`, `tree FILE` for every window with its rectangles; `wnd FILE` for winedbg's bare tree). `tools/wine/steps/textbook.steps` opens the first
textbook topic, `tools/wine/steps/exercise.steps` an exercise, `tools/wine/steps/pane.steps` an
exercise's picture pane, `tools/wine/steps/answer.steps` two wrong answers (`move X Y` parks the pointer; keys go to the window under it, or to the one
pinned with `focus`). The image patches Wine's 16-bit USER (`tools/wine/patches/`) so that choosing a
student no longer crashes and windows shown with `SetWindowPos` keep their size (`docs/re-notes.md`). Set `PIT_FONTS` to a folder with your own Arial for faithful text widths;
`PIT_WINE_IMAGE` and `PIT_WINE_WORK` pick another image and prefix; `PIT_SCREEN=1024x900` another display size; `PIT_WINE_THEME=classic` turns Wine's
visual theme off (`docs/ui.md#standard-controls`).

`tree` needs `work/wndtree.exe`, built once with the host's MinGW; `tools/wndtree.py` prints a recorded
tree with rectangles relative to each parent (`docs/ui.md`). `size` needs `work/winsize.exe`, built the
same way from `tools/wine/winsize.c`:

```bash
i686-w64-mingw32-gcc -O2 -s -o work/wndtree.exe tools/wine/wndtree.c
```

With a trace (filter it with `rg`, never read it whole):

```bash
WINEDEBUG=-all,+int21 tools/wine/container.sh tools/wine/run.sh --log work/trace.log
```

## Ghidra

Project `work/ghidra/pitagoras.gpr`, program `Pit2000.exe`. Through the MCP bridge: never call
`close_project` (it leaves the bridge stuck with "two or more projects active"; recovering needs a
Ghidra restart). Save with `save_project` after renaming. Setup and conventions: `docs/re-notes.md`.

## Known environment issue

The original fails at start-up under the host's Wine 11.23 (WoW64) with error 100. That is a Wine bug
(`int 21h` does not preserve ES), not the program's; see `docs/re-notes.md`. It runs under the
container's 32-bit Wine 10.0, so never run it with the host's `wine`. Do not patch the EXE.
