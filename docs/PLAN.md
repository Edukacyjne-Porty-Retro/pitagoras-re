# Pitagoras 2000 port: plan

Status: M6 done, M7 in progress (2026-12-23): the first-run folder picker is done ([ui.md](ui.md#the-data-folder)); install rules and packages for the three systems are written, with a release workflow that replaces the pre-release `continuous` on every push and releases tags `vX.Y.Z` ([packaging.md](packaging.md); the install tree and cpack checked locally, the workflows not yet run); macOS unsigned and not notarised (no Apple developer account, §9); the README written; keyboard behaviour (the original's keys read from every window's key handler and checked under Wine: no dialog keys, the main window's F2-F9; [ui.md](ui.md#keyboard)) and HiDPI (whole-number scale factors, [ui.md](ui.md#hidpi)) done; left: running the CI packages and clean installs on the three systems. M6 slices, along the menus (exit: every item of `PITMENU` and `PITMENU2` implemented or listed as dropped): (1) results: the student files (`userlist.pit`, `usr*.DTn`, `usr*.tst`, [formats.md](formats.md#student-files)), recording a finished exercise, the Tematy bars and the chooser's "Poprzedni wynik", the exit summary (Przed/Po), Wyniki → Bieżąca sesja, Wyniki ogólne, Postępy w nauce, and Wybór ucznia on the student list, done (rules in [results.md](results.md); the results file decoded and round-tripped through the original, `pit::` results functions with unit tests and a dump with a Python twin; the summary, Wyniki ogólne, Bieżąca sesja, Postępy and Poprzedni wynik match the original's pixels apart from the native buttons and glyphs; left: none after slices 5 and 6); (2) tests: the Testy tab, test mode and its timing, Wyniki testów, done (rules in [tests.md](tests.md); `usr*.tst` decoded from the original's own files, `pit::` test functions with unit tests and a dump with a Python twin; the Testy tab, the test window, Wyniki testu and Wyniki testów match the original's screenshots; a test played to the end in the port records the items the original writes; Pytanie's fallback to the exercise text agrees with the original on all the data, as only test files need it); (3) textbook and examples (Przykłady), done (rules in [textbook.md](textbook.md); the Podręcznik window opened through `PODRLS.DAT`, scrolled by records as the original, its page matching the original's row for row at six scroll positions; Przykłady from Tematy and from the textbook's link; the exercise window's example mode with "Rozwiązanie zadania"; `.play` lines take 6 pixels; the scrolling rules measured at four screen heights, which also found and fixed the `\bigl(` brackets' line height; left: the code behind the fitted divisions, the vertical bar's 0–100 range, what the horizontal bar scrolls); the glossary (Słownik) moved to slice 7, as only `PITMENU2` has it; (4) tools: Notatnik (also MBT7), Kalkulator, the picture editor (MBT8), done (rules in [tools.md](tools.md); the original only starts `notepad.exe`, `calc.exe` and `pbrush.exe`, so by the owner's choice the port starts the platform's text editor, calculator and paint program; the student's notes file and "Brak kalkulatora." as the original; `--command` runs menu commands headless); (5) options and media: Standardowe ustawienia okien (`wpos.dat`), Pomocnik (`HELP.BIN`, the `Z-*.DAT` animations), Dźwięk and the sounds, done in the port (rules in [media.md](media.md); the remark protocol, its table and every sender read from both programs and checked against a sound trace of the original; the Pomocnik is a window of the port with HELP.BIN's timer and drop rules, its AVIs read by the port; sounds through Qt Multimedia when present; `.play` commentaries stay off, as the original has them disabled; the exercise window's place kept for the run; left: the Pomocnik's pixels against the original, which Wine draws blank); (6) help and printing: the `PIT.HLP` viewer (also MBTHELP/F1), O programie, Drukuj wyniki, done (rules in [help.md](help.md); how the original opens help through `HLOAD.BIN` and the topic each window asks for read from the code; the WinHelp reader `pit::parse_help` with its Python twin, identical dumps of PIT.HLP and of 200 damaged copies; the help window with Pit.cnt's contents, topics with their fonts, pictures and jumps, every Pomoc button and F1 wired to the topic the code sends; O programie (n_about.bmp, OK, F1 CharProg) and Drukuj wyniki (the printout's page from the code, through the platform's print dialog; the original crashes under Wine without a printer, so the page itself is unseen), done; on the way, the Zadania tree follows the scope and the Testy tab hides without tests, checked against the original with Klasa V alone); (7) the second bank and `PITMENU2` with the glossary (Słownik, `DICT.DAT`), then the menu checklist, done ([ui.md](ui.md#menus-and-the-menu-checklist)): the original never loads `PITMENU2` and never shows the glossary's toolbar button, so the glossary is unreachable and dropped with that menu; every `PITMENU` item is implemented; the advanced scope (`pit-l.bnk`) checked against the original on Tematy's three tabs, a textbook topic and Wyniki ogólne, which found and fixed two things: no Przykłady in the advanced scope, and a root's index drawn 8 px too far left in both banks. M5 slices: (1) the EXE's NE resources (menus, 154 bitmaps, the library dialogs, strings) read by both readers and in the canonical dump, done; (2) window trees of the original's screens recorded with `tools/wine/wndtree.c` and written up in [ui.md](ui.md), done (the picture pane's client size fixed by it); (3) main window: menus, toolbar bitmaps, background, clock, the student dialog, done (toolbar strip and background match the original's pixels; fonts and frames wait for slice 6); (4) the Tematy window, Zakres and the chooser, done (rules in [catalog.md](catalog.md), `pit-tool catalog` with a Python twin; the tree, tabs, title box, list and preview text match the original's pixels; scroll bars and button fonts wait for slice 6); (5) the exercise window: answer window with the formula editor, hints, picture pane, wired to the scoring, done (the editor's rules in [answers.md](answers.md#the-answer-field), `pit::AnswerField` with unit tests and `pit-tool type`; the window, its toolbar, the question, hints and picture pages and nine editor states match the original's pixels apart from glyph rasterisation; Pytanie sized to its text with Wskazówki below it; the hint pictures window ([render.md](render.md#hint-pictures)); tips on every bitmap button ([ui.md](ui.md#tips)); the three interval answers checked through the editor, as predicted ([answers.md](answers.md#the-three-interval-answers)); left for M6: Notes (MBT7) and the picture editor (MBT8) (done in M6 slice 4), help (PIT.HLP) and feeding a finished exercise into the results); (6) standard controls, done: the original has no BWCC, only standard Windows controls, which Wine draws with its own theme and colours; by the owner's choice they are the platform's Qt controls, and push-button captions and the Zakres headings use Wine's System font, bundled in `third_party/wine-fonts` ([ui.md](ui.md#standard-controls)). The program's own windows are not dialog resources but built in code, so their geometry comes from the window trees and the code. M4 (answer checking and scoring) is in [answers.md](answers.md). Process rules come from [PORTING_GUIDELINES.md](PORTING_GUIDELINES.md); this file
records the decisions, findings and milestones for this title. Evidence labels: **[data]** decoded from the
files, **[code]** traced in the EXE (with address), **[obs]** observed in the running original,
**[unconfirmed]** everything else.

## 1. Decisions

| Decision | Answer | Source |
|---|---|---|
| Target platforms | Windows, Linux, macOS (desktop only; no web, no mobile) | owner |
| Fidelity bar | **Faithful look**: same windows, layouts, fonts, colours, wording and exact behaviour (scoring, answer checking, hints, navigation). Not pixel-identical. Standard Windows controls (push buttons, scroll bars, menus, message boxes) are the platform's own Qt controls; what the program paints itself (frames, captions, bitmap buttons, pages) is reproduced; button captions use Wine's bundled System font (slice 6, decided 2026-12-22). | owner |
| Toolkit | Qt 6 Widgets (Core, Gui, Widgets, PrintSupport, Multimedia), LGPLv3, linked dynamically | owner |
| Language / build | C++20, CMake; Python 3 for reference readers and test tools | proposed, see §9 |
| Environment for the original | Debian i386 Wine 10.0 in a rootless Podman container | owner, 2026-12-21 |
| Licence of new code | GPL-3.0-or-later | owner |
| Assets | Never committed or shipped. The port reads the user's own **installed folder** at run time (no disc-image reader). | owner, guidelines rule 2 |
| Help | Parse the user's `PIT.HLP` (WinHelp 4) at run time and show it in the app | owner |
| Authoring/external tools (`notepad.exe`, `pbrush.exe`) | Analyse during RE first, then decide | owner |

## 2. What the original is

Inventory of the folder `Pitagoras 2000/` (83 files, 38 MB; git-ignored). `Pit2000.exe` MD5
`1cd07aee6ad18ec125a5043b86ac75c2`, dated 2005-05-31; the data files are dated 2000. The two `.url`
shortcuts (Komputer Świat, Nahlik Soft) suggest a 2005 magazine cover-disc edition **[unconfirmed]**.

### Programs

| File | What it is | Port |
|---|---|---|
| `Pit2000.exe` | Win16 NE, Borland Pascal 7 + OWL (window class `TurboWindow`), BWCC class names (`BorBtn`, `BorCheck`, `BorRadio`, `BorShade`, `BorDlg`) only inside the library dialog resources; the EXE neither imports nor loads BWCC.DLL, and its own windows use the standard `Button` class. Imports KERNEL, USER, GDI, MMSYSTEM, KEYBOARD, TOOLHELP, WIN87EM. Resources: 154 bitmaps (toolbar and UI pieces such as `SQRT1`, `FRAC1`, `YES_B`, `AR_UP`), 2 menus (`PITMENU`, `PITMENU2`), print dialogs, 2 icons. **[data]** | Reimplement |
| `HELP.BIN` | Win32 PE, Delphi (Borland 1983–97), uses CTL3D32. Started by the EXE as `\help.bin`. **[data]** | Reimplement the part that is used (§6, M6) |
| `HLOAD.BIN` | Win32 PE, Delphi (Borland 1983–99). Started as `hload.bin "…" hlpindex`. **[data]** | Same |
| `CTL3D32.DLL` | Microsoft redistributable | Drop |
| `PIT.HLP`, `Pit.cnt` | WinHelp 4 help file and its contents (19 topics: menu, ranges, exercises, tests, results) | Parsed at run time, shown in the app (M6) |

### Data formats (all **[data]**, checked with throwaway Python readers)

| Format | Layout | Notes |
|---|---|---|
| `*.RES` (`01 'BRF' 01`) and `*.BNK`, `CONTROL.DAT` (`'GTSYS'`) | magic (5 bytes), u16 count, then per entry: u8 name length, name, u32 offset, u32 size. **Offsets are relative to byte 5.** | Every byte of all 14 archives is accounted for. |
| Text inside archives (`*.EXF`, `PODR.DAT`, `MTREE.DAT`, `PIT.WRD`, …) | CP1250 text, **each byte XOR 0x04**. `.EXF` stores lines as u8 length + bytes; the others use CRLF lines. | Some small `.DAT` files (`BARS`, `LINK`, `SESSION`, `START`, `TESTS`, `EXT`, `GPOS`, `TREE_ID`) are plain length-prefixed records, not obfuscated. Not all decoded yet. |
| Exercise markup (`.EXF`) | TeX-like: `\begin exercise/question/text/answer/help`, `[TP]` topic, `[TL]` title, `\points N`, `\length N`, answer lines `/C/ 49`, `/W/ 3`, `\evaluate`, hint steps separated by `[NX]`, each with `\lose N` (points lost for the hint), inline math `$…$` with `\frac`, `\sqrt`, `\cdot`, `^`, `–AB–` (length/absolute-value bars), `\textcolor`, `\window`, `\begin pictures`, custom macros (`\squarefn`, `\cubeoversqr`, `\sqrbsqrt`, `\sqroversqr`). | **The core of the port.** |
| `*.WAV` in archives, `KOM_*.snf`, `sound*.SNC/SNW` | RIFF WAVE PCM: 8 bit at 8/11/22 kHz, 16 bit at 22 kHz, mono | Played as-is through Qt Multimedia |
| `tlopit*.btm`, `GPH.RES` bitmaps | 24-bit BMP (backgrounds are 722×481) | No palette handling needed |
| `Z-*.DAT` | Uncompressed AVI (raw BGR24, 115×160, 5 fps, 2–6 frames) | Decode by hand as a frame list; no codec needed |
| `PIT-SMB.TTF` | "PitagorasSymbol" font for the math, plus Courier New | Loaded from the user's folder |
| `BANK.CFG`, `PIT.CFG`, `PIT.LST`, `PIT.NAM`, `PIT.WTS`, `ZK.DAT` | Small config and state files | Layout known (formats.md); the meaning of each `PIT.CFG`/`ZK.DAT` field by toggling options in the original (M5) |

### Content structure **[data]**

Two exercise banks, chosen by `BANK.CFG` (`pit-p.bnk` now):

- **P** (`PIT-P.BNK` + `PIT-P5…P8.RES`, `PIT-PE.RES`): primary/lower-secondary levels.
- **L** (`PIT-L.BNK` + `PIT-L1…L4.RES`, `PIT-LM.RES`): upper secondary levels and the matura exam.

Each bank has a topic tree (`MTREE.DAT`, sections such as ALGEBRA and GEOMETRIA), a textbook (`PODR.DAT`,
same markup), tests (`TESTS.DAT`), links and sessions. The EXE's UI strings name these parts: choosing
a scope (school year), topics with Exercises / Textbook / Tests tabs, Examples, an answer window, the
helper (hint) window, a calculator, results (current session, overall, progress, tests), a student list
(`userlist.pit`), printing, and a picture editor (`pbrush.exe`, `notepad.exe` are launched for some
functions) **[data, from strings]**.

### Running the original **[obs]**

- Wine 11.23 on this machine runs Win16 code. Headless runs (`tools/wine/run.sh`: Xvfb, a prefix in
  `work/wine`, the data copied to the hard-coded `C:\PIT-D\`) work, and a Polish locale shows the CP1250
  text correctly.
- The program stops at start-up with "Wystąpił błąd o numerze 100" (Turbo Pascal run-time error 100).
  **Traced to a Wine bug**, not missing files: this Wine's 16-bit `int 21h` path returns with `ES = DS`,
  and Borland's `BlockRead` reads the record size through `ES` after the call. Full evidence in
  [re-notes.md](re-notes.md).
- **Runs** in a container with Debian's classic 32-bit Wine 10.0 (`tools/wine/Containerfile`, rootless
  Podman): main window, toolbar and the student-selection dialog appear. All runs of the original use
  `tools/wine/container.sh tools/wine/run.sh`.

### Ghidra

Project `work/ghidra/pitagoras.gpr` (git-ignored), analysed with the settings in
[re-notes.md](re-notes.md); start-up, archive and BMP-loading functions and the Pascal runtime's I/O
routines are named there. Bridge caveat: `close_project` leaves it stuck until Ghidra restarts.

## 3. Architecture

```
core/        C++20, no Qt. Unit-tested, used by the CLI and the app.
  vfs/       installed folder (later: ISO image); case-insensitive lookup
  formats/   BRF/GTSYS archives, XOR text, CP1250 table, BMP, raw AVI, WAV header, config files
  markup/    EXF/PODR parser into a document tree (exercise → questions → text/answer/help steps)
  math/      math layout: boxes for fractions, roots, powers, bars; measured with the font's own metrics
  answer/    answer checking (/C/, /W/, \evaluate, \length), the expression evaluator, scoring, hint penalties
  model/     banks, topic tree, scopes, tests, sessions, students and results
app/         Qt 6 Widgets front end
  (widgets)  the program's painted pieces; text buttons are native Qt buttons with System-font captions
  views/     main window, topic window, exercise windows (QMdiArea, if the original is MDI), answer,
             helper, examples, results, student list, textbook
  render/    paints the math layout with QPainter; same code drives printing (QPrinter)
  media/     WAV through QSoundEffect / QAudioSink; AVI frames as a QTimer-driven picture
tools/       Python reference readers, Wine/Xvfb harness, comparison scripts
cli/         pit-tool: dump any archive, file, exercise or layout as text or JSON; self-test
docs/        this plan, format specs, RE notes (with Ghidra addresses)
```

Rules that follow from the guidelines and this title:

- The core takes no UI decisions and never blocks; the app owns windows and timing.
- CP1250 is converted by our own 128-entry table (Qt 6's converter needs ICU for CP1250, which not
  every Qt build has).
- The math layout measures glyphs from `PIT-SMB.TTF` itself (FreeType through Qt's `QRawFont`), so line
  breaks and formula layout are the same on all three systems and in print.
- Courier New is not shipped; use it if installed, else a metric-compatible font (Liberation Mono or
  Cousine, both redistributable).
- User data (`userlist.pit`, results, window positions, settings) goes to `QStandardPaths::AppDataLocation`,
  never into the data folder. Importing an existing user's results from an original installation is a
  port addition (see §9).
- Dropped on purpose: `CTL3D32.DLL`, the installer, `C:\PIT-D\` path logic, launching `notepad.exe` and
  `pbrush.exe` (decision after analysis, see §1), the demo-version checks.

## 4. Milestones

Each one ends with a comparison against the original, not just a build.

| # | Milestone | Done when |
|---|---|---|
| M0 ✔ | **Ground work.** Repo skeleton (CMake, Qt 6, CI for the three platforms), `.gitignore` for data, Ghidra project and Wine prefix outside git, `tools/manifest.py`. Fix the start-up error 100 under Wine (file trace + Ghidra). `CLAUDE.md` pointing to the guidelines, this plan and the commands. | The original runs headless under Wine and a script takes a screenshot of its main window. |
| M1 ✔ | **Formats.** Python reference readers and C++ readers for archives, XOR text, CP1250, BMP, AVI, all small `.DAT`/`.CFG` files; canonical dumps; `pit-tool dump`. Spec in `docs/formats.md`. | Python and C++ dumps are byte-identical over the whole folder; every file and every byte is explained. |
| M2 ✔ | **Markup.** Full grammar of `.EXF` and `PODR.DAT` from all content plus the parser in the EXE (Ghidra); document tree; self-test that parses every exercise and resolves every picture and sound reference. | Zero unknown commands across all banks; parse tree dumps reviewed. |
| M3 ✔ | **Math layout and rendering.** Layout rules from the EXE's renderer (spacing, fraction bars, root signs, sizes, colours, line breaks, `\window`); Qt painter; viewer mode `pit-app --show <bank>/<exercise>`. | Selected exercises match the original's screenshots in layout (positions within a small tolerance; same line breaks). |
| M4 ✔ | **Answer checking and scoring.** Evaluator and comparison rules traced to code; points, hint penalties, grades ("Ocena … niedostateczny" etc.); session timing turned out to be test-only (M6). Table-driven tests from the original's behaviour. | Every answer rule has a test; a scripted run in the original and in the port scores the same answers identically. |
| M5 ✔ | **Main UI.** Main window, menus, toolbar bitmaps (loaded from the user's EXE), scope and topic selection, exercise windows, answer window (with the formula editor's cursor rules, then the three interval answers left open in M4), helper, examples, BWCC style. | The main screens look and behave like the original side by side (§7 checklist). |
| M6 ✔ | **Everything else.** Tests (with their timing), results and progress, student list, calculator, textbook, sounds, AVI helper animation, printing, help (`PIT.HLP` viewer), both banks. | Every menu item of `PITMENU` and `PITMENU2` is implemented or listed as dropped. |
| M7 | **Packaging and polish.** Windows installer or zip (windeployqt), macOS app bundle (macdeployqt, signing per §9), Linux AppImage and/or Flatpak; first-run folder picker; keyboard behaviour; HiDPI. | Clean installs on all three systems run with a user-supplied data folder. |

## 5. Reverse-engineering focus (Ghidra)

Start from strings, not the entry point. In order of need:

1. Start-up: which files are opened and why error 100 is raised (M0).
2. Config and state files (`PIT.CFG`, `BANK.CFG`, `PIT.LST`, `START.DAT`, `wpos.dat`, `userlist.pit`).
3. The markup parser (strings `\begin question`, `\evaluate`, `\length`, `\window`, `[NX]`).
4. The math renderer (`\frac`, `\sqrt`, `pi 3.1415926`, font selection of `PitagorasSymbol`).
5. Answer comparison, the expression evaluator and its number formatting (Turbo Pascal 6-byte `Real`
   arithmetic and `Str`/`Val` rules matter for comparing numbers).
6. Scoring, grades and results storage.
7. Window layout: MDI or not, window sizes and positions, toolbar layout.

Borland Pascal specifics: Pascal calling convention throughout, length-prefixed strings, OWL objects with
VMTs. Notes go to `docs/re-notes.md` with `segment:offset` addresses and the NE segment number.

## 6. The two Delphi helpers

`HELP.BIN` and `HLOAD.BIN` are separate 32-bit programs started by the EXE with arguments. M0 records how
they are started and what they show (their own window? the hint/helper? a help index?); M6 reimplements
that inside the Qt app. They are analysed only as far as the port needs them.

## 7. Testing

1. **Formats:** Python vs C++ canonical dumps, `cmp` over the whole folder.
2. **Self-test:** parse every exercise, lay out every formula, resolve every reference.
3. **Behaviour:** table-driven tests for answer checking and scoring, built from traced rules and
   confirmed with the original under Wine.
4. **Screens:** a list of named screens; the original under Wine/Xvfb vs the port under Xvfb
   (`QT_QPA_PLATFORM=offscreen` or xcb). Under the faithful-look bar the comparison is of layout (element
   positions, line breaks, text), with a pixel-difference report for review; not a pixel-identical gate.
5. **Platforms:** CI builds and runs 1–3 on Windows, Linux and macOS; screen tests on Linux.

Screenshots, extracted data and the Ghidra database are never committed.

## 8. Risks

| Risk | Mitigation |
|---|---|
| The answer evaluator has subtle rules (number formats, tolerance, Pascal `Real` rounding, Polish decimal comma). Wrong rules mark correct answers wrong. | Trace in Ghidra first; one test per rule; scripted comparison against the original (M4). |
| Math layout is the largest unknown: the original's renderer may have many special cases. | Collect every construct used in the content (M2) before writing layout; implement only those. |
| The host's Wine cannot run the original (error 100, a Wine bug in 16-bit `int 21h`). | Solved: 32-bit Wine 10.0 in a Podman container. If a dispute needs a second oracle, Windows 3.1/9x in QEMU with the owner's own licence. Never patch the EXE. |
| The folder is an installed copy; files the program created or deleted after installation may be missing, and other editions may differ. | Manifest with hashes; learn from the EXE which files it creates; the port creates its own state files. |
| Standard controls look like the platform's, not like Windows 9x. | Accepted by the owner (slice 6); the program's painted parts and the System font stay faithful. |
| Qt LGPLv3 obligations (dynamic linking, notices; macOS bundle). | Link dynamically; ship licence texts. |

## 9. Open questions for the owner

Answered on 2026-12-21: data source (installed folder), licence (GPL-3.0-or-later), help (parse `PIT.HLP`),
authoring tools (analyse first). Still open:

1. **Language and build:** C++20 + CMake + Python tools as proposed?
2. **Port additions:** which conveniences, if any (e.g. import of results from an original install,
   resizable windows, keyboard shortcuts)? All off by default under the faithful-look bar.
3. **UI language:** Polish only, or translatable UI strings (the exercise content stays Polish)?
4. **Releases:** answered 2026-12-23: binary releases on GitHub, rebuilt on every push (`continuous`) and for tags; no Apple developer account, so macOS packages are signed ad hoc only.
5. **Minimum platform versions** (e.g. Windows 10+, macOS 13+, current LTS distributions).
