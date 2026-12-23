# Tools: Notatnik, Kalkulator, the picture editor

The original has no tools of its own: Notatnik, Kalkulator and the exercise window's picture editor
start Windows programs with `WinExec` (SW_SHOWNORMAL). The port starts the platform's own programs
instead, by the owner's choice (2026-12-22); the code is `app/systemtools.cpp`. Evidence labels
follow [PORTING_GUIDELINES.md](PORTING_GUIDELINES.md); Ghidra names in [re-notes.md](re-notes.md).

## The original

| Where | What it does |
|---|---|
| Narzędzia → Notatnik (305), toolbar Notes | Sends 0x424 to the main window (`Cmd_Notes` 1000:1757). Its handler (`Main_OpenNotes` 1000:2e9d) takes the current student's file stem (`usr0001`, [results.md](results.md)) with `.txt`, creates the file when it does not exist, and runs `notepad.exe` with it **[code; obs: work/m6t/n5: Notepad titled "usr0001.txt - Notatnik", an empty `usr0001.txt` in `C:\PIT-D`]**. |
| Narzędzia → Kalkulator (306) | Runs `calc.exe` (`Cmd_Calculator` 1000:16e8); nothing is shown when it fails **[code]**. |
| toolbar Kalkulat. (message 0x448) | Runs `calc.exe` (`Main_CalculatorButton` 1000:0fac); when `WinExec` fails, a message box "Brak kalkulatora." titled "Problem" with the exclamation icon **[code; obs: work/m6t/n3 under Wine, which has no `calc.exe`]**. |
| exercise window, Notes (MBT7, message 0x457) | Runs `notepad.exe zadanie` (`ExerciseWin_Notes` 1030:97da): Notepad opens `zadanie.txt` in the program's folder, one file for every student, and the program does not create it (Wine's Notepad asks whether to create it) **[code; obs: work/m6t/n1]**. |
| exercise window, Edytor rysunków (MBT8, message 0x458) | Runs `pbrush.exe` (`ExerciseWin_PictureEditor` 1030:2800); nothing is shown when it fails **[code]**. |

The two exercise buttons' messages and handlers are in the exercise window's message table at
DS:1614 (27 entries) **[code]**.

## The port

- Notes: the file is created when missing, then opened in Notepad on Windows and with the
  platform's handler for `.txt` files elsewhere (`QDesktopServices`). The student's notes are
  `<stem>.txt` next to the student files; the exercise window's are `zadanie.txt` in the same
  folder, since the port's data folder is the original's, read only. Creating `zadanie.txt` first is
  the port's (opening a missing file through the platform handler fails). Without a student the
  port opens no notes; the original always has one.
- Calculator: `calc.exe` on Windows, Calculator on macOS, on Linux the first of
  `gnome-calculator`, `kcalc`, `qalculate-qt`, `qalculate-gtk`, `mate-calc`, `galculator`, `xcalc`
  found on the PATH. The toolbar button warns as the original when none starts; the menu item does
  not.
- Picture editor: `mspaint.exe` on Windows (`pbrush.exe` was its old name), Paintbrush on macOS when
  installed (macOS has none of its own), on Linux the first of `kolourpaint`, `pinta`, `drawing`,
  `mtpaint`, `gimp`. Nothing is shown when none starts, as in the original.

Checked headless with stand-in programs on the PATH: the menu item and the toolbar button start the
calculator, the toolbar button alone reports "Problem: Brak kalkulatora." without one, and Notatnik
creates `usr0001.txt` (`--command`, see CLAUDE.md); in the exercise window Notes creates
`zadanie.txt` and the picture editor button starts the paint program (`--tool 6`, `--tool 7`). The offscreen platform cannot open files, so the
editor itself was not seen starting.
