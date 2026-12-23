# Rendering

How Pitagoras 2000 lays out and draws its text pages and the `$…$` maths inside them, written down as
rules for `core/src/mathlayout.cpp` (layout) and `app/` (painting). Evidence labels as in
[PLAN.md](PLAN.md); Ghidra names in [re-notes.md](re-notes.md). Which lines are text and which are
commands is in [markup.md](markup.md).

All sizes are device pixels of the original's 640×480-era window, with y growing downwards. A
**position** (x, y) is the top-left corner of a character cell, as `TextOut` uses it.

## Fonts

Created at start-up (`App_Startup`, 1000:63e0 onwards) with `CreateFont(height, width, …)`, so
every size below is in pixels **[code]**:

| Role | Face | Height × average width | Charset |
|---|---|---|---|
| text (*base*) | Arial CE | 16 × 6 | ANSI |
| small (exponents, indices) | Arial CE | 14 × 5 | ANSI |
| symbols | PitagorasSymbol | 19 × 7 | symbol |
| other UI fonts | Arial CE 16 × 6 (plain, bold), Courier New 17 × 8 | | |

PitagorasSymbol ships with the original as `PIT-SMB.TTF` **[data]**: a symbol-encoded TrueType font
whose glyphs sit at U+F020–F0FF, so the byte *c* is the code point U+F000 + *c*. The port loads it from
the user's folder. Arial CE is Arial with the Central European code page; the port asks for Arial
and falls back to a metric-compatible face (Liberation Sans, Arimo). Text bytes are CP1250.

**Size and width** **[obs, Wine 10 with the user's Arial; relay traces of three pages]**. The
traced advances fit this rule, which is how Wine 10 maps `CreateFont` onto a TrueType font
(read from Wine's `win32u/freetype.c`, not from the program). The OpenType specification defines
the tables it uses:

1. **Pixels per em.** If the font has a `VDMX` table: in the group for the 1:1 aspect ratio, the
   record whose yMax − yMin equals the height, or else the last record below it. Otherwise
   round(unitsPerEm × height / (winAscent + winDescent)), less one if that overshoots the height.
   Arial: 16 → 13, 14 → 11 (VDMX); PitagorasSymbol: 19 → 15.
2. **Ascent** (the baseline below the cell top): that record's yMax, or round(winAscent × ppem /
   unitsPerEm). Arial 13 and 11, PitagorasSymbol 15.
3. **Advance** of a glyph: its `hmtx` advance scaled to ppem in 26.6 fixed point and rounded,
   then rounded to whole pixels (half up). This is FreeType's hinted advance with its v40
   interpreter, which leaves advances unhinted; it is not the `hdmx` value, which differs for
   24 Arial characters at 13 px (`Z` is 8, not 7) and for 64 at 11 px.
4. **Width.** The advances, and the glyphs, are scaled by *width* / tmAveCharWidth, where
   tmAveCharWidth = round(xAvgCharWidth × ppem / unitsPerEm). For all three fonts that ratio
   is 1 (6/6, 5/5, 7/7), so the program's widths change nothing.

The line heights the layout uses are the requested cell heights in the table, not Wine's
tmHeight: for PitagorasSymbol at 15 ppem Wine would report 15 + 3 = 18, but the traced line tops
around symbols fit 19 **[obs: relay traces of Trojkat, Nierownosci and 5TAS-01; Wine's tmHeight
from the rule above, not traced]**. The port keeps 19.

With this rule every text draw of the textbook pages Trojkat (837) and Nierownosci (842) and of a
question of 5TAS-01 lands at the traced position, maths included. The glyphs are drawn aliased:
Arial's `gasp` table asks for no grey levels from 9 to 16 pixels per em, so no smoothing applies
at these sizes, and the port draws text without anti-aliasing. That Windows 9x gives the same
ppem and advances is **[unconfirmed]**. An earlier rule (glyphs stretched to an em of
6 × 2048 / 904 = 13.59 px, advances from `hdmx` at 13 px) matched most rows but missed 24
characters.

Below, *h(f)* is the height of font *f* (the height `GetTextExtent` reports: 16, 14 and 19), and
*w(f, c)* the advance width of byte *c* in font *f*.

## Text lines

`TextPage_Paint` (1030:4622) draws a page line by line from a current y, starting at the page's
top **[code]**. For a text line ([line class](markup.md#line-classes) `text`):

1. A `_` at the start of the line, and a `_` after a character that is not a letter, digit or `}`,
   becomes a space.
2. A line containing `\cr` is drawn empty (it still takes a line).
3. **Measure.** *up* = 3 and *height* = *h*(base) + 4 = 20. Each `$…$` segment is laid out (below)
   at the line's position; *up* = max(*up*, segment *U*), *height* = max(*height*, segment *H*).
4. **Draw** at y + *up*: from the left margin, every character outside `$…$` is drawn on its own in
   the base font at the current x, then x advances by its width; each `$…$` segment is laid out and
   drawn at the current x, then x advances by its *W*.
5. The next line starts at y + *height*.

So plain lines are 20 px apart, and a line with a fraction grows above and below **[code]**. There
is no line wrapping: the authors broke lines by hand **[data]**. A `$` without its partner stops
the original with a message box **[code]**; the content has none **[data]**.

Other line classes and their effect on y **[code]**:

| Line | Effect |
|---|---|
| `[NX]` | y += 10, a 1 px rule across the page, y += 10 **[code 1030:54b7–5598]**. A page object with flag +0x8d set skips the rule but keeps the 20 px; which windows set it is **[unconfirmed]** (the textbook and the hints window do not: their rules are in the relay traces). The hints window ("Wskazówki") draws the same rule after the last revealed line, where the next hint page would start: for 7SYM-01 at y = 216, 10 px below the last line **[obs: relay trace; code: the line index reaching the revealed count takes the same branch]**. The rule runs to the window's width (389 px in the hints window). Before the first rule, when a further condition holds (local 0xfc0b), the original adds 20 px and draws something from DS:1764 38 px above; what that is **[unconfirmed]** (not in the traced pages). |
| `.play` | Becomes an entry in the sound list ("komentarz N"); the line is emptied into an empty text line (20 px) and y −= 14, so it takes 6 px, and an empty line right after it gives back 14 too **[code; obs: an example's solution page starts 6 px lower, [textbook.md](textbook.md#example-mode)]**. In the data every `.play` is followed by a text line **[data]**. |
| `.textcolor r,g,b` | Text colour for the rest of the page; takes no height. |
| `.ex code` | Sent to the parent window (message 0x709), then the line is emptied and goes on as an empty text line: it takes a line (20 px) **[code 1030:4b2b–4bd1; obs: the textbook page starts one line down]**. |
| `.bankpic`, `.respic`, `.controlpic` | The bitmap is loaded, then the line is emptied the same way and takes a line **[code 1030:4bd1–4c96]**; unused in the content. |
| `\inside` | Takes a line (20 px) before the picture block it starts **[obs: relay trace of the textbook, the block's line top is 20 px below the line above]**; that a lone `\inside` (hints, followed by text or `\lose`) does the same is **[unconfirmed]**. |
| picture lines | Without `\inside`, collected for the [hint pictures](#hint-pictures) and take no height; with it drawn in place ([pictures](#pictures)). |
| empty line right after a drawn picture | Takes no height **[obs: textbook topics Trojkat and Nierownosci, relay trace]**. A text line there takes its usual height (Funkcja_liniowa). Which code does this is not found yet. |

## Maths

A `$…$` segment goes through a **preparation** pass once (`Math_Draw` 1078:0617 and
`Math_Measure` 1078:0ab1 do the same steps), then **box layout**, which calls itself for fractions,
roots and groups (`Math_Box` 1078:0fb8) **[code]**.

### Preparation

Applied in this order to the segment's bytes **[code]**:

1. Inside `\text{…}` (anything after `xt{` up to the next `}`), spaces become a *text space* (byte F2).
2. `_` becomes a *subscript* marker (byte C7), except after `rt` (so `\sqrt_3` keeps it).
3. Each `\ ` (backslash, space) becomes a *spacer* (byte DE, then a space).
4. All spaces are deleted, then all `|` are deleted.
5. The substitution table (1130:21f4, 40 entries of `string[11]` name, `string[10]` replacement) is
   applied entry by entry, in table order, each replacing every occurrence. Replacements use symbol
   codes (below) and `|`, which acts as a space from now on:

   | Name | Becomes | Name | Becomes |
   |---|---|---|---|
   | `\ldots` | `...` | `\cdot` | `|·|` |
   | `\Circle` | `|°|` | `\geq`, `\ge` | `|≥|` (B5) |
   | `\leq`, `\le` | `|≤|` (A4) | `\pi` | π (EB) |
   | `U` | ∪ (C8) | `\bigl(` | big left parenthesis (FA) |
   | `\infty` | `|∞|` (A5) | `\Delta`, `\delta` | Δ (D2) |
   | `\quad` | five spaces | `\cap` | ∩ (F7) |
   | `\rightarrow` | → (AE) | `\leftarrow` | ← (AC) |
   | `\gamma` | γ (F9) | `\atp`, `\btm` | cancel marks (`\` 91, `\` 92) |
   | `\alpha`, `\Alpha` | α (DD) | `\int` | integral (C1) |
   | `\in` | ∈ (CE) | `\{`, `\}` | braces (D7, D8) |
   | spacer (DE) | `|` | `\vec` | `\V` |
   | `\neq` | `|≠|` (F4) | `\cup` | `U|` |
   | `\beta` | β (CC) | `\setminus` | `\` (F1) |
   | `\Omega` | Ω (F0) | `\Sigma` | Σ (EF) |
   | `\vln` | vertical line (E3) | `\not` | `,|nie jest` |
   | `f'` | `f '` | | |

   Consequences **[code]**: every capital `U` in maths is a union sign, while `\cup` ends up a plain
   `U`; `\delta` draws Δ; `\le` is replaced before `\leftarrow`, so `\leftarrow` draws `≤ftarrow`;
   the later duplicates (`\alpha`, `\Alpha`, `\ `) never match. `\quad` and `\not` bring back spaces.
6. A `|` is inserted before every `\` or `}` that follows one of
   `( ) * + , - . / 0–9 < = > A B C M N T X Y Z m {` or the codes A4 A5 B5 C6 C8 EB.
7. A `|` is added at both ends.
8. `{}` becomes `{|}` and `}}` becomes `}|}`.
9. Each of `* + - / < = >` and the codes A4 (≤) and B5 (≥) gets a `|` on both sides.
10. `{\` becomes `{|\` and `}\` becomes `}|\`.

If the segment contains `\atp`, its *U* and *H* grow by 25 after layout.

### Boxes

Laying out a string at position (x, y) with a *base* and a *small* font yields its width *W*, its
height *H*, and *U*, how far it reaches above y **[code]**. *U* starts at 0 and *H* at *h*(base).
Before the characters are read, a box rewrites its own string:

- `\bigr)` becomes the big right parenthesis (FB), deleting a `|` just before it;
- `\text{…}` loses the command and its braces, keeping the content;
- `\frac` → fraction, `\fraq` → fraction without a bar, `\sqrt` → three spaces and a root;
- with `\atp` in it, every `||` becomes `|`;
- a string ending in `(`, `^` or `}` gets a trailing space.

Then each character in turn, x moving right. *r* is the current raise (0 except for a one-character
exponent or index) and *s* the symbol-font raise of the previous character (2 or 0):

| Construct | Layout |
|---|---|
| plain character | Drawn at (x, y − r) in the base font; x += its width. `|` and the text space draw a space; `–` (CP1250 96) draws `|`. Only drawing turns `|` into a space: when measuring (a fraction's parts, a script group) x advances by the width of `|` itself, narrower than a space in Arial **[code 1078:2ee6, 2efe, 36dd; obs: a fraction of digits is 1 px narrower than with a space]**. |
| symbol code | Drawn in PitagorasSymbol at (x, y − r − 2), after the mapping below; x += its width there. |
| `·` or `*` before a `|` | A filled 2 × 2 square with its top-left corner at (x, y − r + 7); x += the width of the character. |
| `^c` | `c` in the small font with r = ⌊h(small)/2⌋ − 3. H ≥ 20, U ≥ 7. |
| `_c` | `c` in the small font with r = −⌊h(small)/2⌋ − 2. H ≥ 26, U ≥ 7. |
| `^{g}` | H ≥ 20, H ≥ 15, U ≥ 7, x += 5. *g* is laid out with the small font as both fonts, at (x, y − r − s + 12 − (H_g − U_g)). U becomes U_g if that is larger; otherwise, for the first such exponent in the box, U += U_g. H ≥ H_g + 3. x += W_g. |
| `_{g}` | H ≥ 26, H ≥ 15, U ≥ 7, x += 2. *g*, with its `|` removed, is laid out with the small font at (x, y − r − s + 5). U ≥ U_g, H ≥ H_g + 3, x += W_g. |
| `\frac{a}{b}` | *a* and *b* (`|` if empty) are measured. Let t = H_a + H_b − h(base) + 5; if t is larger than the previous fraction's t in this box (initially 0), H += t and U += H_a − 3. The wider of the two sets the width *M*; the other is centred, shifted right by ⌊(M − its width)/2⌋. *a* goes at y + 6 + U_a − H_a, *b* at y + 8 + U_b, with no raise. With a bar: if M < 5, M += 3; a 1 px line from (x, y + 8) to (x + M − 2, y + 8), end excluded. x += M. |
| `\fraq{a}{b}` | As `\frac`, without the bar (determinants and matrices). |
| `\sqrt{g}`, `\sqrt_n{g}` | Index n is `2` unless given (one character). *g* is measured. A 1 px polyline: (x−12, y+H_g−r−U_g−8), (x−8, same), (x−5, y+H_g−r−U_g−1), (x−2, y−r−U_g), (x+W_g+2, y−r−U_g), (x+W_g+2, y−r−U_g+4). An index other than `2` goes in the small font at (x−12, y+H_g−r−U_g−20), where the tick starts **[code; obs: Wzory skróconego mnożenia in the advanced scope, work/m6s/root.png]**. *g* is drawn at (x, y). If H < H_g + 2: H = H_g + 2 and U = U_g + 2. x += W_g + 6. The three spaces before the root give it room. |
| `\vec{g}` | x advances over the characters of *g* (base font). A 1 px arrow at y − r − 2 from the old x to the new, with a head to (x−3, y−r−5) and (x−4, y−r+1). *g* without `|` is drawn at (old x, y − r). H ≥ 25, U ≥ 6. |
| `\atp{n}` | A cancel mark over the character before it: let *k* be how many characters back the last character other than space and `|` is, plus one; *x′* = x − 5k + 4. Symbol AF at (x′, y − r − 19 − e), *n* in the base font at (x′, y − r − 29 − e), where *e* = 12 if the cancelled thing is a root group (`\S…{…}`), else 0. x does not move. |
| `\btm{n}` | The same below: symbol AD at (x′, y − r + 15), *n* at (x′, y − r + 29). H ≥ 50. x does not move. |
| `\bigl(` (FA) | Symbol E6 at (x, y−r−7) and E8 at (x, y−r+6). x += width of FA. H and U do not change **[obs]**, although the code raises H to 25 and U to 12 here **[code 1078:3333–334e]** (see below the table). |
| `\bigr)` (FB) | Symbol F6 at (x, y−r−7) and F8 at (x, y−r+6). x += 2 + width of FB. H and U do not change **[obs]**; the code raises H to h(symbol) + 6 and U to 4 **[code]**. |
| `\int` (C1) | Symbol F3 at (x+3, y−r−7) and F5 at (x−2, y−r+6). H ≥ 35, U ≥ 18. x += width of C1. |
| `\vln` (E3) | A 1 px vertical line from (x+3, y−r) to (x+3, y−r+18). x += width of E3 in the base font. |

The big brackets' H and U: the original's lines with `\bigl(` … `\bigr)` are laid out as if the
brackets set nothing. In *Obliczenia liczbowe* the line `$\bigl(\frac{a}{b}\bigr)^2=…$` has its text
at 47 below its top and is 95 high, the same as the line without the brackets (with them the rule
gives 59 and 104); in the hints of `PIT-L3.RES/FU-PO-02.EXF` the line `$\bigl(2^x \bigr)^{-1/3}.$` is
20 high, as `$(2^x)^{-1/3}.$`, and not 25 **[obs: relay trace of the textbook at 1024 × 900, the
rule of the hints page, work/m6y]**. Why the code's minimums do not reach the line is
**[unconfirmed]**: perhaps the line is measured by a pass that skips the character branch. `\int`
(C1) is in the same branch; whether its minimums count is **[unconfirmed]** (the port keeps them).

"H ≥ n" means H = max(H, n). The raise *r* is 0 except for the one character right after `^` or
`_`, which may also be one of the special characters in the table.

Symbol codes are the bytes A4 A5 AC AE B5 C5 C6 C8 CC CE D2 D7 D8 DD EB EF F0 F4 F7 F9. Before
drawing, some move to the font's Greek letters: F0→W (Ω), EF→S (Σ), F4→B9 (≠), F7→C7 (∩), B5→B3 (≥),
A4→A3 (≤), CC→b (β), C5→a, DD→a (α), D7→{, D8→}, D2→D (Δ), EB→p (π), F9→g (γ) **[code]**. The text
space F2 draws a space and F1 draws `\` in the base font.

Six commands in the content match nothing: `\circ`, `\,`, `\cos`, `\sin`, `\.` and `\8`. They are
drawn as their characters, backslash included **[code]**.

The answer window uses the same layout with one more mode (letters for multiple choice, `T`/`N`
drawn as yes/no bitmaps). That belongs to M4.

## Pictures

### The block

On a text page, a picture is a run of consecutive lines that start with `\`, ended by the first line
that does not, or that contains `\los` (`\lose`) **[code TextPage_Paint 1030:50c1–51bf, string
1030:45be]**. The markup reader marks them as `picture` lines after an `inside` line
(`docs/markup.md`). The block starts at the `\inside` line itself, so that line counts. A block of one
or two lines is skipped; only longer blocks are drawn (no block in the content has only one or two
picture lines, so the port, which counts picture lines only, draws the same)
**[code 1030:51d8]**.

The page draws a block in two passes **[code 1030:51e2–5379]**:

1. A flag (DS:3a9e) is set that moves every `\window` to the page's left edge (below).
2. A measuring twin of the interpreter (1068:823c) runs on a scratch DC. It maps the same points
   and returns *d*, the smallest |Y − *y*| over every y it maps, where *y* is the page's current
   line top (20000 if it maps none) **[code 1068:74dd, 1068:7133]**. That the twin maps exactly the
   points the interpreter maps is **[unconfirmed]**.
3. `Picture_Draw` (1068:1572) runs with the line top *y* − *d*, so the picture's topmost mapped
   point lands on the current line.
4. The clip region is reset, and the page moves down by *h* − 6, where *h* is the largest window
   height of the block (DS:3a9c, below; 16-bit arithmetic, so a block without `\window` moves the
   page up by 6). When the page object's byte +0x8d is set, it moves by |maxY − *y*| + 17
   instead, where maxY is the largest mapped y (or the window bottom once axes are drawn). The
   help window's constructor (1030:5dc3) sets that byte from its flag argument, which is also what
   titles the window "Podręcznik": so the textbook uses the second rule, the hints ("Wskazówki") and
   solutions ("Rozwiązanie zadania") the first **[code 1030:5dc3, 1030:52fe–5341]**.

The page draws with the base font (Arial CE 16×6) selected, black text colour and a transparent
background **[code 1030:4674–46f2]**.

### The interpreter

`Picture_Draw` starts with the scale (1, 1), the text colour black, two 1-pixel black pens (solid
and dotted, `PS_DOT`) and the solid style chosen **[code 1068:1583–1625]**. For each line it removes
the trailing spaces, selects the stock black pen, and then tries, in this order, each keyword as a
substring (`\COLOR` and `\TEXTCOLOR` after upper-casing the line); the first that is found decides:
`\window`, `\COLOR`, `\TEXTCOLOR`, `\scale`, `\linefn`, `\text`, `\point`, `\dotted`, `\solid`,
`\draw`. Then, independently of that, `\axis` is tried; then, again independently, the first of
`\segment`, `\squarefn`, `\cos`, `\ctg`, `\ftrln`, `\twofn2`, `\tg`, `\sin`, `\powerln`, `\logln`,
`\cube`, `\cubeoversqr`, `\poly4`, `\poly6`, `\cls`, `\sqrbsqrt`, `\sqroversqr`, `\ellipse`
**[code 1068:1572–70e8]**. Other lines do nothing.

**Arguments [code 1068:00a2, 1068:02d5].** Argument *n* is the *n*-th comma-separated field of the
text after the line's first space. When the line has a `$`, the text is first cut at the `$`, its
spaces are removed and an `a` is appended. Fields are read as numbers by a parser shared with the
answer checker (1080:0904), whose rules are in [answers.md](answers.md#the-evaluator); errors are
ignored, so a field it cannot read is 0 up to where it stopped. The plots use fractions such as
`1/6` **[data]**. `s(3)` is not a square root to it (the answer checker rewrites `s(` before
evaluating, the picture code does not), so `\draw -8,s(3),8,s(3)` lies on y = 0 **[code; obs, answers.md]**. Integer arguments
(`\window`, colours) are the same fields as integers. Every pixel coordinate is rounded half to
even (`FISTP` in the default mode) **[code 1128:11d8]**.

**Numbers.** The interpreter keeps its numbers as Turbo Pascal 6-byte `Real`s: the parsed
arguments, the scale values a, b, c, d, the ranges rx, ry, the factors sx, sy and the plots'
variables. Storing an x87 result as a `Real` keeps 40 mantissa bits and adds the 41st bit, so it
rounds half up in magnitude **[code 1128:1172–11a7]**. Only the products and sums inside one
expression have the x87's full precision. This decides ties. With the window 3,0,63,9 on a page,
sx = 410/3 is stored slightly too large, so X(0.75) = 10 + 0.75 × sx lies just above 112.5 and
rounds to 113. With a double, sx is slightly too small and gives 112. The traced pages confirm
113 **[obs]**. The port rounds the same values the same way and computes the rest in doubles.

**`\window x1,y1,x2,y2`.** Left = 7·x1, right = 7·x2, top = *y* + round(7·y1·75/30),
bottom = *y* + round(7·y2·75/30). On a text page (flag DS:3a9e) the window then becomes:
bottom = *y* + (bottom − top), right = right − left, left = 10, top = *y* + 10, which shrinks it by
10 pixels in each direction. Last, if the line contains `n` (after its first `n` is removed), top
and bottom are *y* + 7·y1 and *y* + 7·y2, on a text page too **[code 1068:180d–1922]**. The largest right edge is recorded as the picture's
width. Then sx = |(right − left)/rx| and sy = |(bottom − top)/ry| with the ranges rx, ry of the
current scale (1 before any `\scale`). The clip region becomes the rectangle (left, top) to
(right + 4, bottom + 3). DS:3a9c keeps the largest |bottom − top| **[code 1068:16b4–1a40]**.

Every mapped point (both mappings below) with 0 ≤ X ≤ right also raises DS:3aa0 to X if larger,
and with 0 ≤ Y ≤ bottom raises DS:3aa2 to Y; both start at 0 **[code 1068:158e, 1068:0bb5–0bec,
1068:0c7d–0cb4, 1068:0738–076f, 1068:0847–087e]**. Only the picture pane uses them (below).

**`\scale a,b,c,d`.** rx = |a| + |c|, ry = |b| + |d|; sx and sy are recomputed with the current
window. The point (u, v) maps to X = round(left + |u − a|·sx), Y = round(top + |v − b|·sy)
**[code 1068:1be1–1e19, 1068:0bff, 1068:07b4]**. So (a, b) is the top-left corner, *v* grows
downwards when b < d, and values beyond a or b are mirrored.

**Axis mapping (`\linefn`, the axes) [code 1068:08c7, 1068:0438].** X' starts as the same
|u − a| formula, but is linear outside the range: if a < 0, then X' = left − (a − u)·sx for u < a
and X' = right + (u − b)·sx for u > c (the original uses *b* there, not *c*); if a > 0, then
X' = left − (u − a)·sx for u > a and X' = right + (c − u)·sx for u < c. Y' = top + |v − d|·sy,
with: if d < 0, Y' = top − (d − v)·sy for v < d and bottom + (v − b)·sy for v > b; if d > 0,
Y' = top − (v − d)·sy for v > d and bottom + (b − v)·sy for v < b. So *d* is at the top and the
usual mathematical orientation (y up) comes from b < 0 < d.

**`\COLOR r,g,b`** recreates both pens in that colour, but every `\draw`, `\linefn` and `\ellipse`
recreates them in black, and each line starts with the stock black pen, so the colour reaches no
drawing **[code 1068:1a43–1b3b, 2512–2566]**. **`\TEXTCOLOR r,g,b`** sets the text colour
**[code 1068:1b3e–1bde]**. **`\dotted`** and **`\solid`** choose the pen for later lines.

**`\draw u1,v1,u2,v2`:** MoveTo(X(u1), Y(v1)), LineTo(X(u2), Y(v2)) with the chosen pen, black
**[code 1068:24ee–2673]**. The dotted pen is `PS_DOT`; its pattern (on screen, under Windows 9x)
is **[unconfirmed]**; the port uses 3 pixels on, 3 off.

**`\point u,v`:** a filled black ellipse in the box (X − 2, Y − 2) to (X + 2, Y + 2)
**[code 1068:23a1–2495]**. A 4 × 4 ellipse fills as `.##.` `####` `####` `.##.`; the port fills ellipses
by pixel centres inside the inscribed ellipse, which gives that shape **[obs: the hints page of
7SYM-01]**.

**`\text u,v,s`:** *s* is the line after its second comma. Without `$` and `\` it is drawn with
TextOut at (X(u), Y(v)) in the text colour with a transparent background. Otherwise its first `$`
is removed, then every other `$`, and it is laid out as maths with its box top at (X, Y): measured,
then drawn at Y + U. The interpreter passes the page font as both the base and the script font, so
exponents in pictures are not smaller **[code 1068:20f6–239e]**.

**`\linefn a,b,c`** draws the axes (below), then, if b ≠ 0, the line a·x + b·y + c = 0 from
x = a′ to x = c′ (the `\scale` values a and c), in axis mapping, with the chosen pen, black
**[code 1068:1e1c–20f3]**.

**Axes [code 1068:0ccf]:** they stop the y extent tracking, record the window bottom as the
picture's height, and draw with the black pen: the y axis from (X′(0), top) to (X′(0), bottom); the
x axis from (left, Y′(0)) to (right, Y′(0)); arrow heads from (X′(0), top) to (X′(0) ± 4, top + 5)
and from (right, Y′(0)) to (right − 5, Y′(0) ± 4); the label `1` in the small font (Arial CE 14×5)
at (X′(1) − 3, Y′(0) + 2), transparent. If sx > 3, x ticks from (X′(v), Y′(0) − 2) to
(X′(v), Y′(0) + 2) for v = min(a, c), +1, … while v < max(a, c); if sy > 3, y ticks from
(X′(0) − 2, Y′(v)) to (X′(0) + 2, Y′(v)) for v = min(b, d) + 1, +1, … while v < max(b, d) + 1.
The tick values are converted to text but not drawn.

**`\axis`** draws a number line with the stock black pen: (left, Y(0)) to (right, Y(0)); `0` at
(X(0) − 3, Y(0) + 2) and `1` at (X(1) − 3, Y(0) + 2) in the page font; ticks from (X, Y(0) − 3) to
(X, Y(0) + 3) at u = 0 and u = 1 **[code 1068:2678–2818]**.

**`\segment [a,b)`:** `[` / `]` mark closed ends; one of each bracket is removed before the
arguments are read. A rectangle (X(a), Y(0) − 20) to (X(b), Y(0)) with the black pen and a black
`HS_BDIAGONAL` hatch, then at each end a circle in the box (X − 3, Y(0) − 3) to (X + 3, Y(0) + 3),
filled black if closed and white if open **[code 1068:281d–2b45]**.

**`\ellipse cx,cy,rx,ry[,a1,a2]`** (angles in degrees; with fewer than four commas, or both 0,
a1 = 0 and a2 = 360). If a2 < a1 the end is 2·a1 + a2, else a2 **[code: `FMUL 2.0`]**. The point
at angle t is P(t) = (X(cx + rx·sin(t°)), Y(cy + ry·cos(t°))), with sin and cos told apart by the
runtime's zero test **[code 1128:126d]**. With the solid pen: t = round(a1); repeat t += 1, then
LineTo(P(t + 90)) (MoveTo the first time) while t < round(end). With the dotted pen: the same
walk, but each step plots one pixel SetPixel(P(t − 90)) in the text colour, and every fifth step
instead jumps t by 3 more without plotting **[code 1068:6902–70e8]**. The solid and dotted arcs of
the same angles are therefore half a turn apart.

**`\cls`** does nothing **[code 1068:5d71]**.

### The picture pane

A question's `pictures` block is not drawn on a page: the exercise window's third toolbar button
(axes) opens a pane titled "Obrazki" with it **[obs]**. Its paint handler fills the client area
white (a stock-brush `Rectangle` 2 pixels beyond each edge) and runs `Picture_Draw` on the whole
block with the line top *y* = 30 and the text-page flag DS:3a9e taken from the window object's byte
+0x44 **[code 1030:bc10]**. The first time, the same drawing runs on a `GetDC` DC and the outer
window is then sized to (DS:3aa0 + 50) × (DS:3aa2 + 60), the largest mapped x and y within the
windows **[code 1030:a39a–a44e]**. There is no measuring pass and no shift by *d*.

For 7SYM-01 the flag is clear (window 1,1,21,9 clips to (7, 48)–(151, 191)), and the pane is
505 × 405 **[obs, relay trace]**, as the port computes. The block's six windows, axes, points and labels match the port's
`--pane` to within 1 pixel; the digits differ only in glyph rasterisation **[obs]**. No font is
selected for the pane: its DC is shared with other windows of the class (same handle), and the
digits come out at the base font's size, so the port draws them in the base font
**[obs; that the font is inherited is unconfirmed]**. The pane's frame is 4 pixels on each
side, so its client area is the outer size less 8 (497 × 397 for 7SYM-01), and its caption is a
child window over the top 19 pixels of the client; it opens at 34,54 in the exercise window's work
area ([ui.md](ui.md#the-exercise-window)) **[obs]**. Cut from a screenshot at that place, the
original's client matches the port's `--pane` image at offset 0,0 except for 273 pixels of digit
rasterisation **[obs]**. GDI draws the page text without antialiasing; drawn aliased, the port's pane
differs in 42 pixels and the chooser's preview text in none **[obs]**.

### Hint pictures

On a page whose help has no `\inside`, a line that starts with `\` and reaches the end of the
paint's command checks (so not a colour, page or other handled command) and contains none of
`\cr`, `\cls`, `\lose` is appended to a list at page +0x93 instead of being drawn
[code TextPage_Paint 1030:559f → 5a5b–5abb, strings 1030:4613]; the list is emptied at the start of
every paint [code 1030:4655]. `\textcolor` lines in a picture run go to the list too: the labels of
FU-PW-07's picture are blue in the window **[obs]**.

When the list has more than two lines and a flag (+0xb4) is set, the exercise window shows the
hint pictures window "Wskazówki - rysunki" (DS:1905; made at 1030:ec7c, class constructor
1030:a2e7), enables MBT10, copies the list to it and, when the count changed, sizes it as the
[picture pane](#the-picture-pane) [code 1030:0816, 1030:a39a]. On FU-PW-07 it appeared by itself
after the fifth Wskazówka click, the page that holds the 17 picture lines, at 24,24 in the work
area, 204 × 475, with the red frame left on the hints button **[obs]**; the port computes the same
size. What sets +0xb4 is not found; the port shows the window after a reveal that leaves more than
two lines, and on a question change only updates it and MBT10 **[unconfirmed]**. 129 help blocks
have picture lines without `\inside` **[data]**.

### Function plots

The fifteen plot commands share one scheme **[code 1068:2b48–6902]**:

1. Draw the axes, as `\linefn` does (which also stops the tracking of the lowest y).
2. Read the arguments p1, p2, … (all reals).
3. Step = 1/sx (one pixel); x starts at a (the left end of `\scale`), or at a + step where the
   table says so.
4. Loop: compute y (below), multiply it by the integer DS:3aac, which `\scale` sets to 1
   **[code 1068:1d35]**. The first point is a MoveTo, each point (the first too) a LineTo, both
   through the axis maps. Then x += step, and repeat while x < c (the loop runs at least once).

Points map like every other picture point: the rounded value's low 16 bits are the coordinate, as
`RTL_Round` stores a 32-bit integer and the maps return its low word; a value beyond the 32-bit
range gives 0 **[code 1128:11d8, 1068:0438]**. Near an asymptote this can fold a huge y back into
the window.

There is one variable y for the whole picture. Where the table says "y kept", a point whose new
value is rejected is drawn with the y of the previous point (or of the previous plot; before any, the variable is not
initialised, and the port takes 0). "Skipped" means no drawing for that x at all.

The angle of the trigonometric plots is t = p3·x + p4·π (p4 in units of π, e.g. `1/6`).

| Command | Start | y | Rejections |
|---|---|---|---|
| `\squarefn p1,p2,p3` | a + step | p1·x² + p2·x + p3 | — |
| `\sin p1,p2,p3,p4` | a | p1 + p2·sin t | — |
| `\cos p1,p2,p3,p4` | a | p1 + p2·cos(p3 + x + p4·π) (sic: `+`, not `·`, **[code 1068:2f70]**) | — |
| `\tg p1,p2,p3,p4` | a | p1 + p2·sin t / cos t | y kept unless −10000 < y < 10000 and cos t ≠ 0 |
| `\ctg p1,p2,p3,p4` | a | p1 + p2·cos t / sin t | skipped if sin t = 0; y kept unless −10000 < y < 10000 |
| `\ftrln p1,…,p8` | a | p7 = 1: p1 + p2·sin t; 2: p1 + p2·cos t; 3: p1 + p2·sin t / t | y kept for other p7, and for p7 = 3 when t = 0 |
| `\twofn2 p1,…,p7` | a | p4 > x: p1·x² + p2·x + p3, else p5·x² + p6·x + p7 | — |
| `\powerln p1,…,p6` | a | p1·p2^(p3·x + p4) + p5; with p6 ≠ 0 the exponent is \|p3·x + p4\| | — |
| `\logln p1,…,p7` | −p4/p3 + 0.001 + step | p1·ln\|p3·x + p4\| / ln p2, then \|y\| if p6 ≠ 0, then + p5, then \|y\| if p7 ≠ 0 | — |
| `\cube p1,…,p4` | a | p1·x³ + p2·x² + p3·x + p4 | — |
| `\cubeoversqr p1,…,p7` | a | (p1·x³ + p2·x² + p3·x + p4) / (p5·x² + p6·x + p7) | — |
| `\poly4 p1,…,p5` | a + step | p1·x⁴ + … + p5 | no LineTo unless \|y\| < 1000 (the pen stays at the last point drawn) |
| `\poly6 p1,…,p7` | a + step | p1·x⁶ + … + p7 | as `\poly4` |
| `\sqrbsqrt p1,…,p6` | a | (p1·x² + p2·x + p3)·√(p4·x² + p5·x + p6) | skipped unless the radicand > 0; y kept unless −10000 < y < 10000 |
| `\sqroversqr p1,…,p6` | a | (p1·x² + p2·x + p3) / (p4·x² + p5·x + p6) | skipped if the denominator is 0; y kept unless −10000 < y < 10000 |

Notes **[code]** to the table:

- `\ftrln` then draws, when p8 = 1 and p2 ≠ 0, the straight line from (a, p5·a + p6) to
  (c, p5·c + p6) **[1068:3a63–3bae]**.
- `\logln` starts at the zero of p3·x + p4, whatever a is **[1068:4ba0–4be7]**.
- `\poly4` and `\poly6` also skip the LineTo when x equals the x of the previous point drawn by a
  `\poly`/`\tg` command, which in practice never happens (x always grows) **[1068:5777–57ad]**.
- The pen: only `\squarefn` selects one, the dotted or the solid pen as `\dotted`/`\solid` last
  chose (after a SelectObject of the literal handle 7, which does nothing) **[1068:2b72–2bef]**.
  The others keep the stock black pen of the line, so they are solid.
- Runtime functions: sqrt 1128:1219, sin 121d, cos 1221, ln 1229, exp 122d (p2^e is
  exp(e·ln p2)). Constants: step numerator 1.0 (1068:14cb), ±10000 (14e7, 14e3), 0.001 (151b),
  1000 (153f).

### Checked against the original

Under the Wine harness with the user's Arial (`docs/re-notes.md`), the textbook topics
Obliczenia_liczbowe, Trojkat, Funkcja_liniowa and Nierownosci match the port to within 1 px per
row, pictures included; a relay trace of Trojkat and Nierownosci gives the same line tops *y*,
distances *d* and maxY as the port **[obs]**. The question windows of two exercises
(`PIT-P7.RES/7PAL-01.EXF` exercise 2, `PIT-P5.RES/5TRO-01.EXF` exercise 2, counted from 0) match the
port's text to within 1 px as well; their window frames are not compared yet **[obs]**. With the font rule and the `Real` rounding above, the comparison is exact: every `TextOut`
and line segment of the traced pages (Trojkat, Nierownosci, the question of
`PIT-P5.RES/5TAS-01.EXF` exercise 3) is at the position the port computes (`--ops` prints them)
**[obs, relay traces]**. The same holds for the picture pane of `PIT-P7.RES/7SYM-01.EXF` (size
505 × 405 and its drawing) and for that exercise's hints page (`--hint`): all its text, the three
overlapping coordinate systems and the closing rule are where the port puts them; only the rule's
length differs, since the port draws to its page width **[obs, relay trace]**.

### Consequences to check against the original

- The picture is placed by the mapped point nearest to the line top, not by the window. For a
  number line (`\axis` with `\scale -5,-5,5,5`) that point is the axis itself, so the axis lies on
  the line top and the 20-pixel `\segment` hatch covers the text line above it (textbook
  "Nierownosci"). The original does the same **[obs: relay trace, the axis at the block's line top,
  the hatch over the 20 px of the `\inside` line]**.
- Axes are not mapped points either, so the tip of a y axis can touch the line above.

### Observations

Screenshots of the Demo 3.0 (user-supplied, downscaled; not the installed version) **[obs]**: the
textbook page "Czworokąty" shows the square of its first picture with D, C on top and A, B below
(labels at v = 0.8 at the bottom, as the mapping says), a dotted diagonal, blue labels and black
lines (`\textcolor 0,0,255` reaches the labels only, as the code says), at the left of the page
with the text continuing just below.
