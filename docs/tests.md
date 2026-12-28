# Tests

How the original lists, runs and records tests: the Testy tab of Tematy, the test window and its
clock, "Wyniki testu" at the end, the `usrNNNN.tst` file and Wyniki → Wyniki testów. The file layout
is in [formats.md](formats.md#student-files); the code is `core/src/tests.cpp` (`pit::` functions
named below), `app/studentstore.cpp`, `app/topicswindow.cpp`, `app/exercisewindow.cpp` (test mode)
and `app/resultswindows.cpp`. Evidence labels follow [PORTING_GUIDELINES.md](PORTING_GUIDELINES.md).
The checks against the original ran under the container's Wine with `PIT-P.BNK` (tests `alg` and
`geo`), one test per run with the prefix kept (`--keep`), and with crafted `.tst` files copied into
the prefix **[obs: work/m6t]**.

## The Testy tab

The rows are built when Tematy is filled (`pit::test_rows`) **[code 1060:1712, 1060:0e79]**:

- `MTREE.DAT` is read up to `/E/`. For its record *i* (1-based), each `TESTS.DAT` record
  `N=code` with *N* = *i* makes a section, when the `LIST.DAT` of some level of the scope has an
  entry whose key (the text before `#`) is that code. The keys and the code are compared through
  the same conversion on both sides; the port ignores case and surrounding spaces
  **[unconfirmed: what the conversion does]**. Spaces are then removed from the code.
- The section's row is the `MTREE.DAT` record itself, so it draws as in Zadania. Once a section's
  record holds `└` (0xC0), the test rows of that and every later section lose their `|` prefix (the
  flag is never reset).
- For each `LIST.DAT` entry with that key, the file's exercises are counted; exercise *k* (1-based)
  is "Test *k*". In `PIT-P` there is one file per code (`alg#!ALG.exf`, ten exercises;
  `geo#!GEO.exf`) **[data]**.
- A test that was never started is the row `|` + nine spaces + `%Test k[10]`.
- A started test (an item `&&code`, *k* in the file) has one row per result `*k*code^ …` in the
  file, with `^` before `[10]`: drawn red, the `^` not shown. A test that was started but never
  ended has no row at all, so an abandoned test disappears from the list; a test with two results
  is listed twice **[obs: work/m6t/s*.png, u0–u3 with crafted files]**.
- Double-clicking a red row opens nothing; a black one opens the test.
- The panel under the list shows nothing for sections and open tests. For a red row it shows red
  "Wynik:" at 10,10 and "Czas:" at 150,10, the result bar below "Wynik:" and the duration (below)
  at 150,30 (`TestResult_Paint` 1060:0353) **[obs: work/m6t/u1.png]**.
- The last row is selected at first, also after Zakres **[obs: work/iss/e0.png, i1.png]**.
- The Testy tab has no Przykłady button **[obs: work/m6t/a1.png]**.

## The test window

A test is the ordinary exercise window ([ui.md](ui.md#the-exercise-window)) in test mode
**[obs: work/m6t/b1.png, b1.tree]**:

- Its title is `Test - ` and the section's name (`Test - ALGEBRA`).
- The work area starts at *y* 57 instead of 37, still 532 high (clipped by the client). Above it, in
  bold black, the clock `hh:mm:ss` at *x* 16 and `Zadanie k/n` (question *k* of *n*) at *x* 101,
  capitals from *y* 37 to 46; the 120 grey line under the toolbar moves down to 56.
- The clock counts wall-clock seconds from the opening and keeps running while a message box is
  open.
- Answers, hints and scoring are those of an ordinary exercise; the replayed scores of the
  observed runs are 68 % (72 of 106 points) and 28 % (33 of 116), as `pit-tool score` gives them.
- The tests' first questions carry no text of their own; Pytanie then shows the exercise text
  **[obs: b1.png]**. These 20 questions, all in the `TEST-*.EXF` files of `PIT-PE.RES` (12) and
  `PIT-LM.RES` (8), are the only questions without a text in both banks, and no chooser list
  (Zadania or Przykłady, `pit-tool catalog`) holds a `TEST-*` file, so they open only in test mode
  **[data]**. "A question without text shows the exercise text" and "test mode shows the exercise
  text" therefore give the same pages on everything the original can open; which one the code
  uses is not known and makes no difference. The port uses the first.
- Opening the test adds `&&code`, *k* to the student's test items at once (kept in memory, written on
  switching student and on exit). The Testy list keeps showing the test until it ends.
- The test ends when its last question is done, or early when the window is closed (Wyjście): a
  test left early is recorded with what it earned so far, never as "not touched" **[obs: work/m6t/t2,
  two answers, then Wyjście: 4 %, "27 sek."]**.
- At the end the window shows "Wyniki testu" (below), then adds the result (`pit::test_ended`):
  the item `*k*code^ hh:mm:ss   ` (a `^` and a space before the clock, three spaces after) with the
  score, then every item that is just `code` is removed and `code` with the score is appended.
  The recorded time is the clock at the end.
- Finishing a second test in one run made the original vanish under Wine; the port does not
  repeat that (one test per run was enough for every observation).

## Wyniki testu

The dialog at the end of a test (1030:b72a) **[obs: work/m6t/d-end.png, e1.tree]**: window 253 × 280,
client 247 × 248, a sunken frame (3,3, *w* − 8, *h* − 28) and a raised one (4,4, *w* − 9, *h* − 29) as
in the exit summary. Red (192, 0, 0) labels "Uczeń:" at 25,17, "Osiągnięty wynik:" at 25,75,
"Czas rozwiązywania:" at 25,145 (cell tops); in black the student's name at 25,37 and the duration
at 25,165; the result bar 25,100 202 × 24; OK 71,210 110 × 24.

The duration (`pit::duration_text`) turns `hh:mm:ss` into `N godz. `, `N min. `, `N sek.`,
leaving out the parts that are zero: `2 min. 12 sek.`, `1 godz. 5 sek.`, `27 sek.`
**[obs: u1–u3]**. A time of zero gives an empty text **[unconfirmed: the original never showed one]**.

## Wyniki testów

Wyniki → Wyniki testów (menu 912, also the toolbar's Testy) **[code 1090:229b, 1090:2937; obs:
work/m6t/f1.png, f1.tree]**:

- Both first turn Tematy to its Testy tab, which stays after OK **[obs: work/iss/e0.png, g0.png]**.
  The toolbar's Zadania does not turn it back **[obs: work/iss/e1.png]**.
- With no test in the scope there is no Testy tab, and both only show "Aby zobaczyć wyniki testów
  musisz włączyć je w zakresie." (Informacja) **[code 1000:0084; obs: work/cmp/f2.png]**.
- One group per section row of the Testy tab, named by the text between `*` and `[`.
- The window is 580 wide and ceil(*n* / 2) × 85 + 135 high (220 for two sections), centred on the
  screen; frames as in Wyniki testu; OK at (310, *h* − 57) and Pomoc at (440, *h* − 57), 120 × 24.
- The first ceil(*n* / 2) sections are in a column at *x* 10 with bars at 130, the rest at *x* 310
  with bars at 440. Each section takes 108 pixels from *y* 40: its name in black 25 above, then red
  "Ilość wykonanych", "Średni wynik", "Najlepszy wynik" 24 apart, each with a 102 × 16 bar.
- The figures (`pit::test_figures`) **[obs: crafted files u0–u3]**: done = Round(red rows / all
  test rows of the section × 100) (3 of 10 gives 30, 2 of 3 gives 67); mean = Round(sum of the red
  rows' scores / their number), ties to even (10.67 gives 11, 31.5 gives 32); best = the largest
  score. A section without results shows 0, 0, 0.
