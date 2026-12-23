# Answers

How Pitagoras 2000 reads numbers and expressions and decides whether a typed answer is right,
written down as rules for `core/src/evaluate.cpp` and `core/src/answer.cpp`. Evidence labels as in
[PLAN.md](PLAN.md); Ghidra names in [re-notes.md](re-notes.md). Where the fields come from
(`/C/`, `\evaluate`, `\points`, `/W/`, `\length`) is in [markup.md](markup.md).

Strings are Turbo Pascal strings: at most 255 bytes, positions count from 1. "Insert at *i*" puts
the text before the byte at *i*; "delete at *i*" removes bytes starting there. The original reads
some bytes outside a string (the byte before it, the length byte, bytes past its end left over from
earlier contents); the port reads those as 0, which differs only for answers of 65 or more bytes or
for answers of one or two bytes in a few rules below **[code; the stale bytes are unknowable]**.

*Alnum* means `0`–`9`, `A`–`Z`, `a`–`z`; *letter* means `A`–`Z`, `a`–`z`. Upper-casing touches
`a`–`z` only (Pascal `UpCase`).

## Numbers: the Real type

Every value the evaluator stores is a Turbo Pascal 6-byte `Real`: the result of each operation is
computed in the 8087's extended precision and then cut to a 40-bit mantissa, rounded half up by the
41st bit; values below 2⁻¹²⁹ become 0 **[code 1128:1172–11a7]**. The port computes in `double` and
rounds the same way, which can differ in the last bit when the double rounding meets a tie
**[unconfirmed: no case seen]**. Errors that stop the original with a runtime error (division by
zero, overflow, the square root or logarithm of a negative number) are reported by the port as a
bad expression instead **[code: the operations are unguarded]**.

## The evaluator

One evaluator (1080:0904) reads picture coordinates (`PicArg_Real` 1068:00a2) and answers. It takes
a string and returns a value and an error position (0 for none) **[code]**.

Before reading, it rewrites the string **[code 1080:0904]**:

1. Every `pi` (lower case only) becomes `3.14`.
2. If the string starts with `.`, a `0` is put in front; then if it starts with `+`, that is deleted.
3. The string is upper-cased.

Reading goes character by character. Spaces are skipped, and past the end the current character is
a carriage return (CR) **[code 1080:0002]**. The grammar, with each level a loop:

| Level | Rule |
|---|---|
| sum | product, then while `+` or `-`: that operator and another product, applied left to right **[code 1080:0834]** |
| product | power, then while `*` or `/`: that operator and another power **[code 1080:0766]** |
| power | signed, then while `^`: if the value so far is 0, the result is 0 and the exponent is **not read** (so `0^2` leaves `2` unread, an error); else the result is exp(*y* · ln \|*x*\|) with *y* the next signed, so the sign of the base is lost (`(-2)^3` = 8) and `^` groups to the left **[code 1080:06a1]** |
| signed | `-` and a primary (negated), or a primary; only one minus, and it binds tighter than `^` **[code 1080:0633]** |
| primary | see below **[code 1080:00d3]** |

A primary is one of:

- **A number:** a digit, then digits; if then `.`, digits; if then `E`, the character after it
  whatever it is (a sign), then digits. The text from the first digit to there is read by Pascal
  `Val` **[code]**. Spaces are skipped while scanning but stay in that text, so a number followed by
  a space (`2 +3`) is not a number to `Val`; the port reads it as 0 **[code; the value Val leaves
  is unconfirmed]**. That `Val` accepts what the scan accepts (`2.`) is **[unconfirmed]**. The
  answer check deletes spaces first; picture fields have none.
- **A bracket:** `(`, a sum, `)`. A missing `)` sets the error position, but the end check below
  overwrites it, so `(2+3` is 5 without error **[code]**.
- **A function:** the first of `ABS`, `SQRT`, `K`, `SIN`, `COS`, `ARCTAN`, `LN`, `LOG`, `EXP`,
  `FACT` that the text at the current position starts with, then a primary as its argument (so
  `SQRT2` and `SQRT(2)` both work, `SQRT-4` does not) **[code, table DS:25ca]**. `K` is the square,
  `LOG` is ln *x* / ln 10, `FACT` truncates its argument to an integer *n* and gives 1 for *n* < 1,
  else *n* · FACT(*n* − 1), each product rounded to `Real` **[code 1080:0067]**. Sines and cosines
  take radians.
- Anything else: value 0, error position set, nothing read **[code]**.

After the sum, the error position is 0 if the current character is the end (CR), else the position
of that character; earlier errors are overwritten **[code]**. So `2+` reads as 2 with no error, and
`2x` as 2 with an error at the `x`.

Consequence for pictures: a coordinate `s(3)` is not a square root but an error, value 0; the
original draws `\draw -8,s(3),8,s(3)` (exercise pictures, three lines in the content) along y = 0
**[code; obs: FU-TR-09 question 2's third hint page shows no line but the axis for `-s(3)`, while
the same page in the exercise with `\draw -8,-1,8,-1` shows one 11 px from it, as the port does]**.

## Checking an answer

The answer check (1070:0bc9) takes the typed answer *T*, the question's correct answers *C*₁ … *C*ₙ
(the `/C/` lines) and its `\evaluate` flag. It ends by telling the exercise window "correct"
(message 0x6c6) or "wrong" (0x6c7), or with a message box "Błąd w wyrażeniu!" ("error in the
expression") and no verdict **[code]**.

### Preparing the typed answer

In this order **[code 1070:0bc9–0f80]**:

1. At each position *i* from 1 to length − 1: if *T*[*i*] is `\`, *T*[*i*+1] is `S` or `s`,
   *T*[*i*−1] is alnum or `|` and *T*[*i*−2] is alnum, insert `*` at *i* (`12\sqrt` → `12*\sqrt`).
   With one character before the `\`, *T*[*i*−2] is the length byte, so `2\sqrt` stays (a later
   step adds the `*`). For a one-byte answer the original's loop runs on through 64 KB of memory
   until its counter wraps **[code: `repeat … until i = length`]**; the port stops at the end.
2. The same with `F` or `f`, inserting `+` (`12\frac` → `12+\frac`, a mixed number). So
   `2\frac{1}{3}` gets no `+` and, with `\evaluate`, reads as 2 · 1/3 **[code]**.
3. While *T* contains `\frac`: delete those 5 characters; from the character after the next one,
   find the first `}` not inside a further `{…}`, and insert `/` after it (`\frac{1}{3}` →
   `{1}/{3}`).
4. `{` becomes `(`, `}` becomes `)`; every `|`, `\` and space is deleted.

Then a copy *U* of *T* is rewritten for the `\evaluate` case:

5. Symbols: for each pair below in order, while upper-cased *U* contains the upper-cased first
   string, the first occurrence is replaced by the second **[table DS:201c]**: byte B5 → `\geq`,
   A4 → `\leq`, EB → `pi`, C8 → `U`, A5 → `I`, C6 → `O`, `\Alpha` → DD, `\Delta` → D2, `\delta` → D2,
   `\alpha` → DD. (The last four cannot match, since step 4 removed every `\`.)
6. At each *i* from 2: if *U*[*i*] is `p` or `s` and *U*[*i*−1] is alnum, insert `*` at *i*.
7. If *U* starts with `p` or `s` followed by an alnum other than `i` and `q`, insert `i*` at 2.
8. If *U* starts with `pi` followed by an alnum, insert `*` at 3. If it starts with `p*`, insert
   `i` at 2. For *U* = `pi` exactly (π typed alone) the byte tested is past the end, left over in
   the work buffer from earlier calls; in the original it was an alnum, so a lone π becomes `pi*`,
   which reads as π · 0 = 0, and the port does the same **[obs: AN-FP-03, π typed alone was
   accepted for the answer `p`, and so was `0`]**.
9. While *U* contains `p/`, `p)`, `p(`: insert `i` after the `p`. While it contains `)S` or `)s`:
   insert `*` after the `)`.
10. If *U* ends in `p` after one of `* + - /`, append `i`.
11. At each *i* below the length: a digit followed by `(` gets `*` inserted between.
12. If *U* ends in `P` or `p` after `*`, append `i`.

### Without `\evaluate`: comparing text

**[code 1070:0f80–1700]** *U* starts again from *T* (steps 5–12 are dropped). If *U* contains `/`
and *C*₁ contains no `(`, every `(` and `)` is deleted from *U*. Then for each *C*ₖ in order:

1. *U* and *C*ₖ are upper-cased, and the symbol pairs of step 5 are applied to *U*.
2. Brackets around a plain term are dropped from *U*: at each `(`, find its `)`; if every character
   from the second one inside up to the last one inside is alnum, and the character before the `(`
   is not a letter, delete both brackets (`(5)` → `5`, `(-5)` → `-5`, but `x(2)` and `(2+3)` stay).
3. In *C*ₖ, each `S(` becomes `SQRT(`.
4. In *U*, up to six times: at the first `((`, if its inner bracket is followed by `^`, one
   character, then `)`, delete the outer brackets (`((x)^2)` → `(x)^2`).
5. In *C*ₖ, a `P` not followed by `I` gets `I` appended after it; an `S` after a digit gets `*`
   before it. In *U*, each `S(` becomes `SQRT(`. In both, a digit followed by a letter gets `*`
   between them.
6. In *C*ₖ, `{` becomes `(` and `}` becomes `)` (over the first characters only, as many as *U*
   has), and every `\` is deleted. In both, each `PI` becomes `P`. A trailing `*` is deleted from
   both.
7. The answer is right if *U* equals *C*ₖ, or if the two are equal as functions (below).

If no *C*ₖ matches, the answer is wrong.

**Equal as functions** **[code 1070:04f1]**: only if *C*ₖ contains a variable letter (`A B C M X Y Z`,
either case; which of the two strings is tested is inferred from the call **[unconfirmed]**). For
*v* = 0.1, then *v* + 0.09221 (rounded to `Real` each time) while *v* ≤ 1.3 (14 values):

1. *v* is written with two decimals (`0.10`, `0.19`, …).
2. If both strings start with the same variable letter and both contain `=`, everything up to and
   including the first `=` is deleted from both (`Y=2X+1` → `2X+1`).
3. In each string: a `)` followed by a digit or variable letter gets `*` between; a digit or
   variable letter followed by `(` gets `*` between; `)(` gets `*` between.
4. Every variable letter is replaced by the text of *v* (all variables get the same value).
5. Both strings are evaluated (errors ignored, an unreadable value is 0), each value is written with
   four decimals and read back, and the two must be equal.

The strings must agree at all 14 values.

### With `\evaluate`: comparing values

**[code 1070:1700–2950]** *U* (after steps 5–12) is rewritten further: `,` becomes `.`; `*p*` becomes
`*pi*`; `s(` becomes `sqrt(`; `**` becomes `*`; `pi` becomes `3.1415926`; a digit followed by `(`
and a `)` followed by a digit get `*` between, and `)(` becomes `)*(`. It is evaluated; an error
shows the message box and ends the check.

Each *C*ₖ in order is rewritten the same way (first `s(` → `SQRT(`, `,` → `.`, and `*` before a
`P`, `S`, `p` or `s` that follows an alnum or `|`; then steps 7–11 above, without the `q` exception
in step 7; then the further rewrites), evaluated, and compared with the typed value: the answer is
right if the two `Real`s are equal, bit for bit. So `2/4` matches `1/2`, but `0.333` does not match
`1/3`, and `s(2)/2` against a typed `1/s(2)` depends on the last bit of each.

If no *C*ₖ matches, the answer is wrong.

### The three interval answers

Typed through the formula editor in the original under Wine, they behave as the port predicts
(`pit-tool check`) **[obs: work/m5i, the exercise compared by its question text, since the chooser's
pick is random]**:

- **FU-LO-10 #2** (`PIT-L3.RES`, answer `<3/2,4)`): cannot be answered right. *C*₁ has no `(`, so a
  typed `/` deletes every bracket from *U*; `<3/2`, Right, `,4)` and `<1.5,4)` were both "źle!",
  the points went 12 → 9 → 6 and closing gave "Ocena za zadanie - niedostateczny".
- **KWA5 #1** (`PIT-LM.RES`): `<-2,1/2`, Right, `)` is "źle!" (the `/` rule again); `<-2,0.5)` is
  "Odpowiedź poprawna".
- **WYK7 #0**, question 6: `(2/3`, Right, `,1)` is "źle!"; `<2/3`, Right, `,1>` is "Odpowiedź
  poprawna", and the window goes on to the first question not yet done, with an empty field.

The `/` key leaves the cursor in the denominator, so Right is needed before the rest; ‹ and › are
≤ and ≥.

A correct answer that is a bare `p` reads as 0 (`P` is no number or function), so with `\evaluate`
any typed answer worth 0 matches it, `0` included **[obs: the first exercise of AN-FP-03, "Odpowiedź
poprawna" for `0`]**. The content's answer `p` in AN-FP-03 is meant as π; the original accepts π
there only through the lone-π rule of step 8.

## The answer field

The answer is not typed into a text box but into a small formula editor (segment 1070) whose text
is the markup the check above reads **[code]**. The port implements it in `pit::AnswerField`
(`core/src/answerfield.cpp`); `pit-tool type` replays keys on it, and `--screen exercise --type`
draws the result in the answer window. The rules below were read from `AnswerField_Key` 1070:48d5,
the repaint 1070:6427 and the layout entry 1078:0177 **[code]**, and replayed against nine Wine
screenshots of the original with identical results **[obs: `work/m5e`, e1-e9]**.

### Text, glyphs and the cursor

- The text is a Pascal string (+0xab) that starts as `||` and is reset to it when the next
  question is shown (1070:02bc, 1030:71e7, 1030:7f07). `|` marks an empty slot; step 4 of the check
  deletes it.
- The cursor (+0xa7) counts **glyphs**: the bytes of the set at 1070:487b (space `( ) * + , - . /`,
  digits, `< = >`, `A B C M N T X Y Z m |` and the bytes A4 A5 B5 C6 C8 EB). A key is inserted right
  after the glyph the cursor stands on.
- **Repaint** (after every operation): the text is rewritten by the maths preparation
  ([render.md](render.md#preparation)) *without* its substitution table (`xt{` spaces, `_`, `\ `,
  spaces and `|` removed; `|` put back before `\` or `}` after the set; the whole wrapped in `|`;
  `{}` → `{|}`, `}}` → `}|}`; `|` around `* + - / < = >` A4 B5; `{\` → `{|\`, `}\` → `}|\`). Then, if a
  `T` or `N` is anywhere in the text, it becomes `|T|` or `|N|` (yes, *tak*, and no, *nie*); the scan
  runs from the end over a buffer that still holds the old bytes past the new length, which the port
  reproduces. Then the text is laid out at *x* = 20, cell top 100, in **editor mode**, and the cursor
  is clamped to the number of stops − 1 **[code 1070:6427, 1078:0177]**.
- **Editor mode** of the maths layout: `A B C D X Y Z` are drawn in lower case; `T` and `N` are the
  bitmaps YES_B and NO_B (34 × 16, "Tak" and "Nie") at (*x*, *y* − *r*), and *x* += 35. A **cursor
  stop** is recorded, in drawing order, for each drawn character other than a space and for each
  slot `|`: (char *x* + 3, *y* − *r* + *h*(font) − 2) (for `T`/`N` after the *x* += 35); in the base font
  that is cell top + 14 **[code 1078:0fb8]**.
- The **cursor** is an XOR rectangle (*x* − 2, *y*) to (*x* + 5, *y* + 2) with a white pen and brush at
  the cursor's stop, drawn while the field has the focus; the blink handler 1070:2957 flips a phase
  flag and XOR-draws it again, or invalidates its box when the field has lost the focus **[code
  1070:6427, 1070:2957]**. What calls the handler and how often is **[unconfirmed]** (the port
  blinks every 500 ms).
- The field's client area is the answer window's (389 × 184): a grey band from (−1, 0) to
  (*w* + 2, 52), white from (0, 51) to (*w*, *h*) **[code; obs]**.

### Keys

- Accepted keys **[set 1070:489d]**: `( ) * + , - . /`, digits, `< = >`, `^`, the letters
  `A B C D G I M N O P T U X Y Z` in either case, and the bytes A4 and B5. Other keys do nothing.
- Letters are stored upper-cased, except these, which store a symbol byte **[1070:48bf-48cb]**:
  `M` → `m`, `I` → A5 (∞), `U` → C8 (∪), `P` → EB (π), `G` → B5 (≥), `D` → A4 (≤), `O` → C6 (∅).
  So π reaches the check as EB, which step 5 turns into `pi`.
- Every key moves the cursor one stop on; `/` one more, and `* + - < = >` `D G d g` two more (past
  the slots the repaint puts around them). So typing `-P/16` leaves the cursor before the `/`, and
  the digits go in front of it: the field shows `- π / 61` and is judged as that **[code; obs]**.
- `^` works only when the glyph is an operand and the character before it is an operand without a
  `^` before it: `^` is then inserted before the glyph and a slot after it, and the cursor does not
  move. Otherwise `^` does nothing **[code]**. The power button sends `^` (1070:4127).
- **Fit:** after a key the formula is measured (*W*, *H*, *U*). If *U* > 50, *W* > width − 20,
  *H* > height − 50 or 100 − *U* + *H* > height, the text is restored and the program beeps
  (`MessageBeep` 0x30); the cursor is *not* restored **[code]**.
- **Delete** (VK 2E, sent on as 0x222): a `/` after the glyph goes first; then an operand with `^`
  before it loses both; an operator becomes a slot and the cursor moves back one; a slot after an
  operator goes with it and the cursor moves back two; any other glyph but `{ | }` is deleted
  **[code]**.
- **Backspace** (only when the cursor is not 0), on the character before the cursor position: a `}`
  closing a `\frac{…}{…}` or the first position inside a `\sqrt{` removes the whole structure and
  puts the cursor on the glyph before it; an operand after `^` loses both; an operator becomes a slot
  (cursor − 2); a slot after an operator goes with it (cursor − 3); any other character but `{ | }`
  is deleted (cursor − 1) **[code]**.
- **Arrows** (the key-down handler 1070:47e8 sends VK + 500 as characters): Right and Left go to the
  nearest stop to that side within 7 pixels vertically (Right only when not on the last stop, Left
  not on the first); Up and Down go to the nearest stop in that direction within 10 pixels
  horizontally, or failing that to the stop in that direction closest sideways **[code]**. F1 opens
  the help; Return is OK (0x43c) **[code]**.
- **Mouse** (1070:3393): the first stop whose box *x* − 2 … *x* + 5, *y* − 8 … *y* + 2 contains the
  point; elsewhere nothing changes **[code]**.

### Buttons

The answer window's keys, left to right (bitmaps FRAC, SQRT, PT, D25001-D25008 with D251xx pressed,
CLEAR; [ui.md](ui.md#the-exercise-window)):

| Key | Effect |
|---|---|
| a/b | Inserts `\frac{|}{|}`, cursor + 1 (into the numerator); at most six fractions, then a beep. A failed fit restores the text and moves the cursor back one **[code 1070:4189]**. |
| √ | Inserts `\sqrt{|}` the same way, at most six **[code 1070:44c3]**. After a digit the cursor stays on the slot before the root **[code]**. |
| □ⁿ | `^` **[code 1070:4127]**. |
| π ∞ ∪ ∅ ≤ ≥ T N | The characters `p i U o d g T N` **[code 1070:034a-046a]**. |
| C | The text becomes `||`; the cursor is kept and clamped by the repaint, so after a fraction the next one lands where the old cursor was (in e4 the new fraction got the denominator) **[obs]**. |
| OK | Checks the answer ([checking an answer](#checking-an-answer)). |
| book | The help topic `OkOdp`, as F1 ([help.md](help.md#the-topics-each-window-asks-for)). |

- After a wrong answer that leaves the question open the field keeps its text, and new keys are
  added to it (`9`, wrong, `9` gives `99`); the C button clears it **[obs]**.
- In teacher mode (DS:422f) a button fills the field with the first correct answer (1070:2bae).
- The buttons' tips are in [ui.md](ui.md#tips).

## Points and score

Per question the exercise window keeps the points still to be had ("Do uzyskania *N* pkt"), which
start at the question's `\points`, and a *done* flag (1030:e336) **[code]**. The `\points` and
`/W/` numbers are kept in a byte (the low 8 bits of `Val`) **[code 10b8:0d55, 0e09]**.

- **Hint**: each click on *Wskazówka* reveals a page ([hint pages](#hint-pages)) and lowers the
  points by its cost *N*, not below 0 (message 0x4d2, 1030:96fe) **[code; obs: 3 → 1 after
  `\lose 2`; 5 → 4 → 2 → 1 over FU-TR-09's three pages]**.
- **Right answer** (1030:71ea): a box "Odpowiedź poprawna." (title "Informacja") **[code; obs]**; the question is
  done with the points it has left; four lines are appended to its text: `\textcolor 0,0,128`, a
  space, "Odpowiedź udzielona prawidłowo:" and ` $`*T*`$ ` (*T* the typed answer).
- **Wrong answer** (1030:7f0a): with *P* the points left and *W* the question's `/W/`:
  - if *P* − *W* ≥ 1: *P* becomes *P* − *W*, a box "źle!" (sic, lower case), and the question
    stays open **[obs: 3 → 1 pkt with `/W/` 2]**. With no `/W/` (*W* = 0) a wrong answer costs
    nothing and can be retried forever.
  - otherwise: *P* becomes 0, the question is done, a box "Bardzo źle!", and the lines
    `\textcolor 128,0,0`, a space, "Odpowiedź udzielona błędnie:" and ` $`*T*`$ ` are appended
    **[code; obs for the box]**.
- After a question is done, the window shows the first question that is not done, counting from the
  first, not from the current one. When every question is done the exercise ends **[code]**.

**Score** (1030:8dc6): *total* is the sum of `\points`; *earned* is the sum of the points left on
the done questions, but it is 0 when the exercise was failed (below), and also when the exercise has
`\globalexit` and ended any other way than by finishing every question. The percentage is
Round(*earned* / *total* · 100), computed by the 8087 at 64-bit precision and rounded to the nearest
integer, ties to even (FISTP, 1128:11d8): 23 of 40 gives 58, 59 of 200 gives 29 (the quotient is
29.4999…), 1 of 8 gives 12 **[code]**. Observed in Symetria (3 points, `/W/` 2, one question): right
at once 100 %, wrong then right 33 %, wrong twice 0 %, each shown as "Poprzedni wynik" and "Wynik"
**[obs]**. It is stored per exercise in the student's results
([results.md](results.md)). A total of 0 would divide 0 by 0, which the original does not guard; no
exercise has one (all 3331 questions carry a positive `\points`) **[data]**, and the port gives 0.

**Leaving early** (1030:6ce5 closes the window): the window keeps a flag at +0x96, cleared when it
opens and set by a revealed hint, a wrong answer or a right answer (1030:96fe, 7f0a, 71ea)
**[code]**. Closing the window (the toolbar's *Wyjście* button, 0x456) before every question is
done:

- with the flag clear, the window just closes and no result is stored **[code; obs: Rozwiązane
  stays 0 %]**;
- with the flag set, the window ends through 1030:7030. An exercise with one question or with
  `\globalexit` shows the box "Ocena za zadanie - niedostateczny" (an information icon) and ends as
  failed (0x32), scoring 0 **[code; obs: after one wrong answer, and after one revealed hint, in
  Symetria; the chooser then shows "Poprzedni wynik: 0 %" and Rozwiązane counts it]**. Any other
  exercise ends with 0 and no box, keeping the points of its done questions **[code]**; only 15
  exercises are of that kind, all in test files (PIT-PE `!ALG`, `!GEO`, PIT-LM `TEST-ALG`,
  `TEST-GEO`) **[data]**, and in test mode the window ends with 0x58 instead **[code]** ([tests.md](tests.md)).

### Hint pages

The hints window pages a question's help lines like this **[code: `HelpPages_Prepare` 1030:2ef6,
`HintsPage_Reveal` 1030:419d, `HintsWin_NextHint` 1030:2dd3]**:

1. A `[NX]` in the first line is dropped with that line.
2. A page runs from where the last one stopped up to and including the next line containing
   `[NX]`, or to the last line.
3. If any line contains `\firstfree`, the first page is shown when the window opens, at no cost.
   Otherwise the window opens empty.
4. Each click on *Wskazówka* reveals the next page and costs the sum of the `\lose` amounts on
   the lines of that page. So a `\lose` written after a `[NX]` prices the page that follows it.
   A `\lose` amount is the rest of the line after its first 5 bytes, spaces taken out, read with
   `Val` and kept in a byte; the sum is a byte too.

Revealed pages are kept per question while the exercise is open. Reopening the hints window shows
them again without charging (`HintsWin_Setup` 1030:290b) **[code]**. Whether the button stays
active after a page that ends the help with `[NX]` (a click would then cost 0 but still count as
touching the exercise) is **[unconfirmed]**.

### Replaying a run

`pit-tool score <folder> <archive>/<member>#<n> event…` applies `hint:Q`, `answer:Q:TEXT` and
`leave` in order and prints what the original shows after each, then the end and the score. The
answer text is what the field holds when OK is pressed: after a wrong answer the field keeps its
text and new keys are added to it. Checked against the original under Wine (FU-TR-09, the
exercise with sin α = ½), event by event **[obs]**:

```
answer:1:1             "źle!", do uzyskania 3 pkt
answer:1:160,300       "źle!", do uzyskania 1 pkt
hint:1                 \lose 1, do uzyskania 0 pkt
answer:1:160,30060,240 "Bardzo źle!", question 2 shown next
leave                  "Ocena za zadanie - niedostateczny", 0 %
```

and, clearing the field with C between answers:

```
answer:1:1             "źle!", do uzyskania 3 pkt
answer:1:30,150        "Odpowiedź poprawna", 3 pkt; question 2 shown next
hint:2                 \lose 1, do uzyskania 4 pkt
answer:2:120,300       "Odpowiedź poprawna"; the exercise ends, 7 of 10: 70 %
```

"Do uzyskania" in the exercise window changes only after the box is dismissed **[obs]**.

The port: `core/include/pit/scoring.hpp` (`ExerciseScore`, with `leave()` for leaving early; `x87_percent`; `hint_paging`).
