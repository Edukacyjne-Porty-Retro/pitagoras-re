# Markup

How Pitagoras 2000 reads its exercise files (`.EXF`), its textbook (`PODR.DAT`) and its glossary
(`DICT.DAT`), as implemented by `core/src/markup.cpp` and its twin `tools/pitmarkup.py`. The record
layer underneath (length-prefixed strings, XOR 4 for `.EXF`) is in [formats.md](formats.md).
Evidence labels as in [PLAN.md](PLAN.md); Ghidra names and addresses in [re-notes.md](re-notes.md).

Both readers print identical parse trees of all 802 exercise files, the
2 textbooks and the glossary, and identical self-test reports. The self-test finds no unknown
command and no unresolved reference beyond the six [defects of the original](#defects-of-the-original).
Both readers also agree on 250 folders of damaged markup (`tools/check.sh`).

## The loader searches, it does not parse

The content does not follow a fixed grammar. `\points` sits inside or before `\begin answer`, flags
appear inside questions, blank lines and leftovers are everywhere **[data]**. The EXE copes because
it never parses the file top to bottom. It reads one exercise into a line list, then *searches* that
list for each field: the first line that **contains** the keyword anywhere, case-sensitive
(`ExerciseFile_Load` 10b8:0656, `ExLines_Find` 10b8:04d9) **[code]**. The port follows the same
rules: a strict grammar written from the cleaner files rejects hundreds of exercises.

Consumed lines are overwritten with `---` so that later searches skip them. Numbers are read with
Turbo Pascal `Val` after removing every space: optional sign, decimal digits or `$` and hex digits,
nothing else (otherwise the value is invalid, shown as `?` in the dump). The readers cap numbers at
9 decimal or 8 hex digits.

## Exercise files

### File

1. If the first line contains `\ex`, the header is the second line. This marks the 43 `P-*.EXF`
   files, each of which has a spoken commentary (`.play`) **[data]**: the examples, which only
   Przykłady lists ([catalog.md](catalog.md#the-chooser)).
2. Header line: the first 5 characters are dropped (`[TP] ` or `\test`), then every space; what is
   left is the set's **code** (`1pla`, `5czw`, `malg`) **[code]**.
3. Then exercises, one after another. An exercise is every line up to and including the first line
   containing `\end exercise`. A line that is exactly `:E` ends the file. Lines read after the last
   exercise and before `:E` are dropped **[code]**.

The header line normally appears twice **[data]**; the second copy belongs to the first exercise
and is never used. `\begin exercise` is never checked.

### Exercise

Applied in this order to the exercise's line list **[code]**:

| Step | Rule |
|---|---|
| `\globalexit`, `\disabled` | The first line containing each sets the flag and is removed. Further copies are ignored. |
| Text | The first line containing `\begin text` starts the exercise text; it runs up to the next line containing `\end text`. Required: without it the EXE shows an error and quits. |
| Title | The first line containing `[TL]`, minus its **first 7 characters**, at most 70. The tag is 5 characters long, so the first two letters of the title are lost too; where the EXE shows this title is **[unconfirmed]**. |
| Questions | Repeated, see below, at least once, then again while `\begin question` occurs before the next `\end question`. |

The exercise title is searched before the questions, so an exercise without its own `[TL]` takes
the first question's.

### Question

Each question works on a **window**: the lines up to the first one containing `\end question`
(only the first line if there is none). Within the window **[code]**:

| Field | Rule |
|---|---|
| Title | First line with `[TL]`: minus 7 characters, at most 75. |
| `\points` | Required (error and quit otherwise). Minus 7 characters, spaces removed, `Val`. |
| `/W/` | Optional. Minus 4 characters, spaces removed, `Val`; 0 when absent. The points a wrong answer costs ([answers.md](answers.md#points-and-score)); the dump calls it `weight`. |
| `\length` | Required. Minus 7 characters, spaces removed, `Val`. |
| `\evaluate` | Flag: present anywhere in the window. |
| `/C/` | Correct answers: every line with `/C/`, in order, minus 4 characters, spaces removed. At least one is read even if none exists (the port reports that as an error). |
| Text | First `\begin text` in the window, up to the next `\end text`. |
| Help | First `\begin help`, up to the next `\end help`; then a line `" "` is appended and default windows are inserted (below). |
| Pictures | First `\begin pictures`, up to the next `\end pictures`. |

The window's lines are then removed from the list. The end markers are searched beyond the window.

Default windows in help **[code]**: a `\scale` line at position 2 … n−1 whose neighbours are not
`\window` lines, and with no `\window` line before it, gets `\window 0,0,35,7` inserted before it.
A `\scale` on the first line without a `\window` after it gets `\window 0,0,45,9`.

The exercise text and every question's text (not help, not pictures) get one more change at load
time: after each `,` `-` `.` `:` `;` that is followed by something other than a space, a space is
inserted, inside `$…$` too; the line's last character is never looked at, and a line stays within
255 characters **[code: `ExerciseFile_Load` 10b8:0a91 and 10b8:1178]**. Both readers apply it, so the
dumps show the changed lines. Thus `(3,4)` is shown as `(3, 4)`, as in the original's question window
and chooser preview **[obs]**. The loader works on a 255-byte buffer that keeps the previous line's
bytes, so for a line of 0 or 1 characters it reads a stale byte and may append a space; the readers
leave such lines alone **[code, unconfirmed whether it ever matters]**. The loop over the exercise
text is skipped when the loader's last parameter is set (it then reads no exercise text at all);
the port always takes the other path **[code]**.

## Line classes

Every line of a text, help, pictures or textbook block is one of these, tested in this order,
again by *containment* (`TextPage_Paint` 1030:4622) **[code]**:

| Class | Test | Meaning |
|---|---|---|
| `exlink` | contains `.ex` | Textbook link to an exercise set: minus 4 characters, spaces removed, is the set code. The EXE passes it to the parent window (message 0x709), which then shows the Przykłady button ([textbook.md](textbook.md#examples)) **[code]**. |
| `bitmap` | contains `.bankpic`, `.respic` or `.controlpic` | A bitmap from the bank, level or control archive. Unused in the content **[data]**. |
| `sound` | contains `.play` | Minus 6 characters, spaces removed: a WAV member of the same archive, played and listed as "komentarz N". |
| `color` | contains `.` and `textcolor` | Text colour `r,g,b` (`.textcolor 255,0,0`). |
| `page` | contains `[NX]` | Page break in help and the textbook. |
| `lose` | starts with `\`, contains `\lose` | The points a help page costs: summed over the lines of the page a click reveals, so a `\lose` after a `[NX]` prices the next page ([answers.md](answers.md#hint-pages)) **[code; obs]**. |
| `cr`, `cls` | starts with `\`, contains `\cr` / `\cls` | Not a picture command; see [render.md](render.md#text-lines). |
| `inside` | starts with `\inside` | Removed when help is prepared; it switches on inline drawing of the help's picture lines, which otherwise go to the [hint pictures](render.md#hint-pictures) (`HelpPages_Prepare` 1030:2ef6) **[code]**. |
| `firstfree` | starts with `\firstfree` | Anywhere in the help: the first page is shown when the hints window opens, at no cost ([answers.md](answers.md#hint-pages)) **[code]**. |
| `picture` | any other line starting with `\` | A picture command, see below. |
| `crtext` | contains `\cr` | Drawn as an empty line. |
| `text` | anything else | Text with `$…$` math. A leading `_`, and `_` after a non-alphanumeric character other than `}`, become spaces. Outside `$…$` every character is drawn as is, so `\ lub \` shows its backslashes. |

The textbook (`PODR.DAT`) and the glossary use the same classes.

## Picture commands

The interpreter (`Picture_Draw` 1068:1572) tests each line for these keywords as **substrings**, in
this order; `\COLOR` and `\TEXTCOLOR` on an upper-cased copy, the rest as written **[code]**:

`\window \COLOR \TEXTCOLOR \scale \linefn \text \point \dotted \solid \draw \axis \segment
\squarefn \cos \ctg \ftrln \twofn2 \tg \sin \powerln \logln \cube \cubeoversqr \poly4 \poly6 \cls
\sqrbsqrt \sqroversqr \ellipse`

Arguments follow as comma-separated numbers. Because the test is by substring, some lines match
two keywords: `\textcolor` contains `\text`, and `\cubeoversqr` contains `\cube`. The first one
found in its chain decides ([render.md](render.md#the-interpreter)); the dump lists every match.

A backslash line that matches no keyword does nothing. In the content these are 26 lines **[data]**:
`\half` (14), `\full` (5), `\cont` (3), `\par` (2), `\texcolor` (1, a typo for `\textcolor`) and one
`\frac{x-3}{x+1}` line written outside `$…$`. The original shows nothing for them; neither does the port.

## Math

Inside `$…$` the renderer (segment 1078) handles `\frac`, `\fraq`, `\sqrt` (also `\sqrt_n{…}`),
`\text`, `\bigl`, `\bigr`, `^` and `_`, plus a substitution table of 23-byte entries at 1130:21f4
(name up to 10 characters, replacement up to 11) **[code]**: `\ldots \cdot \Circle \geq \leq \pi
\bigl( \ge \le \infty \Delta \delta \quad \cap \rightarrow \leftarrow \gamma \atp \btm \alpha \Alpha
\int \in \{ \} \vec \neq \cup \beta \setminus \Omega \Sigma \vln \not \ `. Replacements switch to
the symbol font with `|`. A line with an odd number of `$` stops the program **[code]**; the
content has none **[data]**.

Six math commands in the content are in neither list: `\circ` (14), `\,` (6), `\cos` (6), `\sin`
(2), `\.` (1), `\8` (1) **[data]**. They are drawn as their characters.

## Textbook and glossary

`PODR.DAT`: sections start at a line containing `.topic` (name: minus 7 characters, such as
`Obliczenia_liczbowe`) and run to the next, up to `/E/` **[data]**. `GPOS.DAT` holds the byte offset of every `.topic`
record in `PODR.DAT`, and `PODRLS.DAT` lists `id=name` for the same topics in the same order. All
41 topics match **[data]**.

`DICT.DAT`: entries `/def <term>`, text lines, an optional `/pict <file>`, then `/end` **[data]**.

## Defects of the original

Found by the self-test and kept as known defects **[data]**:

| Defect | Where |
|---|---|
| Glossary pictures `trown.bmp`, `twys.bmp` are not on the disc. | `CONTROL.DAT/DICT.DAT` |
| Links `.ex try` and `.ex sym` name exercise sets that do not exist. | `PIT-P.BNK/PODR.DAT` (topics Trygonometria, Symetria) |
| Two `LIST.DAT` records have file names cut at the 255-byte limit (`P-OST`, `P-ROW`). | `PIT-P6.RES`, `PIT-P8.RES`, see [formats.md](formats.md#damage-in-listdat-data) |

Other leftovers that the loader rules make harmless: 594 extra `\globalexit` and 134 extra
`\disabled` lines (one per question, read once per exercise), a second `\points` (`ZTK3.EXF`), a
`[TL]` after `\end question` (`NIE2.EXF`), and `FF` junk bytes before `:E`.

## Dumps

```bash
build/cli/pit-tool markup "Pitagoras 2000" > work/markup-cpp.txt
build/cli/pit-tool selftest "Pitagoras 2000"
```

`markup` prints `pitagoras-markup 1`, then one block per markup member in archive order:
`exf`, `exercise`, `question`, `answer` lines and the blocks `text`, `help`, `pictures` with one
classified line each (`picture … match=` lists the keywords found; `text … math_unknown=` the
math commands outside both lists). `textbook`/`topic` and `glossary`/`def` likewise. Quoting as in
the [canonical dump](formats.md#canonical-dump). Like all dumps it is derived from the original:
keep it in `work/`.
