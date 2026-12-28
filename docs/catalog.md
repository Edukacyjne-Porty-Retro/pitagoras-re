# Catalog: topics, scope and the chooser

What the student can choose from, and how the original finds it. Readers: `core/src/catalog.cpp`
and its Python twin `tools/pitmarkup.py catalog`. They print the same dump (`pit-tool catalog
<folder>`), which `tools/check.sh` compares, also on damaged folders (`tools/difftest.py`). The
windows that show all this are in [ui.md](ui.md).

## Files

| File | Where | Role |
|---|---|---|
| `ZK.DAT` | data folder | the *Zakres* state: byte 0 the scope (1 basic, 2 advanced), bytes 1–10 the check boxes, 1 = ticked; boxes 1–5 belong to the basic scope, 6–10 to the advanced one **[code 1010:00c5, 1010:029a]** |
| `BANK.CFG` | data folder | the name of the current bank archive (`pit-p.bnk` or `pit-l.bnk`), no line end **[data]** |
| `PIT.LST` | data folder | short-string stream of pairs: `E` then a level archive; `S` then another archive kind (none in the data); ends with `/E/` **[code 10a0:0441]** |
| `MOD.DAT` | `CONTROL.DAT` | the ten level archives, basic scope first (`pit-p5.res` … `pit-pe.res`, `pit-l1.res` … `pit-lm.res`) **[data]** |
| `MTREE.DAT`, `MPODR.DAT` | bank | the trees of the Zadania and Podręcznik tabs |
| `LIST.DAT`, `NAME.DAT` | each level | the level's files with their keys; the level's name (`klasa 7`) |
| `PIT.WRD` | `CONTROL.DAT` | UI words by key (`W_EXER = "Zadanie"`); the EXE indexes them by record number |

## Zakres

OK in *Zakres* writes, in this order **[code 1010:029a]**:

1. `ZK.DAT`: the scope byte and the ten box bytes.
2. `BANK.CFG`: `pit-p.bnk` for scope 1, `pit-l.bnk` for scope 2.
3. `PIT.LST`: for each of the shown scope's five boxes that is ticked, `E` and the `MOD.DAT` entry of
   that box (entries 1–5 for scope 1, 6–10 for scope 2), then `/E/`.

It then reloads the levels: each `E` archive of `PIT.LST` in order, at most 8, is opened and its
`LIST.DAT` records after the first (the archive number) up to `/E/` are collected with the archive's
number **[code 10a0:0441]**.

A box whose `MOD.DAT` archive is not in the data folder is grey (bitmap `D5301`) and cannot be
clicked **[code 1010:0a10–0b48]**.

The port reads `ZK.DAT`, `BANK.CFG` and `PIT.LST` as the starting state. It never writes the data
folder: a scope chosen in the port's *Zakres* is kept in the port's settings, and the bank and levels
follow from the rule above (`pit::scope_bank`, `pit::scope_levels`).

## The topic tree

`MTREE.DAT` and `MPODR.DAT` hold one node per record up to `/E/`. A record is box characters and
spaces, then a marker and a name **[data]**:

- `*NAME[ids]` is a section, `%Name[id]` a topic; the marker is the first `*` or `%`.
- The name runs to the next `[`; the ids are between `[` and the next `]`, separated by commas.
- The box characters are CP1250 bytes standing for DOS box drawing: `0xDA` ┌, `0xC3` ├, `0xC0` └, and
  ASCII `|`.

The list draws each record in a 22-pixel row of the owner-drawn list box, in aliased Arial 13 px
**[obs: the port's rows match the original's pixel for pixel]**:

- Each box character at x = 10 + the width of the text before it in the row (`|` is 3 pixels wide,
  a space 4, so `|     ├` puts ├ at 33 and `      ├` at 34). `|` is a vertical line over the whole
  row, ├ a vertical line over the whole row plus a horizontal one from x to x + 9 at y + 10, └ the
  vertical line from the row's top to y + 10 plus the horizontal one, ┌ from y + 10 down plus the
  horizontal one.
- The icon at x = 13 + 4 × the marker's index (every character before the marker counted as a
  space), y + 2: the bitmap `WTR1` for a section, `WTR2` for a topic. STEREOMETRIA has one space more
  before its marker than its siblings, so its icon is 4 pixels further right.
- The name at the icon's x + 21, with its capitals 6 pixels below the row's top; the current row
  has a black rectangle from 3 pixels left of the name to 1 pixel right of it, rows 1–19 of the row.

Opening a topic (double click or Return) in the Zadania tab opens the chooser; sections open nothing
**[obs]**.

### The Zadania tree of a scope

The Zadania tab does not show `MTREE.DAT` as stored. `Tematy_ApplyScope` 1000:0365 removes each
topic for which `Tematy_TopicHasFiles` 1000:3d85 finds no exercise file in the levels that are
switched on. Sections (lines with `*`) always stay. It then fixes the connectors: for each line *i*
from the second on, the first ├ of line *i* − 1 becomes └ when line *i* is a section and line
*i* − 1 has a ├; and the last line's first ├ becomes └ **[code]**. The list it leaves (DS:3cec) is
also what Drukuj wyniki prints.

- The port keeps a topic when `pit::chooser_entries` (exercises, not examples) is not empty
  (`pit::shown_tree`, `Session::zadaniaTree`). 1000:3d85 builds its own list with `\ex` and the
  level digits; that it agrees with the chooser's list is **[unconfirmed]** in general.
- Checked with only Klasa V ticked: the original shows ALGEBRA (Obliczenia liczbowe, Zadania
  tekstowe └), GEOMETRIA, PLANIMETRIA (Trójkąt, Czworokąt └), STEREOMETRIA (Graniastosłup └), and
  the port shows the same lines **[obs: work/m6h/z2.png against the port's main screen]**.
- With every box ticked no topic is removed, so the tree is as stored.
- With no test in the scope the Testy tab is hidden, and the black line along the top of the page
  starts right after Podręcznik (x 248 instead of 373) **[obs: work/m6h/z2.png]**.

## The chooser

For a topic, the chooser lists files in this order **[code 1020:1be7]**:

1. The topic's ids are split at commas.
2. For each collected `LIST.DAT` record, in level order, the key is the text before its first `#`
   and the file is the text after it.
3. A record is taken once for each id that occurs anywhere in its key (a substring test, so the
   memory junk some records carry before the id, [formats.md](formats.md#damage-in-listdat-data),
   does not hide it).
4. The file's first record is read. With `\ex` in its first 20 bytes the file is an example: it is
   listed only by the *Przykłady* button, and the other files only by the topic itself. In the data,
   the example files are exactly the `P-` files **[data]**.
5. Each entry is labelled `Zadanie N (level)` (`W_EXER` of `PIT.WRD`) or `Przykład N (level)`,
   with N counted from 1 and the level the first record of the archive's `NAME.DAT` **[code
   1020:2d33]**.

A file that cannot be read is left out by the port; what the original does with one is
**[unconfirmed]** (the three such records in the data are the cut and damaged ones in `PIT-P6.RES`
and `PIT-P8.RES`).

With no entries the original shows `W_NO1` + space + `W_NO2` ("Brak zadań do wybranego tematu")
in a box titled `W_ERR` ("Błąd").

Checked against the original **[obs]**: Symetria lists `7SYM-01` to `7SYM-04` (klasa 7) and
`8SYM-01` to `8SYM-03` (klasa 8), as the chooser on screen; in the advanced scope Trygonometryczne's
"Zadanie 8 (klasa I)" is `FU-TR-09` and Pierwotne's "Zadanie 3" is `AN-FP-03`, as in the earlier
Wine runs ([re-notes.md](re-notes.md)).

The preview shows the text block of one of the file's exercises, drawn as a text page with x = 10
and the first line box 15 pixels into the preview. The exercise the preview shows and the one that
then opens are drawn separately **[obs]**; the port picks the preview's at random.

## Dump

`pit-tool catalog <folder>` prints, for both scopes with all boxes ticked: the bank, the levels with
their names, every node of both trees (`marker`, `section`, `label`, `ids`), and for each topic of
`MTREE.DAT` its exercise and example lists (archive, file, level name).
