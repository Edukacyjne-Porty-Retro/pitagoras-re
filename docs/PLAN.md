# Pitagoras 2000 port: plan and status

What was decided, what the original is, how the port is built and what is left. The rules of the
original are in the other documents of this folder; the process rules are in
[PORTING_GUIDELINES.md](PORTING_GUIDELINES.md).

Evidence labels, used in every document: **[data]** decoded from the files, **[code]** traced in the
EXE (with address), **[obs]** observed in the running original, **[unconfirmed]** everything else.
Files named under `work/` (screenshots, traces, window trees) are local and never committed.

## Status (2026-12-28)

Everything the original can reach works in the port
([the menu checklist](ui.md#menus-and-the-menu-checklist)), checked against every command, message table
and text of the EXE ([what is left out](ui.md#what-the-original-has-and-the-port-does-not)). Milestones M0 to M6 are done. Of M7 (packaging and polish) these are left:

- The packages are unchecked on Windows, macOS and a clean Linux
  ([packaging.md](packaging.md#what-was-checked)).
- No version has been tagged.

Known gaps in the comparison with the original:

- The Pomocnik's animation and the printed results page were never seen in the original: Wine draws
  the first blank and crashes on the second. The port follows the code.
- The points marked **[unconfirmed]** in the other documents.

## 1. Decisions

| Decision | Answer | Source |
|---|---|---|
| Target platforms | Windows, Linux, macOS (desktop only; no web, no mobile) | owner |
| Fidelity bar | **Faithful look**: same windows, layouts, fonts, colours, wording and exact behaviour (scoring, answer checking, hints, navigation). Not pixel-identical. Standard Windows controls (push buttons, scroll bars, menus, message boxes) are the platform's own Qt controls; what the program paints itself (frames, captions, bitmap buttons, pages) is reproduced; button captions use Wine's bundled System font (decided 2026-12-22). | owner |
| README screenshots | The two pictures of the port in `docs/images/` are committed, an exception to the rule against screenshots showing the original's art; no others | owner, 2026-12-28 |
| Toolkit | Qt 6 Widgets (Core, Gui, Widgets, PrintSupport, Multimedia), LGPLv3, linked dynamically | owner |
| Language / build | C++20, CMake; Python 3 for reference readers and test tools | proposed, in use |
| Environment for the original | Debian i386 Wine 10.0 in a rootless Podman container | owner, 2026-12-21 |
| Licence of new code | GPL-3.0-or-later | owner |
| Assets | Never committed or shipped. The port reads the user's own **installed folder** at run time (no disc-image reader). | owner, guidelines rule 2 |
| Help | Parse the user's `PIT.HLP` (WinHelp 4) at run time and show it in the app | owner |
| `notepad.exe`, `calc.exe`, `pbrush.exe` | The port starts the platform's text editor, calculator and paint program ([tools.md](tools.md)) | owner, 2026-12-22 |
| Conveniences the original lacks | Tematy follows the main window's height, mouse wheel, settings kept between runs, Escape and Tab in dialogs ([ui.md](ui.md)) | owner, 2026-12-23 |
| Releases | Binary packages on GitHub, rebuilt on every push and for version tags; the newest automatic build is marked Latest, named by its commit, published only after all tests pass, and replaces the previous one; no Apple developer account, so macOS packages are signed ad hoc only | owner, 2026-12-28 |

## 2. What the original is

Inventory of the folder `Pitagoras 2000/` (83 files, 38 MB; git-ignored). `Pit2000.exe` MD5
`1cd07aee6ad18ec125a5043b86ac75c2`, dated 2005-05-31; the data files are dated 2000. The two `.url`
shortcuts (Komputer Świat, Nahlik Soft) suggest a 2005 magazine cover-disc edition **[unconfirmed]**.

### Programs

| File | What it is | Port |
|---|---|---|
| `Pit2000.exe` | Win16 NE, Borland Pascal 7 + OWL (window class `TurboWindow`), BWCC class names (`BorBtn`, `BorCheck`, `BorRadio`, `BorShade`, `BorDlg`) only inside the library dialog resources; the EXE neither imports nor loads BWCC.DLL, and its own windows use the standard `Button` class. Imports KERNEL, USER, GDI, MMSYSTEM, KEYBOARD, TOOLHELP, WIN87EM. Resources: 154 bitmaps (toolbar and UI pieces such as `SQRT1`, `FRAC1`, `YES_B`, `AR_UP`), 2 menus (`PITMENU`, `PITMENU2`), print dialogs, 2 icons. **[data]** | Reimplement |
| `HELP.BIN` | Win32 PE, Delphi (Borland 1983–97), uses CTL3D32. Started by the EXE as `\help.bin`. **[data]** | The Pomocnik, reimplemented ([media.md](media.md)) |
| `HLOAD.BIN` | Win32 PE, Delphi (Borland 1983–99). Started as `hload.bin "…" hlpindex`. **[data]** | The help launcher, replaced by the port's help window ([help.md](help.md)) |
| `CTL3D32.DLL` | Microsoft redistributable | Drop |
| `PIT.HLP`, `Pit.cnt` | WinHelp 4 help file (21 topics) and its contents | Parsed at run time, shown in the app |

### Data formats

Archives of short-string records, exercise markup, CP1250 text, BMP, WAV and uncompressed AVI, all
read from the user's folder: [formats.md](formats.md). The exercise markup, the core of the port, is
in [markup.md](markup.md).

### Content structure **[data]**

Two exercise banks, chosen by `BANK.CFG` ([catalog.md](catalog.md#zakres)):

- **P** (`PIT-P.BNK` + `PIT-P5…P8.RES`, `PIT-PE.RES`): primary/lower-secondary levels.
- **L** (`PIT-L.BNK` + `PIT-L1…L4.RES`, `PIT-LM.RES`): upper secondary levels and the matura exam.

Each bank has a topic tree (`MTREE.DAT`, sections such as ALGEBRA and GEOMETRIA), a textbook (`PODR.DAT`,
same markup), tests (`TESTS.DAT`), links and sessions.

### Running the original

The original runs headless in a container with Debian's 32-bit Wine 10.0 (`tools/wine/container.sh
tools/wine/run.sh`), whose 16-bit USER is patched for two Wine bugs. Under the host's Wine 11.23 it
stops at start-up with error 100, another Wine bug. The evidence, and how to drive the program to a
page, are in [re-notes.md](re-notes.md).

## 3. Architecture

```
core/     C++20, no Qt: archives and file formats, markup, maths layout and pictures (as drawing
          operations), answer checking and scoring, catalog, results, tests, help file
cli/      pit-tool: dumps, self-test and checks; links only the core
app/      Qt 6 Widgets front end: the windows, painting of the drawing operations, sound, printing
tests/    unit tests of the core (CTest)
tools/    Python twins of the readers, comparison scripts, the Wine harness
docs/     this plan, the rules of the original, reverse-engineering notes
```

- The core takes no UI decisions and never blocks; the app owns windows and timing.
- CP1250 is converted by the core's own table (Qt 6's converter needs ICU, which not every Qt build
  has).
- The original's fonts are used as [render.md](render.md#fonts) says; `PIT-SMB.TTF` comes from the
  user's folder.
- User data goes to `QStandardPaths::AppDataLocation` and the settings, never into the data folder.
- Dropped on purpose: `CTL3D32.DLL`, the installer, the hard-coded `C:\PIT-D\` paths, the menu
  `PITMENU2` with the glossary, and the two hidden command-line switches
  ([ui.md](ui.md#menus-and-the-menu-checklist)).

## 4. Milestones

| # | Milestone | Done when |
|---|---|---|
| M0 ✔ | Ground work: repository, CI, the original running under Wine | A script takes a screenshot of the original's main window. |
| M1 ✔ | Formats | Python and C++ dumps are byte-identical over the whole folder. |
| M2 ✔ | Markup | No unknown commands across all banks. |
| M3 ✔ | Maths layout and rendering | Selected pages match the original's layout. |
| M4 ✔ | Answer checking and scoring | A scripted run scores the same in the original and the port. |
| M5 ✔ | Main windows | The main screens match the original side by side. |
| M6 ✔ | Results, tests, textbook, tools, media, help, printing | Every menu item is implemented or listed as dropped. |
| M7 | Packaging and polish: packages, first-run folder picker, keyboard, HiDPI | Clean installs on all three systems run with a user-supplied data folder. |

## 5. Testing

1. **Formats and markup:** Python and C++ dumps compared over the whole folder, on made-up student
   files and on damaged copies.
2. **Self-test:** every exercise parsed and every reference resolved, apart from the original's
   [known defects](markup.md#defects-of-the-original).
3. **Behaviour:** unit tests for answers, scoring, results and tests, built from the traced rules and
   confirmed with the original under Wine.
4. **Screens:** the port's `--screen` and `--show` pictures compared by hand with screenshots, window
   trees and traces of the original.

`tools/check.sh` runs 1 to 3. CI builds on the three systems and runs the unit tests; the other layers
need the original's files, so they run only locally.

## 6. Risks

| Risk | Mitigation |
|---|---|
| Wrong answer rules would mark correct answers wrong. | Rules traced in the code, one test per rule, scripted runs compared with the original ([answers.md](answers.md)). |
| Other editions of the program may have different files. | `docs/manifest.tsv` lists the names, sizes and hashes of the one the port was made from. |
| Wine is the only oracle and has bugs of its own. | The code decides; the port never copies a Wine bug. A real 32-bit Windows would settle the open points. |
| Qt's LGPLv3 obligations. | Linked dynamically; the licences ship with the packages. |

## 7. Open questions for the owner

1. **Import of results** from an original installation: wanted?
2. **UI language:** Polish only, or translatable UI strings (the exercises stay Polish)?
3. **Minimum platform versions:** the packages now need Windows 10, macOS 12 and glibc 2.35, which
   follow from Qt 6.8 and the build machines. Is that right?
