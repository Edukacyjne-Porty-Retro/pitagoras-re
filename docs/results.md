# Results

How the original keeps a student's results and turns them into the percentages of the Tematy panel,
the chooser, the exit summary and the Wyniki windows. The file layout is in
[formats.md](formats.md#student-files); the code is `core/src/results.cpp` (`pit::` functions named
below) and `app/studentstore.cpp`, `app/resultswindows.cpp`. Evidence labels follow
[PORTING_GUIDELINES.md](PORTING_GUIDELINES.md). The checks against the original used a made-up
results file (three records, three progress points) copied into the Wine prefix
**[obs: work/m6w]**.

## Students

- The student list is `userlist.pit` ([formats.md](formats.md#student-files)). A new student gets
  the stem `usr` + a four-digit counter from 1, the first stem for which neither `stem.tst` nor the
  results file exists (`pit::new_student_stem`) **[code 1028:0ef1]**.
- The results file is the stem plus the first record of the bank's `EXT.DAT` (`.DT2` for
  `PIT-L.BNK`, `.DT1` for `PIT-P.BNK`) **[data]**.
- Choosing a student loads the file and clears the session list **[code 1018:0002]**; switching to
  another student first saves the current one. The port keeps the files in
  `QStandardPaths::AppDataLocation/students` and writes nothing while the student has no records,
  like the original **[obs]**. A student list from an older port version (`QSettings` key
  `students`) is moved into `userlist.pit` once.

## Recording a finished exercise

A finished attempt (the exercise window closed with a score, [answers.md](answers.md)) makes a
record (`pit::record_result`) **[code 10b0:07bd, 10b0:0895]**:

- file: the 1-based entry of the exercise file in its archive's directory **[code 10c0:01f4]**;
- topics: up to four topic ids from the file's tree code (`code` in the markup, e.g. `1fwl`),
  looked up in `TREE_ID.DAT` (`code = id`) after upper-casing and removing spaces
  (`pit::topic_ids`) **[code 10a0:0b89]**. Only the first token can match: the following ones keep
  their leading comma **[code]**;
- percent: the attempt's score;
- the per-exercise scores (15 bytes, 200 = not done) are copied from the previous record with the
  same file and level, which is deleted; the attempt's exercise gets the score;
- date and time; level: the level archive's code.

The new record goes to the end, so the file is ordered oldest first **[obs: crafted file
round-tripped byte for byte]**.

## Which exercise a file opens with

When a file is opened from the chooser (`pit::choose_exercise`) **[code 1030:697e]**:

1. no record with that file and level: a random exercise;
2. else a random exercise among those not done (200);
3. all done: if all scores are equal, a random one; else the first with the lowest score, where only
   scores below 150 count.

## Totals of a group

`pit::totals` **[code 1090:0ad5]** gives the three percentages of a group of topics. The group is a
record whose ids sit between the first `[` and the first `]`:

| Shown in | Group |
|---|---|
| Tematy panel | the selected Zadania node's ids |
| exit summary, Przed | the first `SESSION.DAT` record ("Całość materiału") |
| Wyniki ogólne | each record of `BARS.DAT` |
| Bieżąca sesja's combo | the records of `SESSION.DAT` |

Records are scanned newest first. A record counts when one of its topic ids (as text, not `0`) is a
substring of the ids and its level is switched on; each (file, level) counts once.
*found* is the number of such records and *sum* the sum of their percents. *files* is the number of
exercise files of the group: `count[id]` summed over the ids, read as two characters every three
(`10,11,12` gives 10, 11, 12). `count[k + 9]` is the byte sum of
record *k* of the levels' `COUNT.DAT` without its first three characters **[code 10a0:0441]**.

- solved = Round(found / files × 100) (x87, ties to even);
- score = sum div found (truncated);
- progress = Round(solved / 100 × score / 100 × 100), in 80-bit extended precision
  (`pit::x87_progress`, checked against the host's `long double` for all 0…100²).

Verified: Funkcje 22 % / 57 %; summary 1 % / 71 % / 1 % **[obs: work/m6w]**.

The Tematy panel shows 0 % until the Zadania selection first changes, although the node selected at
start (ALGEBRA) has results **[obs: e1.png, c1.png; b3.png after selecting Funkcje]**.

## Poprzedni wynik

The chooser shows, for the selected file, the newest record with the same file entry whose level is
switched on (the level is not compared with the file's own) **[code 1020:0fe5]**: a bar with its
percent and the date "d.m.yyyy, h:mm" (minutes padded) at client (380, 298) **[obs: "20.12.2026,
10:05"]**.

## Progress points

"Postępy w nauce" keeps one point per date (percent = the whole-material progress). A point is added
when Postępy opens **[code 1000:21e7]** and when the exit summary opens **[code 1090:06e0]**; an
existing point of the same date stays **[obs: one point after two openings and the exit]**.

## Windows

All four are modal; Escape and Return do not close them, only the buttons **[obs]**. Geometry in
client coordinates; the frames are drawn with the window's own size, so their bottom lines fall
below the client **[obs]**: sunken (3,3)–(w−8,h−28), raised (4,4)–(w−9,h−29).

**Result bar** (`ui::drawResultBar`) **[obs]**: sunken edge on the window's outer pixels;
right = value × (W − 2) / 100; Rectangle(1, 1, right, H − 1) black with a cyan (0,255,255) fill; dark
(0,191,191) lines at x = right − 2 and y = H − 3, then white lines at y = 2 and x = 2; "N %" centred
in black. At 1 % (right = 2) the dark line falls on x = 1 and the white one on x = 2. The original
animates the bars; the port does not.

**Exit summary** "Rezultaty sesji dla: " + name, client 361 × 353 (window 367 × 385). Red titles
"Rozwiązane zadania", "Osiągnięty wynik", "Postępy w nauce" at (100, y − 25); "Przed"/"Po" (`W_BEF`,
`W_AFT`) at (40, bar + 3); bars 202 × 24 at x 100, y 40, 80, 140, 180, 240, 280; OK 80,325,
Anuluj 170,325, Pomoc 260,325, each 80 × 24. Przed is computed when the student is loaded, Po at
exit.

**Wyniki ogólne**, window 610 × 345 (client 604 × 313): the first ceil(n/2) `BARS.DAT` groups at
x 10, the rest at x 310, from y 40 in steps of 84; name at y − 25; "Zadania" (`W_EXERS`) red at y and
"Wynik" (`W_SCORE`) at y + 24; bars 202 × 16 at x + 70 in the first column and x + 80 in the second
**[obs: w1.png]**. In the first column "GEOMETRIA" reads "GEOMETRIA ŁĄCZNIE" **[code 1090:1bbc]**.
OK 340,288 and Pomoc 470,288, each 120 × 24.

**Chart axes** (Sesja and Postępy) **[code 1090:4a78]**: lines (50,25)–(50,325) and
(50,325)–(570,325) with LineTo (end pixel left out), arrow heads to (45,30)/(55,30) and
(565,320)/(565,330), ticks x 48…52 at y 55…295 step 30, dotted lines (3 on, 3 off) from x 48 to 570
at y 25…295, labels "100%"…"0%" at (10, 17 + 30 i).

**Bieżąca sesja**, window 600 × 440 (client 594 × 408): combo 20,370 270 × 24, OK 315,370, Pomoc
450,370. Needs two or more session records; plots the percents of the session's records with a
topic in the group and a level switched on, step Round(500 / (n − 1)) from x 51, y = 324 − 3 ×
percent, red pen 2 wide; the first and last session record's date and time at (50,335) and
(440,335) **[code 1090:43db, 1090:4103]**. The Pomocnik's remarks (14, 25, 26) are in
[media.md](media.md#remarks).

**Postępy w nauce**, window 600 × 450 (client 594 × 418): OK 320,388, Pomoc 450,388; six navigation
bitmaps `NAV1`…`NAV6` (A/B) at 55 + 30 k, 390, 25 × 20. Shows points start − 1 … min(start + 16,
n − 1), 30 apart from x 51; the first and last shown date at (51,340) and (490,340)
**[code 1090:3806]**. Navigation: |< start 1; << max(1, s − 17); < s − 1 **[unconfirmed]**; > when
n > 17 and s + 17 < n; >> and >| n − 17.

The width-2 red line is a pixel thicker in places in the original (GDI wide pens); the port uses
Qt's.
