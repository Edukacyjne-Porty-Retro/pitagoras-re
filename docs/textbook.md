# Textbook and examples

How the original opens a textbook topic ("Podręcznik"), scrolls it, and shows examples (Przykłady):
the examples chooser and the exercise window in example mode. The markup of `PODR.DAT` is in
[markup.md](markup.md#textbook-and-glossary) and the page layout in [render.md](render.md); the
code is `app/textbookwindow.cpp`, `app/mainwindow.cpp` (`openTextbook`) and the example mode of
`app/exercisewindow.cpp`. Evidence labels follow [PORTING_GUIDELINES.md](PORTING_GUIDELINES.md). The
checks against the original used `PIT-P.BNK` under the container's Wine **[obs: work/m6x]**.

The glossary (Słownik, `DICT.DAT`) is an item of `PITMENU2` only, a menu the original never loads,
and its toolbar button is never shown, so the glossary cannot be opened
([ui.md](ui.md#menus-and-the-menu-checklist)).

## Opening a topic

Double-clicking a topic of the Podręcznik tab opens it (`Cmd_OpenTextbook` 1000:19a5) **[code]**:

1. The node's ids (the text between `[` and `]`, spaces removed) are looked up in `PODRLS.DAT`,
   whose records are `id=name`: the record whose text before `=` (spaces removed) equals them
   names the topic. A node with no such record (a section, whose ids are a list) opens nothing.
2. `GPOS.DAT` gives the byte offset of every `.topic` record in `PODR.DAT`; each one is read, spaces
   removed and its first six characters (`.topic`) deleted, and compared with the name, both sides
   through the same conversion (the port ignores case) **[unconfirmed: the conversion]**. The port
   reads the topics with `pit::parse_textbook` instead; the offsets and the topics agree for all 41
   topics **[data]**.
3. Without a match the original shows "Brak tematu." in a box titled "Informacja".
4. The topic's lines are the records after its `.topic` record up to the next record containing
   `.topic`, or `/E/`; a record `" "` is appended.
5. A textbook window already open is closed and the new one takes its place. Otherwise the window
   opens 560 wide (frame included) and 240 less high than the screen, its right edge 50 from the
   screen's and its bottom 50 from the screen's: at 414,190 560 × 528 on a 1024 × 768 screen
   **[code; obs: work/m6x/a2.tree]**.

## The window

"Podręcznik" (`HelpWindow_Init` 1030:5dc3 with its textbook flag) **[obs: work/m6x/a2.png, a2.tree]**:

- Client 552 × 494 (frame 4, caption 26). The Przykłady button (`EXAMPLE1`/`EXAMPLE2`, 124 × 27
  with a 158 border) at 5,5; the page at 5,35, 15 narrower and 50 lower than the client
  (537 × 444), with a 158 border, both scroll bars (client 518 × 425) and a sunken line around it
  (120 above and left, white below and right).
- The page is a text page as in [render.md](render.md): first line at 2, left margin 10.
- Przykłady is hidden until the page draws the topic's `.ex code` line, which sends 0x709 to the
  window (1030:4b2b); the window then shows the button (`HelpWin_ShowExamples` 1030:5c14). Every
  `PIT-P` topic starts with such a line and no `PIT-L` topic has one **[data]**, so the button shows
  for every `PIT-P` topic and never for `PIT-L`.

### Scrolling

The page scrolls by records: it keeps the 1-based record shown at the top (+0x50) and lays out the
lines from there (`TextPage_VScroll` 1030:3c0a) **[code; obs]**:

- The scroll arrows and the Up and Down keys move one record.
- Page Down and the track below the thumb pass a fixed number of records that take room on the page;
  records without height (`.textcolor` lines) are passed free. The number is the page window's
  height (border and horizontal scroll bar included) divided by 30, rounded down: 12, 14, 19 and 22
  for page windows 376, 444, 576 and 676 high, on screens 700, 768, 900 and 1000 high. Observed in
  *Obliczenia liczbowe*: 2 → 18, 1 → 17 → 35 → 50 at 768; 1 → 15 → 29 → 43 at 700; 1 → 24 → 45 →
  68 at 900; 1 → 27 → 53 → 70 at 1000 **[obs: work/m6x/d3, e1, e2; work/m6y/s, c, u]**. A sum of
  pixel heights does not fit (at 900 one step passes 499 pixels, the next only 397). The division
  is fitted to the four sizes; that the code divides by 30 is **[unconfirmed]**. Page Up is taken
  as the same rule backwards **[unconfirmed]**. End does nothing **[obs: f1]**.
- The last record that can be at the top leaves ⌊client height / 20⌋ − 7 records from it to the
  end, the appended `" "` included: 10, 14, 20 and 25 for page clients 357, 425, 557 and 657 high;
  81 of 94, 30 of 43 and 105 of 118 records in three topics at 768, 85, 75 and 70 of 94 at 700, 900
  and 1000 **[obs: e3, g1, g2; work/m6y/s9, c9, u9]**. Fitted as above **[unconfirmed: the code]**.
- The colour in force at the top is the last `.textcolor` before it: a heading right after its
  colour line stays red when the colour line is passed **[obs: e2]**.
- The port adds the mouse wheel over the whole page: one record per line of the wheel (three a notch
  by default). In the hints window (Wskazówki) a line is one arrow step, and the wheel stops at the end of the text.
- The original's vertical scroll bar runs from 0 to 100; the port's runs over the records
  **[unconfirmed: the mapping]**. What the horizontal bar scrolls is **[unconfirmed]**; the port
  scrolls the page sideways by pixels.

The port's page matches the original's ink row for row at the top, after one arrow, after
Page Down once, twice, three times and at the last record, at all four screen heights **[obs:
work/m6x, work/m6y]**. The comparison at 900 found a layout difference in the `\bigl(` line,
since fixed ([render.md](render.md)).

## Examples

- The Przykłady button of Tematy lists the selected topic's examples in both the Zadania and the
  Podręcznik tab **[obs: work/m6x/b1, d1]**, in the basic scope only
  ([ui.md](ui.md#after-choosing-a-student)); the chooser is titled "Lista przykładów" and lists the
  `\ex` files ([catalog.md](catalog.md#the-chooser)).
- The textbook's Przykłady (`HelpWin_ExamplesClicked` 1030:5c45) takes the link code (`tas`), looks
  up its topic ids in `TREE_ID.DAT` as a file's tree code is ([results.md](results.md),
  `pit::topic_ids`; `PIT-P` has plain entries such as `tas = 10`), joins one id per comma-separated
  code and asks the main window (0x629 with wParam 100, `Main_OpenChooser` 1000:3b05) for the
  examples chooser titled with the topic's name **[code; obs: work/m6x/c1, the same four examples
  as Zadania's Przykłady]**.

## Example mode

OK in the examples chooser opens the file's exercise in example mode (`Main_OpenExercise`
1000:3740 passes the mode to `ExerciseWin_Init`) **[obs: work/m6x/b2.png, b2.tree]**:

- The title is `Przykład - ` and the topic's name and three spaces (as `Zadanie - …`).
- There is no Odpowiedź window and no points box. The buttons for the answer, the pictures, the hint
  pictures and the next and previous question are greyed; no button is framed in red. MBT4's tip is
  "Rozwiązanie zadania" (1030:e6ec).
- Instead of Wskazówki the question's help shows in "Rozwiązanie zadania": 12 below Pytanie at
  *x* 14, 609 wide, down to 537; "Dalej >>" (button 350) at 5,25 110 × 24 in place of Wskazówka;
  the page at 5,55, 50 narrower and 70 lower than the client (551 × 348), the arrows 35 left of the
  client's right edge (566). The first page is shown when the window opens; Dalej shows the next,
  free.
- Nothing is scored and nothing is recorded.
- The examples' help starts with a `.play` line, which takes 6 pixels (an empty line, then 14 back,
  [render.md](render.md)) **[obs: the solution text 6 lower than without it]**; the sound itself is
  slice 5.
