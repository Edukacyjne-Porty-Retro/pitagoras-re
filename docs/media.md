# Media: the Pomocnik, the sounds, Standardowe ustawienia okien

How the original speaks and animates, and what Opcje → Standardowe ustawienia okien does. Evidence
labels follow [PORTING_GUIDELINES.md](PORTING_GUIDELINES.md); Ghidra names are in
[re-notes.md](re-notes.md). HELP.BIN addresses are 32-bit virtual addresses of that program
(image base 0x400000); the Pit2000 ones are segment:offset.

## Files

| File | What it is |
|---|---|
| `HELP.BIN` | The Pomocnik: a 32-bit Delphi program (form `TForm1`, a `TAnimate` and a `TTimer`) **[data]** |
| `Z-A.DAT` … `Z-Z.DAT` | Uncompressed AVI, 115 × 160, 24-bit frames, 5 frames a second (200 000 µs) **[data]** |
| `KOM_01.snf` … `KOM_18.snf` | WAV, PCM 16-bit mono 22 050 Hz: the Pomocnik's spoken remarks **[data]** |
| `soundc*.SNC` (9) | WAV, PCM 8-bit 11 025 Hz: played on a correct answer **[code 1000:51d8, 1030:71f7]** |
| `soundw*.SNW` (12) | WAV, PCM 8-bit 22 050 Hz: played on a wrong answer **[code 1000:51d8, 1030:7f17]** |
| `HLOAD.BIN` | A help launcher (slice 6), not media |

The animations, by their frames **[data: work/m6p/frames.png]**: `z-a` thumbs down (6 frames),
`z-d` shrugging (3), `z-g` raising a finger (5), `z-n` thumbs up (4), `z-s` greeting with both arms
(3), `z-w` waving (7), `z-z` standing (2).

## Dźwięk

- One flag, on at every start and never saved (DS:3cdc = 1 at 1000:4ae8) **[code]**. The main
  window's toggle (DS:4144, a two-state bitmap button with `SND1`/`SND2` at 496,10, 40 × 32) shows
  it: its state byte (+0x4d) is 1 when the sound is off **[code 1000:51d8, 1000:4ebc]**.
- Opcje → Dźwięk (521) flips the flag, its check mark and the toggle **[code 1000:13a6]**. A
  click on the toggle flips the toggle itself, then the flag and the check mark **[code 1000:22c9]**.
- At start the program lists `*.snc` (DS:04e8) and `*.snw` in its folder into two lists (DS:4148
  correct, DS:414e wrong) **[code 1000:51d8]**.
- **Correct answer** **[code ExerciseWin_AnswerCorrect 1030:71f7]**: if the sound is on and the
  list is not empty, a random file of the correct list is played asynchronously (any sound playing
  is stopped first). Then the box "Informacja" (information icon). After it, outside example mode,
  the sound stops and the Pomocnik gets remark 16.
- **Wrong answer** **[code ExerciseWin_AnswerWrong 1030:7f17]**: the same with the wrong list and
  the exclamation box. When tries are left, remark 17 follows outside example mode; when the
  question is lost ("Bardzo źle!") remark 17 follows also in example mode.
  **[obs: work/m6p/trace.log: `soundw08.SNW`, then `kom_09`; the second wrong answer
  `soundw07.SNW` and no remark, see the repeat rule]**.
- **`.play` commentaries** (`komentarz N`, [render.md](render.md)): the page's sound list and the
  player (1030:3686, reading the WAV member into memory and playing it with
  `SND_ASYNC | SND_MEMORY` after sending the Pomocnik 0x465) are both switched off by DS:2dad,
  which starts at 1 and is never written: the list is given width 0 (1030:40c5) and the player
  returns at once (1030:36ae) **[code; data: DS:2dad = 01]**. So the original never plays them, and
  neither does the port.

## The Pomocnik

### Starting and stopping

- At start the main window gets message 0x5a9 and runs `<program folder>\help.bin`, finds its
  window by the title "Pomocnik " (with the space) and checks Opcje → Pomocnik (520) **[code
  1000:01b3]**. The flag (DS:33fc) starts at 1 **[code 1000:51d8]**.
- Opcje → Pomocnik (520) **[code 1000:1464]**: off: uncheck, stop any sound, send `WM_CLOSE`,
  flag 0. On: check, find the window by the title "Pomocnik" (no space; that is the Delphi
  application window); when there is none, run `help.bin` again and set the flag. When a window
  is found the flag stays 0, so the next choice turns it "on" again **[code]**. Whether messages to the
  application window reach the form is **[unconfirmed]**; the port has one window.
- On exit the main window sends 0x4c7, which ends HELP.BIN (`Application.Terminate`) **[code
  1000:3287; HELP.BIN DMT at 0x42c28f]**.
- Closing the Pomocnik with its own button only stops its sound (FormClose 0x42cad8); Pit2000 is
  not told and Opcje → Pomocnik stays checked **[code]**.

### The window

Form resource `TFORM1` **[data]**: tool window "Pomocnik " (with a trailing space), always on top,
white, client 133 × 161; `Animate1` at 8,0, one repetition; `Timer1` every 150 ms. On creation the
form moves to x = screen width − its width − 40, y = 30 **[code 0x42c8d8]**, which is 835,30,
149 × 197 on a 1024-wide screen **[obs: window tree]**. Under Wine the animation stays blank
**[obs: work/m6p/a1.png]**, which is taken to be Wine's animation control, as the frames decode
plainly.

On creation it loads `z-s.dat`, plays it once and `kom_14.snf` ("Witaj! Miłej nauki!"), and sets
its counter to 15 ticks **[code 0x42c8d8; obs: `kom_14` first in every trace]**.

### Remarks

Pit2000 sends `0x464` with the remark number in wParam and lParam = 1 when the sound is off
(the toggle's state byte), stopping its own sound first **[code: every send, e.g. 1000:2bed]**. The
Pomocnik's handler (DMT entry 0x464 → 0x42c2f8) **[code]**:

1. While the counter is above 0 (a remark is still playing) the message is dropped.
2. When the number equals the last remark's, it is dropped and the last remark is forgotten (so
   the third time plays again) **[obs: the second "źle!" gave no remark]**.
3. Otherwise it brings itself to the front, remembers the number, takes the remark's text,
   animation and voice from the table below, and sets the counter to Round(len × 0.5 + 10 / len)
   ticks, at least 7, where len is the text's length. The text is never shown.
4. It plays the animation once from its first frame; with lParam 0 it stops any sound and plays
   `kom_NN.snf` (two digits) asynchronously.

Each tick (150 ms) lowers the counter; when it reaches 0 the window plays `z-z.dat` once
**[code Timer1Timer 0x42c820]**. Numbers outside the table (13, 15, 18, 19, below 10 or above 31)
fall through with whatever the last case left **[code]**; Pit2000 never sends them.

| Nr | Animation | Voice | Text (string table of HELP.BIN) **[data]** | Sent by Pit2000 when **[code]** |
|---|---|---|---|---|
| 10 | z-a | kom_03 | Baaaardzo słabo! Koniecznie musisz się poprawić! | Tematy: score below 40 and solved above 0 |
| 11 | z-d | kom_02 | Nie najlepiej, przydałoby się trochę poprawić | Tematy: score 40 … 79 |
| 12 | z-n | kom_01 | Całkiem nieźle! | Tematy: score 80 or more |
| 14 | z-g | kom_04 | Żadne zadanie z tej grupy nie było dotąd rozwiązywane. | Tematy: solved 0; Sesja: fewer than two session records |
| 16 | z-n | kom_10 | Bardzo dobrze! | correct answer, outside example mode |
| 17 | z-a | kom_09 | Uuuuuuuuu! Słabiutko! | wrong answer (above); an exercise ending below the pass mark |
| 20 | z-g | kom_13 | Nie poddawaj się! | the first hint of a question |
| 21 | z-a | kom_05 | Spróbuj poprawić to zadanie. | chooser (Zadania): previous result below 60 % |
| 22 | z-n | kom_07 | Tu jest OK - Rozwiąż lepiej inne zadanie | chooser: previous result 90 % or more |
| 23 | z-d | kom_06 | Nie najlepiej - spróbuj osiągnąć lepszy wynik | chooser: previous result 60 … 89 % |
| 24 | z-g | kom_08 | Tego zadania jeszcze nie rozwiązywałeś. | chooser: no previous result |
| 25 | z-n | kom_11 | Dzisiaj całkiem nieźle Ci idzie. | Sesja: mean above 80 |
| 26 | z-a | kom_12 | Dzisiaj chyba nie jesteś w najlepszej formie | Sesja: mean below 40 |
| 27 | z-s | kom_14 | Witaj! Miłej nauki! | the student dialog at start |
| 28 | z-w | kom_15 | Do zobaczenia! | exit, before the summary **[obs: `kom_15` logged with the summary still open, work/m6p/b2.png]** |
| 29 | z-g | kom_16 | W razie problemów dobrze jest zajrzeć do podręcznika lub przykładów. | the Podręcznik tab **[obs: `kom_16` after clicking it]** |
| 30 | z-n | kom_17 | Powodzenia! | an exercise window opens, outside example mode **[obs]** |
| 31 | z-g | kom_18 | Czytaj uważnie - przykłady pomogą Ci później rozwiązać zadanie | the chooser opens in Przykłady mode |

Details of the senders:

- **Tematy** (1000:2576, run when the Zadania selection changes): score and solved are the panel's
  bars ([results.md](results.md#totals); +0x46 score, +0x4a solved, [code 1090:4eee]). Remark 14
  is sent only when DS:2dac is clear; opening the student dialog (1028:1056) or Zakres (1010:02ab)
  sets it and this check clears it, so the first update after them stays silent **[code]**. A
  remark 10–12 and then 14 can both be sent; the second is then dropped by the busy rule.
- **Chooser** (1020:0291, when the selected file changes): the previous result is the one the
  chooser shows ("Poprzedni wynik", [results.md](results.md#poprzedni-wynik)); only in Zadania
  mode. In Przykłady mode remark 31 when the list is filled (1020:2ff1) **[code]**.
- **Sesja** (Session_Paint 1090:43db; sends at 1090:4521, 47bc, 47e8): on painting, 14 when the
  session list has at most one record. Otherwise, when the selected group has at least two
  plotted scores, their mean (integer division of the sum by the count) below 40 gives 26 and
  above 80 gives 25 **[code]**. The port sends the remark when the window opens and when the group
  changes, as the original's repaints do, without repeating it on every paint.
- **Hints** (HintsWin_NextHint 1030:2e28): when the hint counter (+0x44) is 0 **[code]**.
- **Exit** (1000:3627) and **exercise open** (1030:d76c) stop the sound first **[code]**.

Observed in one run **[obs: work/m6p/trace.log]**: `kom_14` (start), `kom_04` (Symetria selected,
no results), `kom_17` (exercise opened), then the wrong answers as above. Remark 27 (student
dialog) and 24 (chooser) were dropped because the Pomocnik was still busy.

## Standardowe ustawienia okien and `wpos.dat`

- `wpos.dat` (in the program's folder or the network data folder) holds 18 words written when an
  exercise window closes **[code 1030:deca]**: the window's left, top; the answer window's x, y;
  the question window's x, y; the hints window's x, y; the picture pane's x, y; the window's width,
  height; the hints window's width, height; the pane's width, height; the hint pictures window's
  x, y.
- When an exercise window opens, a 36-byte file gives only its own left, top (words 0–1) and
  width, height (words 10–11); the inner windows are placed from the size **[code 1030:db56]**.
  Without the file the window is at x = screen width − width − 50, y = 115, height = screen
  height − 165 **[code]**, which is 335,115 639 × 603 at 1024 × 768 **[obs: ui.md]**.
- At every start the program truncates `wpos.dat` (a text `Rewrite`, then `Close`)
  **[code 1000:5274]**, so the positions last for one run.
- Opcje → Standardowe ustawienia okien (515) **[code 1000:4d08]**: with an exercise window open
  (DS:3a7e > 0) the box "Aby zmiany odniosły skutek, okna z zadaniami muszą być zamknięte."
  titled "Problem" (information icon) and nothing else **[obs: work/m6p/d3.png]**; otherwise "Zostały przywrócone standardowe
  ustawienia okien." titled "Informacja", and `wpos.dat` is truncated.
- The main window does not use `wpos.dat`: it is at 25,25, screen size less 50 in each direction
  **[code 1000:51d8]**.

## The port

- Sound: `app/sounds.cpp` plays WAV files with Qt Multimedia (`QSoundEffect`), one at a time
  like `sndPlaySound`; without Qt Multimedia the program builds and stays silent.
- The Pomocnik: `app/pomocnik.cpp` is a window of the program itself (no second process), with
  the original's height, place, timer, table and drop rules. It is wider than the original's 133
  pixels, so that the caption fits beside the buttons of today's title bars, with the animation
  centred; the width is an estimate, as a program cannot ask for the title bar's. It reads the AVI frames itself
  (`app/avi.cpp`, uncompressed 24-bit only, which is all the data has).
- Unlike the original, closing the Pomocnik with its own button unticks Opcje → Pomocnik, so one
  choice brings it back; the sound and the Pomocnik are kept between runs
  ([ui.md](ui.md#kept-between-runs)).
- Window positions: the port keeps the last closed exercise window's place and size in memory for
  the run (not in a file, as the original's lasts only one run anyway); 515 forgets it with the
  original's boxes. The port's exercise window is not resizable, so only its place is restored
  **[the original's resizable layout is not ported]**.
