# Screens and windows

The windows of Pitagoras 2000 screen by screen, and what the port does differently.
The program's own windows are not dialog resources ([formats.md](formats.md#executables)); its code
places them itself, so the numbers come from the running original. Evidence
labels as in [PLAN.md](PLAN.md); everything here is **[obs]** unless marked otherwise.

## Recording a screen

`tools/wine/wndtree.c` is a small Win32 program that walks every window on the desktop and prints
its class, text, id, styles and outer and client rectangles in screen coordinates. Wine runs 16- and
32-bit programs under one window manager, so it sees the original's windows. Build it once with the
host's MinGW; the `tree FILE` step of `tools/wine/run.sh` then records the screen at that point:

```bash
i686-w64-mingw32-gcc -O2 -s -o work/wndtree.exe tools/wine/wndtree.c
```

```bash
python3 -I tools/wndtree.py work/m5/s4-exercise.txt
```

The second command prints the tree with each window's rectangle relative to its parent's client
area (`x,y wxh`), plus `client dx,dy wxh` where the client area differs from the outer rectangle.
The recordings below come from a 1024 × 768 display with the user's own Arial (`PIT_FONTS`); they
stay in `work/`.

## Window anatomy

Window styles are hexadecimal Win16 styles.

- **Top-level windows** (student choice, Zakres, chooser, exercise): a caption bar and a 3-pixel
  frame (client offset 3,29). The exercise window is resizable: its frame is 4 pixels (client offset
  4,30).
- **Inner windows** ("Pytanie", "Wskazówki", "Obrazki", Tematy): child windows with style 54840000
  (border and thick frame), so the client starts 4 pixels in on every side. "Odpowiedź" has style
  54800000 and its client starts 3 pixels in. Their
  caption is not a Windows caption but a child window of the same title at −1,−1 in the client,
  one pixel wider than the client and 20 high. At its right end a 21 × 20 close button sits at
  (caption width − 22), 0. The caption covers the top 19 pixels of the client, so content starts
  below that (the picture pane draws from *y* = 30).
- **Bitmap buttons** (toolbars, the answer window's keys): child windows with style 50800000 (a
  1-pixel border), so the bitmap area is the button less 2 pixels.
- **Text buttons** (OK, Anuluj, Pomoc, Usuń, Wskazówka) are of the standard class `Button`
  ([standard controls](#standard-controls)).

## The first screen

The main window "Pitagoras" is at 25,25, 974 × 718 (client offset 4,49 below the menu: 966 × 665).
It is not maximised: it is at 25,25, the screen's size less 50 in each direction **[code 1000:51d8]**;
`wpos.dat` holds only the exercise window's place ([media.md](media.md#standardowe-ustawienia-okien-and-wposdat)).

| Child (relative to the main client) | Rectangle | What |
|---|---|---|
| toolbar buttons | *x*,2 46 × 46 at *x* = 10, 57, 104, 151, 198, 245, 292, 339, 386, 433 (the last at *y* 1) | Zakres, Zadania, Sesja, Postępy, Testy, Drukuj, Notes, Kalkulat., Wyjście, Pomoc (order by *x*, matched with the screenshot) |
| sound toggle | 496,10 40 × 32 | the speaker bitmap |
| clock | 560,19 70 × 15 | `HH:MM:SS` |
| background | 0,49 966 × 665 | holds the Tematy window; the `tlopit*.btm` picture. After a chooser has been opened it is 1024 × 696 |

Pixels of the strip **[obs]** (the port's `--screen main` matches all 966 × 49 pixels apart from
the clock's digits):

- The strip is the button face (192,192,192) with a white line along the top row and the left
  column of the client area.
- Each button shows one EXE bitmap unchanged: Zakres `D1733`, Zadania `D1711`, Sesja `D1717`,
  Postępy `D1730`, Testy `D1734`, Drukuj `D1732`, Notes `D1716`, Kalkulat. `D1731`, Wyjście `D1714`,
  Pomoc `D1713`, all matched pixel for pixel; the sound toggle shows `SND1` while sound is on. The
  `D37xx` twins (same pictures, other faces) are taken as the pressed state **[unconfirmed]**.
- The clock is black, aliased Arial 13 px, digits 10 px high from 3 px below the window's top and
  2 px from its left.

The background (1050:0090) **[code 1050:0090, 1050:0385, 10a0:2332]**:

- The program lists `\*.btm` in its folder and picks one of the names at random; with none it shows
  the box "Brak plików *.btm" and paints the background with a plain brush (RGB 101,145,190
  **[unconfirmed]**, read from the `CreateSolidBrush` argument 0x00BE9165).
- The picture is drawn with `StretchBlt` to the window's width and its height less 49, so
  722 × 481 becomes 966 × 616 at 0,0 of the background window. The original's pixels match a
  nearest-neighbour stretch that samples the source at pixel centres (all but 38 of 188 496 pixels in
  the right part of the screen, which the dialogs leave visible).
- The menu item Tło (525) switches the picture off and on.
- The port's main window starts with the original's 966 × 665 client area and can be resized down to
  640 × 632; the picture is stretched again by the same rule, and Tematy follows the height
  ([below](#after-choosing-a-student)).

Two more 46 × 46 buttons exist but are hidden (at 181 and 290): alternatives for the Testy and Notes
places **[unconfirmed]**.

**Wybór ucznia** (modal, top level) at 352,264, 320 × 240, client 314 × 208:

| Control | Rectangle | Notes |
|---|---|---|
| combo box (id 555) | 30,57 255 × 94 | always-open list: edit 3,3 249 × 18 inside a sunken frame drawn over 0,0 256 × 23; list 0,23 255 × 68 |
| OK (699), Usuń (701), Pomoc (702) | 27 / 117 / 207, 170, 80 × 26 | |

The prompt "Wybierz ucznia z listy lub dopisz nowego:" is painted, not a control. The student already
chosen is in the field and selected in the list. OK without a name gives "Musisz podać imię." (no
caption; the port's has the dialog's). Usuń takes the selected student, or the first, and asks "Czy
chcesz bezpowrotnie usunąć ucznia *name* wraz z zapisem uzyskanych wyników?" (Pytanie, Tak and Nie);
then the first student left is selected, or the field is empty **[code 1028:10f5, 1028:1be1; obs:
work/cmp/e1–e4, h1–h3]**. OK after that: [results.md](results.md#students).

## Keyboard

The original has no accelerator table **[data: no RT_ACCELERATOR resource]** and its windows are
plain OWL windows built in code, not dialogs, so Windows' dialog keys do not apply: in every window
of the program Escape closes nothing, Tab does not move the focus and Return does not press a
button **[obs: work/m7k/k2-*.png, the student dialog with the caret in its field; the chooser and
the results windows in [re-notes.md](re-notes.md#wine-driving-the-original-to-a-page-obs) and
[results.md](results.md)]**. Each window class has its own `WM_KEYDOWN` handler in its message table
(found by scanning the data segment for OWL DMTs; [re-notes.md](re-notes.md)):

| Window | Keys **[code]** |
|---|---|
| every window, by default (`Window_KeyDown` 10a8:012b) | F1-F10 go to the parent window, other keys to the default handling |
| main window (`Main_KeyDown` 1000:493c) | F1 the empty help topic (nothing opens); F2 Wyniki ogólne, F3 Bieżąca sesja, F4 Postępy w nauce, F5 Notatnik, F6 Zakres, F7 Wybór ucznia, F8 clicks the sound toggle, F9 O programie; each runs the same code as its menu command **[obs: work/m7k/h-F2…F8.png, g-bg.png]** |
| Tematy's lists (`TematyList_KeyDown` 1060:3b0a) | F1 the tab's topic; F2-F10 to the Tematy window, which drops them, so the function keys work only when the main window itself has the focus (a click on the background) **[obs: m-2.png]**; Return opens the item (a double-click); other keys are the list's own |
| the chooser's list (`ChooserList_KeyDown` 1020:0099) | Return is OK (message 0x52c to the chooser) |
| the answer field (1070:47e8) | arrows, Delete, Return (check), F1: [answers.md](answers.md#keys) |
| the textbook (`HelpWindow_KeyDown` 1030:29e5) | Up, Down, Page Up, Page Down, F1: [textbook.md](textbook.md) |
| Zakres, Wybór ucznia, the chooser, O programie, the exercise window, the results and test windows | F1 only (their help topics, [help.md](help.md)) |

Two more handlers belong to windows nothing in Pitagoras 2000 opens: a "Source Language" list
(`LanguageDialog_Init` 1028:71e7, command 105, not in `PITMENU`; Up and Down wrap, Home, End, Space
ticks, Return confirms) and a text window with a Wyjście button whose arrows and Page keys scroll
(`TextWindow_Init` 1028:4738, message 0x423, which nothing sends) **[code]**. The menus' `&` letters
work as in any Windows menu (Alt and the letter).

The port: `ui::installOriginalKeys` (app/widgets.cpp) filters the keys of every window marked with
`ui::useOriginalKeys` (the program's own windows; message boxes, the platform's dialogs and the
help window keep their keys): Escape and Tab are dropped outside the dialogs, and Return reaches
only the widgets marked with `ui::takesReturn` (the answer field, Tematy's list) or `ui::onReturn` (the chooser's
list, which accepts). The main window takes F2-F9 (`MainWindow::keyPressEvent`), its background
takes the focus on a click, and Tematy's list swallows F2-F10. `--key KEY` with `--screen` presses
keys in the first modal window that opens (printing whether it closed) or in the main window;
checked: F2-F8 open the same windows as the original, Return leaves Sesja, Wyniki ogólne, Postępy,
Wybór ucznia, Zakres and Wyniki testów open, the chooser accepts on Return, Return in the answer
field checks.

A port addition, by the owner's choice (2026-12-23): in the dialogs (Wybór ucznia, Zakres, the
chooser, the results and test results windows, O programie)

- Escape closes the window as its title bar's close button does: Anuluj where there is one, and in
  Zakres and Wybór ucznia nothing is changed;
- Tab and Shift+Tab move the focus, also to the bitmap buttons of Zakres and Postępy
  (`BitmapButton::setTabStop`), which then show a dotted frame, and Space presses the focused button;
- Return still does what the original's does.

Reaching the student list with Tab keeps the name typed; its arrow keys then pick a student. The main
window, the exercise window and the textbook ignore Escape and Tab as before, so that Escape does not
end an exercise. Checked with real key presses under X11.

## HiDPI

The original is a Win16 program that draws in screen pixels; on a scaled Windows display the
system stretches it. The port draws in Qt's logical pixels, which are the original's pixels, and
lets Qt scale them, with the screen's scale factor rounded **down** to a whole number
(`Qt::HighDpiScaleFactorRoundingPolicy::RoundPreferFloor`, set in app/main.cpp): 1.25 and 1.5 give
1, 1.75 to 2.9 give 2, 3 gives 3. So every pixel of a bitmap, a frame line or the System font
becomes a whole square of screen pixels with no blur or uneven columns, and the windows (the main
one starts with a 966 × 665 client area) still fit the screen, which rounding up would break on a
1920 × 1080 display at 150 %. The price is a smaller window there than other programs have; the
environment variable `QT_SCALE_FACTOR_ROUNDING_POLICY=PassThrough` (or `Round`) asks Qt for the
exact (or nearest) factor instead. Outline fonts are drawn at the scaled size, still without
antialiasing on the pages (as the original).

Checked on the offscreen platform (logical DPI 120, 144, 168, 192 on a 96 base, and
`QT_SCALE_FACTOR` 1.5 and 2; before the exercise window took its height from the screen): the
exercise window comes out 631 × 569 at 1.25 and 1.5 and
1262 × 1138 at 1.75 and 2; at 2 the main window, the Tematy tree, the exercise window, Wyniki
ogólne and the chooser are the 1× pictures with each pixel doubled and sharp text, while the
pass-through 1.5 shows bitmaps with uneven doubled columns. Not checked on a real scaled display
of Windows, macOS or Linux.

## The data folder

A port addition: the port ships none of the original's files, so it needs the user's installed
copy ([PLAN.md](PLAN.md#1-decisions)). `app/datafolder.cpp`:

- `--data FOLDER` is used as given.
- Without it, the folder saved in the settings (`dataFolder`) is used when it still holds
  `Pit2000.exe`, `CONTROL.DAT`, `GPH.RES` and a bank (`PIT-P.BNK` or `PIT-L.BNK`), names compared
  without case.
- Otherwise (the first run, or the folder moved or lost its files) the platform's folder dialog
  "Wskaż folder programu Pitagoras 2000" opens, in the saved folder when it still exists, else in
  the home folder. A folder without those files gives a warning naming the missing ones, with
  Retry (choose again) and Cancel (quit). A good choice is saved; giving up quits without
  changing the setting.
- The port never writes into that folder; its own state stays in its settings and data folders.

`--screen` runs accept the dialog at once, so it takes the folder it starts in (checked with a
scratch `XDG_CONFIG_HOME`: first run, second run without the dialog, `--data` over the saved
folder, a lost folder asking again).

## Standard controls

The EXE uses no BWCC: it neither imports nor loads BWCC.DLL, and the `BorBtn`, `BorDlg`, … class names
occur only in the library dialog resources **[data]**. Its own windows use the standard controls
(`Button`, `ListBox`, scroll bars, menus, `MessageBox`), so on a real system they look like the
system's. Wine draws them with its own look: by default its "Light" theme (flat scroll bars with
chevron arrows), and even with the theme off (`PIT_WINE_THEME=classic`, `tools/wine/setup.sh`) its
own colours for buttons (bevel 255, 227 at the top left, 166, 106 at the bottom right, fill 245)
**[obs: work/m6s]**, which no Windows 9x scheme used.

By the owner's decision the port shows the platform's own Qt controls for these, and keeps faithful
only what the program paints itself. A push button gets no font from the program, so Win16 draws its
caption in the System font **[unconfirmed: no WM_SETFONT to buttons was looked for]**; Linux and
macOS have none, so the port bundles Wine's free System font for code page 1250
(`third_party/wine-fonts/vgasyse.fon`, 16 pixels, average width 7, LGPL-2.1-or-later, with its source)
and draws its glyph bitmaps itself (`app/systemfont.cpp`). The Zakres headings are drawn in it too.
The container's Debian Wine lacks Wine's fonts, so the captures show a fontconfig substitute there.

## Kept between runs

The original starts every run with the same main window, the sound on and the Pomocnik shown
([media.md](media.md)). The port keeps these in its settings, beside the scope and the data folder
(`MainWindow::keepSettings`): the main window's place when it closes, the others when they change.

| Setting | What |
|---|---|
| `mainWindow` | the main window's place and size, also maximised; Opcje → Standardowe ustawienia okien returns it to 25,25 and 966 × 665 |
| `background` | whether Opcje → Tło shows the picture; which picture stays random, as in the original |
| `sound` | Dźwięk; when off, the Pomocnik does not speak its greeting either |
| `pomocnik` | whether the Pomocnik is shown |
| `student` | the student chosen last, offered in Wybór ucznia while the list has that name; otherwise the name in `PIT.NAM` |

`--screen` runs neither read nor save them, unless `--keep-settings` is given.

## After choosing a student

**Tematy** (inner window in the background) at 5,10, 510 × 568 (client 502 × 560); after a
chooser has been opened it sits at 9,14. Its height is the main window's client height (toolbar
included) less 97: 568 in 665, 800 in 897 **[obs: work/m7t/a.tree]**. The list takes all of the
difference (392 high in the table, 624 in 897), and the panel and the buttons below it move down. The
original sets this at start-up only; resizing the main window later leaves the height **[obs:
work/m7t/b.tree, c.tree]**. The port follows every resize, never below 568, and keeps the selected
topic in view.

| Child (relative to the Tematy client) | Rectangle |
|---|---|
| caption "Tematy" | −1,−1 507 × 20 |
| tabs Zadania, Podręcznik, Testy | 2 / 127 / 252, 22, 122 × 24 |
| topic list (list box 200, owner-drawn tree, with a scroll bar: client 473 wide) | 5,54 490 × 392 |
| the other tabs' lists (198, 196) | same place, hidden |
| progress panel | 2,448 495 × 66; bars "Rozwiązane" 10,30 and "Wynik" 160,30, each 102 × 20 |
| Przykłady (bitmap button) | 5,522 124 × 27 |
| Pomoc | 363,522 124 × 27 |

Painted details **[obs]**, in client coordinates:

- Frame 4 pixels, rings from the outside 227, 255, 255, 245 top-left and 106, 166, 255, 245
  bottom-right; the caption is (50,150,250) over client rows 0–16, then a navy row and a black row.
- The tabs are the bitmaps `ZAD1`, `POD1`, `TST1` (122 × 25, the window shows the top 24 rows)
  and their pressed forms; the page edge is black at y 45 and x 2 and white at y 46 and x 3. Along
  the top, the black line runs only from x 373 to 492 (the tabs draw their own), and the white one
  leaves out the open tab's 124 pixels.
- Topic tree drawn as in [catalog.md](catalog.md#the-topic-tree); row 22, list font aliased Arial 13.
- Progress panel: a 120 line at y 447 from x 3, then a 158 rectangle 2,448 495 × 66 with a white
  line inside at the top and left and a 120 line at the bottom (y 512) and right (x 495); the titles
  "Rozwiązane" and "Wynik" in red; bars sunken (120 / white) with `0 %` centred.
- *Przykłady* is `EXAMPLE1` with a 158 border. It is shown only in the basic scope: at start-up and
  after Zakres's OK the main window gets message 0x9e6 with the scope − 2 as wParam, and its
  handler (1000:02ff) shows the button for a non-zero value and hides it for 0, so the advanced
  scope has no Przykłady on any tab **[code 1000:4cd1, 1010:0970; obs: work/m6s/a1.png, a2.png]**.
  The Testy tab never has it.

**Pomocnik**, the helper with the animation, is a separate program (`HELP.BIN`, Delphi: class
`TForm1`, a `TAnimate` inside) at 835,30, 149 × 197. Its rules are in [media.md](media.md#the-pomocnik).

## Menus and the menu checklist

The EXE has two menu resources, `PITMENU` and `PITMENU2` **[data]**. The main window loads
`PitMenu` (the only menu name among its strings, LoadMenu at 1000:54dd in its constructor
1000:51d8); nothing names `PITMENU2`, so that menu never appears **[code]**. It looks like the menu
of another edition ("Pitagoras+" under Pomoc, "Imię użytkownika" under Opcje, "Ogólnie" for Wyniki
ogólne).

Each `PITMENU` item and what the port does with it (the port's command ids are the same):

| Item | Id | Port | Rules |
|---|---|---|---|
| Plik → Zakres | 301 | done | [catalog.md](catalog.md#zakres) |
| Plik → Wyjście | 302 | done, with the exit summary | [results.md](results.md#windows) |
| Wyniki → Bieżąca sesja | 303 | done | [results.md](results.md#windows) |
| Wyniki → Wyniki ogólne | 304 | done | [results.md](results.md#windows) |
| Wyniki → Postępy w nauce | 311 | done | [results.md](results.md#windows) |
| Wyniki → Wyniki testów | 912 | done, turns Tematy to Testy | [tests.md](tests.md) |
| Wyniki → Drukuj wyniki... | 370 | done, through the platform's print dialog | [results.md](results.md#drukuj-wyniki) |
| Narzędzia → Notatnik | 305 | the platform's text editor | [tools.md](tools.md) |
| Narzędzia → Kalkulator | 306 | the platform's calculator | [tools.md](tools.md) |
| Opcje → Wybór ucznia | 310 | done | [results.md](results.md#students) |
| Opcje → Standardowe ustawienia okien | 515 | done | [media.md](media.md) |
| Opcje → Pomocnik | 520 | done (checked item) | [media.md](media.md#the-pomocnik) |
| Opcje → Dźwięk | 521 | done (checked item) | [media.md](media.md) |
| Opcje → Tło | 525 | done (checked item) | [this file](#the-first-screen) |
| Pomoc → Pitagoras | 307 | done, Pit.cnt's contents | [help.md](help.md) |
| Pomoc → O programie... | 308 | done | [O programie](#o-programie) |

`PITMENU2` adds only Narzędzia → Słownik (401), and it renames three items; all of them are
**dropped**, since the original never shows that menu:

- 401 is still in the main window's DMT (`Cmd_Glossary` 1000:177f), which sends message 0x422 to
  the main window. 0x422 opens the glossary window (1000:48a5 → 1028:6142: 630 × 460, centred,
  caption = `PIT.WRD` record 0x43, a word list at the right, a text page, a picture, OK). 0x422 is
  also the id of a toolbar button the constructor creates hidden (child style without
  `WS_VISIBLE`) and never shows: the toolbar's ten buttons are placed from the table at DS:04dd,
  which leaves it out. So `DICT.DAT` is unreachable in Pitagoras 2000 **[code; obs: the toolbar
  shows ten buttons, none of them Słownik]**. The port reads `DICT.DAT` (markup and self-test) but
  has no glossary window.
- The start-up code (`App_Startup` 1000:60e0) also reads two command-line arguments: a second
  argument `182021` clears DS:4154, which narrows Tematy to 340 and hides Przykłady for good, and a
  first argument `120281` sets DS:422f and DS:3a88 = 250 **[code]**. No installed file holds
  either number besides the EXE **[data]**; what would run the program with them (a demo, a
  launcher) is **[unconfirmed]**. The port has no such switches.

## What the original has and the port does not

A check of everything the EXE contains against the port **[code, data; obs: work/cmp]**: every menu
command, every entry of the windows' message tables (DMTs), every text in the data segment and every
bitmap. What is left out, and why:

| Item | Why |
|---|---|
| glossary, `PITMENU2`, start-up arguments (above); commands 103, 104, 105, 107 and message 0x423 | no menu, button or key reaches them |
| teacher mode (DS:422f): "Nazwa pliku:", "podpunkt w zadaniu:", "ODP:", the button that fills in the answer | only the argument `120281` turns it on |
| printing a textbook page ("Pitagoras Podręcznik") | its code starts with a jump over the rest (1030:3611) |
| right-button handlers of the main window, the text pages and O programie | empty, or a jump over the rest (1000:2175, 1030:44f4, 1028:03a2) |
| "Pitagoras Demo" | a flag of a demo edition (DS:1c9c), 0 in this one |
| the spoken commentaries (`.play`) | switched off in the original ([media.md](media.md)) |
| the EXE's own print, abort and printer dialogs | the platform's print dialog instead |
| bitmaps `ARROW1`, `BRICK`, `CAM*`, `CYANB`, `GCA`, `INFL`, `LOGO`, `MBACK`, `PAR_B`, `SPEAKER*`, `WTR3`, `WTRB`, `AR*`, `MBT11*`, `RES*` | no reference to them, or only from the unreachable windows |

## Windows described elsewhere

- The exit summary, Wyniki ogólne, Bieżąca sesja and Postępy w nauce: [results.md](results.md#windows).
  On the toolbar Zadania opens Wyniki ogólne **[obs]**.
- The Testy tab, the test window, Wyniki testu and Wyniki testów (also the toolbar's Testy):
  [tests.md](tests.md).
- The textbook window, "Lista przykładów" and the exercise window in example mode:
  [textbook.md](textbook.md).

## O programie

Pomoc → O programie... (308) runs `Cmd_About` 1000:243d **[code]**. It creates the window with
`About_Init` 1028:054a and shows it modeless:

- Caption "O programie". The client area is `n_about.bmp` from `GPH.RES` (365 × 400, 24 bpp), which
  holds all the text (title, version 5.01, authors, copyright, address).
- The window is centred for a size of 404 × 460, then resized to the picture + 6 by the picture + 24,
  so it ends up off centre **[code; obs: Wine places it at 310,154, 371 × 424]**. Under Wine the
  caption is taller than 24 − 3, so the bottom 8 pixels of the picture are cut off
  **[obs: work/m6h/o1.png, client 365 × 392]**. The port makes the client area exactly the picture.
- One button, OK (id 150), at 25, 346, 82 × 30 **[obs: work/m6h/o1.tree]**. That is the code's
  y = window height − 78.
- F1 opens the help topic `CharProg` (`About_KeyDown` 1028:03d4) **[code]**.
- `--screen about` draws it.

## Zakres

Top level at 100,100, 370 × 350 (client 364 × 318): a picture of the two scopes 80,10 180 × 60
("Zakres podstawowy" / "Zakres zaawansowany"), five check boxes 18 × 18 at 38, 100 + 30*k*
(*k* = 0 … 4; the class names beside them are painted), OK (201) 140,286 and Pomoc (203) 245,286,
both 90 × 26.

Painted details **[obs; the port's boxes, rows and frame match the original's pixels]**: an etched
panel 9,59 344 × 206; bold headings "Nowy system" (x 67) and "Stary system" (x 228) with their
capitals' top at 78 and a black line under them at y 93 from x 65 to 299; the class names in Arial
13 at x 66 and 206, capitals' top at 105 + 30*k*. The boxes are bitmaps: `D3301` ticked, `D1301`
clear [unconfirmed for the clear one]; the picture is `ZKR1` or `ZKR2`. The bold headings and the
button captions of the original are wider than bold Arial: the port draws both in the System font
([standard controls](#standard-controls)), which matches the headings' place but not Wine's substitute.

## The chooser ("Lista zadań")

Top level at 464,210, 530 × 352 (client 524 × 320). It is not modal **[obs: work/iss, work/cmp; also
the help topic `ZakZad`]**:

- While it is open, a double click on another topic in Tematy, or Przykłady, refills the same window.
- OK hides it and opens the exercise. When the exercise or example closes, however it ends, the
  chooser is back at the same row, with a new preview and the new "Poprzedni wynik".
- A topic opened while an exercise is open gets a chooser of its own, so several exercises can be
  open, each with its chooser waiting hidden behind it. With five, another topic only gives "Masz za
  dużo otwartych zadań." (Komunikat) **[code 1000:3b1b, 1000:4606; obs: c1.tree]**. The original
  counts the visible chooser too; the port only those behind an exercise, so four exercises still
  leave room to change the topic. When an exercise closes, its chooser takes the place of a visible
  one.
- OK on a file whose exercise is open (compared by file, also when the preview shows another of its
  exercises) gives "Zadanie aktualnie otwarte." (Uwaga!), then the chooser is back **[code 1000:3839;
  obs: a5.png]**. The file of an open test counts as open too **[code 1000:0f89]**, but the Testy tab
  itself has no such check, and tests do not count towards the five.
- Przykłady on a topic without examples gives "Brak przykładów przy aktualnie wybranym zakresie
  zadaniowym." (Komunikat), on a section "Musisz wybrać konkretny temat z danego działu."
  (Informacja), in both tabs; a double click on a section does nothing **[code 1000:3c51, 1060:23d7;
  obs: d1, d2, i1, i3]**.
- While the first chooser opened is one of examples, a double click on a topic lists its examples
  instead of its exercises **[code 1000:463b; obs: t1.png]**. The port does not copy this.
- Confirming Zakres leaves the choosers as they are. The port closes them when the levels changed, as
  their files may no longer be in the scope.

| Control | Rectangle |
|---|---|
| exercise list (list box 525) | 12,35 150 × 162 |
| preview of the exercise text | 175,35 335 × 191 |
| "Poprzedni wynik" bar | 190,267 302 × 20 |
| OK (605), Anuluj (606), Pomoc (223) | 40, 225 / 255 / 285, 93 × 25 |

The red title bar with the topic name above the list is painted.

Painted details **[obs; the port's title box, list and preview text match the original's pixels]**:

- Title: a sunken box (120 top-left, white bottom-right) at 9,9, red inside, 24 pixels wider than
  the topic name, which is white aliased Arial 13 at x = 23 with its capitals' top at 13.
- List: 158 border; items 16 high, text at x + 1 with capitals 3 below the item's top; the
  selection is (48,150,250) with white text and a focus rectangle of every other pixel inverted.
  The list has no scroll bar.
- Etched frames (120 rectangle with a white one 1 pixel lower right): the preview's 173,33 to
  510,226; the result panel from 173,242 and the buttons' panel from 11,212, both running past the
  client's bottom edge.
- Preview: grey, a text page with x = 10, its first line box 15 pixels into the preview, page text
  aliased ([catalog.md](catalog.md#the-chooser)).
- "Poprzedni wynik:" at x 185, capitals' top 250; the bar sunken (120 top-left, white bottom-right)
  with `0 %` centred.

## The exercise window

Class `OKZAD01`, title "Zadanie - " and the topic, top level at 335,115, 639 × 603 (client offset 4,30:
631 × 569).

- Toolbar: eleven bitmap buttons 24 × 24 at *x* = 5, 35, 65, … , 275 (step 30) and 306 (25 wide), all
  at *y* 5, with a 158 border. Left to right, bitmaps MBT9 (P, the question), MBT5 (x=?, the answer),
  MBT6 (axes, the picture pane; MBT6C when the question has none), MBT4 (?, the hints), MBT10 (?△,
  the hint pictures), MBT7 (a list, Notes), MBT8 (△●, the picture editor), MBT3 (▶▶, next question), MBT2 (◀◀,
  previous), MBT1 (door, leave), MBTHELP **[obs]**. The A bitmap is the normal state and the B
  bitmap shows only while a button is held; an open window does not keep its button down **[obs]**.
  The button of the window opened last is framed by a red rectangle one pixel outside it (x=? when
  the exercise opens, ? after opening the hints, the axes after opening the pane) **[obs]**. A
  disabled button shows its A bitmap with every pixel that is neither white nor face grey kept only
  where *x* + *y* is even (face grey elsewhere): ▶▶ and ◀◀ in a one-question exercise, ?△ when there
  are no hint pictures **[obs]**. Whether a second click on an open window's button closes it is
  **[unconfirmed]**; the port opens and raises.
- Tips [code ExerciseWin_Init 1030:e6ec–ef2c, strings in DS]: "Pytanie", "Odpowiedź", "Rysunki"
  (two variants), "Wskazówki" (or "Rozwiązanie zadania" in another mode, chosen by fields +0x9b and
  +0xb0), "Rysunki do wskazówek", "Notes", "Edytor rysunków", "Następny", "Poprzedni", "Wyjście",
  "Pomoc". So MBT7 opens the notes and MBT8 the picture editor ([tools.md](tools.md)); the book
  (MBTHELP) opens the help ([help.md](help.md)).
- The points box "Zadanie za *N* pkt. / Do uzyskania *N* pkt." is painted: a grey (128) rectangle at
  461,1, 156 × 32, then the two lines in white bold Arial (17 px in the port) from *x* 472, capitals
  from *y* 3 and 20, each drawn opaque on the same grey (the second line's background covers the
  first one's descenders) and cut at the box's edges **[obs]**. A line at *y* 36 (120) separates the
  toolbar from the work area, whose colour is (153, 167, 201) **[obs]**.
- Work area: a child at 0,37 631 × 532 holding the inner windows:

| Inner window | Rectangle in the work area | Children (relative to its client) |
|---|---|---|
| Pytanie | 14,14, sized to its text (421 × 105 for 7SYM-01 #4, 410 × 125 for FU-PW-07) | caption −1,−1 (width − 7) × 20 |
| Odpowiedź (window text "MathEdit") | 222,259 395 × 190, client offset 3,3 | caption −1,−1 395 × 20; twelve keys 22 × 22 at *y* 25, *x* = 10, 36, 62, 90, 115, 140, 165, 190, 215, 240, 265, 291 (fraction, root, power, π, ∞, ∪, ∅, ‹, ›, T, N, C, by the screenshot); OK 320,25 32 × 22; the book (help) 360,24 25 × 24 |
| Wskazówki | 14, 12 below Pytanie (131 for 7SYM-01, 151 for FU-PW-07), 447 wide, bottom at 537 ([at other sizes](#resizing-the-exercise-window)) | caption −1,−1 440 × 20; Wskazówka (button 350) 5,25 110 × 24; page 5,55 389 wide, 70 less high than the client (328, 308); scroll arrows 404,55 and 404,(client height − 47), 22 × 32 |
| Obrazki | 34,54 505 × 405 for 7SYM-01 | caption −1,−1 498 × 20 |
| Wskazówki - rysunki | 24,24 204 × 475 for FU-PW-07 | caption −1,−1 197 × 20 |

The picture pane's outer size is computed from its picture ([render.md](render.md#the-picture-pane));
its client area is that less 8 in each direction (497 × 397 here). The hint pictures window is sized
the same way [code 1030:a39a] ([render.md](render.md#hint-pictures)).

Pytanie's size comes from its text [code 1030:afce, run when the window is made and when the
question or its text changes]: each line is measured from *x* 10 (text with GetTextExtent, `$…$`
with the maths measurer) and the window is the widest line's right edge + 85 wide; the line tops
start at 30 and the window is the last line's bottom + 35 high. Wskazówki follows it: 12 pixels
below, down to 537 **[obs: the two exercises in the table]**, but only when the window opens. The port
measures with its own layout; with this machine's Arial it gives 413 × 125 for FU-PW-07's 410 × 125 **[obs]**.

Details of the inner windows **[obs]**:

- Frames: Pytanie, Wskazówki and Obrazki have the 4-ring frame of [window anatomy](#window-anatomy);
  Odpowiedź's 3 rings are 227, 255, 245 at the top left and 106, 166, 245 at the bottom right.
- The caption's close button shows 20 × 19 pixels (the rest is clipped by the client): a 158 line
  at its left and bottom, white along the top and the next column, 128 along the right and the row
  above the bottom, face grey inside, a black ✕ 8 pixels wide from (6, 5).
- Pytanie draws its question's text (not the exercise text) as a text page with the first line top
  at 30 and the left margin 10; it also shows a 120 line down the client's left edge from *y* 19 to
  4 pixels above the bottom, whose origin is not known.
- The hints page is a child with a 158 border, inside a sunken line (120 at the top left, white at
  the bottom right) drawn by the hints window; below it the horizontal scroll bar. After the last
  page the down arrow shows SC_RED (red) instead of SC_DOWN1; when is **[unconfirmed]**.
- The Wskazówka button is disabled after the last page (grey embossed text).

### Resizing the exercise window

Its frame can be dragged **[data: style 94cf0000]**. In outer sizes *W* × *H* (the client is 8 narrower
and 34 lower):

- It opens 639 wide at x = screen width − 689, y = 115, down to 50 above the screen's bottom (*H* =
  screen height − 165), or with the last one's place and size ([media.md](media.md#standardowe-ustawienia-okien-and-wposdat))
  **[code 1030:db56; obs: 603 high on 768, 835 on 1000, work/m7r/a.tree]**. The smallest size is
  550 × 250 **[code 1030:281f; obs: f.tree]**.
- A new size changes only the work area, which fills the client from *y* 37 down; the inner windows
  keep their places and sizes, even out of sight **[code 1030:a808; obs: e.tree, f.tree]**. The
  points box stays 170 left of the client's right edge **[obs: e.png, f.png]**.
- The inner windows are placed once, when the window opens **[code 1030:ddb5-de7d; obs: a.tree, b.tree]**:
  Wskazówki is 0.7 *W* wide (*W* − 30 in example mode), 12 below Pytanie, and ends 5 pixels below
  the work area; Odpowiedź is at *x* = *W* − 417 **[code; obs only for 639]**, *y* 259.
- The caption drags an inner window (it passes the press on to its window as a caption press
  **[code 10a0:24ed]**); a click anywhere in one brings it to the front **[obs: h.tree]**. The red
  frame in the toolbar does not follow **[obs: d.png]**.
- Pytanie and Odpowiedź stop at the work area's edges **[code 1030:9c7a, 1070:0084; obs: i.tree]**;
  Wskazówki and the hint pictures stop at the left and top, and with 60 pixels left at the right and
  bottom **[code 1030:0206, 1030:a0cf; obs: k.tree]**. Obrazki has no limit **[code: no `WM_MOVE` entry]**;
  the port gives it the 60-pixel rule, so that it cannot be lost.
- The edges of all but Odpowiedź can be dragged **[data: styles; obs: c.tree]**; Wskazówki's smallest
  size is 200 × 180 **[code 1030:2c89]**, the others' 112 × 27 in the port **[unconfirmed]**. A
  question change gives Pytanie its text's size again and moves nothing **[code 1030:14f5]**.

The port's opening height also stays clear of a panel or dock at the screen's bottom. `--size` draws
the window at another client size.

### Tips

A bitmap button with a tip [class constructor 10a0:5470: parent, x, y, w, h, two bitmaps, id, text
at +0x18d] starts a 504 ms timer (SetTimer 0x113) when the pointer enters it and captures the mouse
[code 10a0:57f3]. When the timer fires with the pointer still inside, the tip window is made
[code 10a0:566d → 10a0:1421], unless the button is disabled (+0x116) or the text is empty. It shows
once per entry; leaving resets it **[obs]**.

The tip window [code 10a0:16fb] has style WS_POPUP | WS_VISIBLE | WS_BORDER, sits at the cursor
+ (7, 7) and is the text's GetTextExtent + 10 wide and 18 high, in the font
CreateFont(16, 6, weight 0, charset 1, "Arial CE") made at start-up (DS:402a, 1000:63aa). Seen for
"wstaw potęgę" with the pointer at 637,480 **[obs]**: outer 644,487 89 × 18, a 1-pixel (158) border,
yellow (255, 255, 0) fill, black text whose ink starts 5 from the outer left, 't' top 4 from the outer
top. That Wine run had no Arial (no `PIT_FONTS`); the port draws Arial at 14 pixels (the 16-pixel
cell) and makes the tip 95 wide, so the width is **[unconfirmed]**.

Answer field tips [code 1070:3a4d]: "wstaw ułamek", "wstaw pierwiastek", "wstaw potęgę", then the
eight symbol keys' from a string[18] table at DS:20be ("liczba pi", "nieskończoność", "suma
zbiorów", "zbiór pusty", "mniejszy lub równy", "większy lub równy", "Tak", "Nie"), "wyczyść", OK
"potwierdź odpowiedź" (seen under Wine), the book "Pomoc".

A verdict ("źle!") is a standard message box titled "Informacja" (warning icon, OK); the port shows
Qt's.
