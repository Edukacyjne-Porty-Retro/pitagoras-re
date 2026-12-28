# Help: PIT.HLP, HLOAD.BIN and the Pomoc buttons

How the original opens its help and what the help file holds. Evidence labels follow
[PORTING_GUIDELINES.md](PORTING_GUIDELINES.md); addresses are Ghidra's for `Pit2000.exe`, and
HLOAD.BIN's are 32-bit virtual addresses (image base 0x400000).

## The original

Pit2000 never calls WinHelp itself. It starts `HLOAD.BIN`, a small Delphi program, with the help
file and a topic, through `WinExec` **[code]**:

| Command line | Started by |
|---|---|
| `hload.bin "<program folder>\pit.hlp" hlpindex` | Pomoc → Pitagoras (307, also the toolbar's Pomoc button): 1000:2cf6 and its twin 1000:2dcd |
| `hload.bin "<program folder>\pit.hlp" <topic>` | every Pomoc button and F1: `Help_Topic` 10a0:0258, which starts nothing for an empty topic |

The program folder is the EXE's path cut after its last `\`; the file name is `pit.hlp` (DS:2e76).

HLOAD.BIN (0x43e488) **[code]**:

- With fewer than two arguments it only closes.
- It sets `Application.HelpFile` to the first argument.
- With `hlpindex` it asks WinHelp for the Help Topics window (`HELP_FINDER`, 0x0b), which shows the
  contents from `Pit.cnt` (named in the help file's |SYSTEM record 10).
- Otherwise it opens the help file (`HELP_CONTENTS`, 3) and sends the macro `JumpID("","<topic>")`
  (`HELP_COMMAND`, 0x102; format string at 0x43d1ac), which shows the topic with that context
  string.
- Then it closes; WinHelp stays open.

### The topics each window asks for

The topic is a Pascal string pushed before the call to 10a0:0258 **[code: 40 call sites]**. Where
two topics are listed, the window picks one by its mode **[code: the test before each call]**.

| Window | Topics | Call sites |
|---|---|---|
| Zakres | `OkZakres` | 1010:0023, 1010:00b2 |
| The chooser | `PrzykWyb` (Przykłady), `ZakZad` | 1020:0032 … 1020:01a5 |
| Wybór ucznia | `OkWybUcz` | 1028:0023, 1028:032d |
| O programie (F1) | `CharProg` | 1028:03f6 |
| The exercise window | `Testy` (test mode), `RozZad`, `OkPrzyk` (example mode) | 1030:078c, 07a5, 07b8 |
| The textbook, the hints window | `ZakPod`, `Rozzad` | 1030:2a1b, 1030:2a2e |
| The exercise toolbar | `PasOkZad`, `OkPrzyk` (example mode) | 1030:e265, 1030:e278 |
| Tematy's Pomoc | `ZakZad`, `ZakPod`, `ZakTest` (by tab) | 1060:08ea, 0912, 0925 |
| Tematy (another) | a string from the window (+0x4b) | 1060:3b2d |
| The answer window (F1, MBTHELP2) | `OkOdp` | 1070:47d6, 1070:480a |
| Exit summary | `OkWynKoniec` | 1090:0145, 1090:1055 |
| Wyniki ogólne | `OkWynOg` | 1090:0fac, 1090:1714 |
| Postępy w nauce | `OkWynPost` | 1090:0fe4, 1090:2e52 |
| Bieżąca sesja | `OkWynSes` | 1090:101b, 1090:16e8 |
| Wyniki testów | `OkWynTest` | 1090:225d, 1090:228b |
| (segments 1018, 1028) | `t4`, `t7`, `t8`, `t14`, `t18`, `t19`, `t20` | 1018:0ee6, 0f18; 1028:01fc, 035f, 588c, 6685, 6f06 |
| (segment 1000) | empty: nothing opens | 1000:4964 |

Every named topic except `t4` … `t20` is in PIT.HLP's |CONTEXT (by its hash, below) **[data]**. The
`t…` names are not, so WinHelp would report a missing topic for them **[unconfirmed: which windows
send them]**. Context strings are matched without regard to case (`Rozzad` finds `RozZad`).

## PIT.HLP

A WinHelp 4 file (Help Workshop 4.0: |SYSTEM minor version 33), 39 948 bytes, 21 topics, 33
pictures **[data]**. The layout below follows M. Winterhoff's description of the format (helpdeco's
`helpfile.txt`, revision 10); each point marked **[data]** was checked on PIT.HLP.

### Container

- Header, 16 bytes: magic `0x00035F3F`, the directory's offset, the first free block, the file size.
- Every internal file starts with a 9-byte header: reserved space (u32), used space (u32), a flag byte;
  the used bytes follow.
- The directory and the index files are B+ trees: a 38-byte header (magic `0x293B`, flags, page size,
  a 16-byte structure string, page splits, root page, −1, page count, levels, entry count), then the
  pages from offset 38 **[data]**. Index pages: unused bytes (u16), entry count, the first child;
  leaf pages: unused bytes, entry count, previous and next leaf. Leaves are read from the leftmost,
  reached through the first child of each level, along the next links.
- PIT.HLP's files **[data]**: `|CONTEXT`, `|CTXOMAP`, `|FONT`, `|PhrImage`, `|PhrIndex`, `|SYSTEM`,
  `|TOPIC`, `|TTLBTREE`, `|bm0` … `|bm32`.

### |SYSTEM

Magic `0x036C`, minor 33, major 1, a date, flags 4 (topic blocks of 4 KB, LZ77-compressed), then
records of type (u16), size (u16) and data **[data]**:

| Type | PIT.HLP |
|---|---|
| 3 (contents topic) | offset 0: "Charakterystyka programu" |
| 4 (macro on open) | `BrowseButtons()` |
| 6 (window) | flags 0x0f7f, name `main`, caption "Pitagoras 2000", position and colours |
| 9 (language) | 0x0415, Polish |
| 10 (contents file) | `Pit.cnt` |
| 11 (character set) | 0xEE, East European (code page 1250) |

### Context strings

|CONTEXT's leaves hold a hash (i32) and a topic offset (u32). The hash of a context string starts at
0; for each character it is multiplied by 43 and the character's value added, modulo 2³² (the empty
string hashes to 1). Values: `1`–`9` are 1–9, `0` is 10, `!` 11, `.` 12, `_` 13, letters 17–42 for
A–Z without regard to case. These values give a hash in |CONTEXT for each of the 20 topic names the
program sends and for every name in `Pit.cnt` **[data]**. |TTLBTREE's leaves hold a topic offset
and the topic's title.

### Text

- |TOPIC is a sequence of 4 KB blocks. Each block has a 12-byte header (the last link of the previous
  block, the first link, the last topic header), then LZ77 data that expands to at most 16 384 bytes.
- LZ77: a flag byte for every 8 items, low bit first; a clear bit is a literal byte, a set bit a
  16-bit token whose top 4 bits are the length less 3 and whose low 12 bits are the distance less 1
  in a 4096-byte ring whose writing starts at 4080 **[data]**.
- A topic position (TOPICPOS) is block × 16 384 + 12 + offset in the expanded block **[data]**.
- A link record: block size, length of the text, previous and next link, the length of its header
  and first part, a record type (2 topic header, 0x20 text, 0x23 table); then the formatting part
  (the first part less the 21 header bytes) and the text part (the block size less the first part).
- The text part is phrase-compressed when its expanded length is larger than what is stored. PIT.HLP
  uses Hall compression: |PhrIndex holds 410 phrase lengths as a bit stream (bit count 3), |PhrImage
  the phrases **[data]**. A text byte that is even is phrase byte/2; with its two low bits 01 it is
  phrase (byte/4)·256 + 128 + the next byte **[data: the other reading gives garbled text]**; with
  011 the next byte/8+1 bytes are literal; 0111 gives byte/16+1 spaces; 1111 as many NUL bytes.
- The text part is a series of NUL-terminated strings; the formatting part holds the paragraph's
  settings and one command per string (font change, line break, end of paragraph, tab, picture,
  hotspot start and end, jump, popup), ending with 0xFF.
- A topic header's text part holds the title, then its macros.
- In the formatting part, the topic size and an inline picture's size are signed compressed longs
  (two bytes when the low bit is clear, value/2 − 16 384) **[data: the unsigned reading gives sizes of
  16 000 and more, the signed one 4 for a picture reference]**; the text length is an unsigned
  compressed short. The record's paragraph settings and its commands follow (font change 0x80, end
  of paragraph 0x82, line break 0x81, tab 0x83, pictures 0x86–0x88, hotspot end 0x89, jumps
  0xE0–0xE7, macros 0xC8/0xCC, external jumps 0xEA–0xEF, end 0xFF). PIT.HLP uses only text records
  (type 0x20): font changes, paragraph ends, tabs, 36 inline pictures (by reference to `|bmN`) and 25
  jumps **[data]**.
- A topic link may run across a block boundary, so the expanded blocks are read as one stream, each
  block's expansion placed after the previous one's **[data: block 1's first link is at offset 43]**.

### Fonts and pictures

- |FONT, old form **[data]**: face count, descriptor count, the face table's and descriptors' offsets;
  faces in fixed slots (one, "Arial", in 32 bytes); 11-byte descriptors: attributes (bold 0x01,
  italic 0x02, underline 0x04, …), size in half points, family, face (u16), foreground and background
  colour. PIT.HLP has 7: 14 pt bold with colour `00 00 FF`, then 10 and 11 pt plain, italic and bold.
- `|bmN` **[data]**: magic `lP` (0x506C), a picture count, offsets; each picture a type (6, DIB),
  a packing (0 none, 2 LZ77, 3 LZ77 then run-length), then compressed integers: two resolution fields,
  planes, bit count, width, height, colours used and important, the packed size, the hotspot size,
  then the data's and hotspots' offsets (u32) and the palette. All 33 pictures unpack to exactly
  their rows' size (4 or 8 bits per pixel, 16 or 256 colours). The two resolution fields read 0 and
  then 0, 203, 856 or 866, so their meaning is **[unconfirmed]**; the port draws the pictures at
  their pixel size.

## The port

- The reader: `pit::parse_help` (`core/src/help.cpp`) with its Python twin `dump_hlp` in
  `tools/pitfmt.py`. Both print PIT.HLP in the canonical dump ([formats.md](formats.md#canonical-dump)),
  identical on the file and on 200 damaged copies in `tools/difftest.py`. `pit::help_hash` finds a
  topic by its context string.
- In place of HLOAD.BIN and WinHelp, the port shows PIT.HLP in a window of its own
  (`app/helpwindow.cpp`), read from the user's copy at run time (nothing of it is shipped):
  - **Help Topics** (menu 307, the toolbar's Pomoc): "Tematy pomocy: Pitagoras 2000", the books and
    pages of `Pit.cnt` (`:Title`, then `level text` for a book and `level text=context` for a page).
    Wyświetl or a double click opens a page. WinHelp 4's Indeks and Znajdź tabs are not reproduced.
  - **A topic** (each Pomoc button and F1): the window "main" of |SYSTEM record 6 [data]: caption
    "Pitagoras 2000"; place 653, 102, 360 × 600 in 1/1024 of the screen; background `FF FF E2`, and
    `FF FF CE` for the non-scrolling region, which holds each topic's title. Buttons Spis treści,
    Wstecz (history), << and >> (the browse sequence of the topic header). The text is laid out from
    the paragraph records: spacing above and below, indents, tab stops (half points, 1/144 inch);
    the fonts of |FONT; pictures by reference, `bmc` in the line and `bml` at the left margin with
    the text beside it; jumps green and underlined, as WinHelp draws them.
  - Jumps 0xE2/0xE3/0xE6/0xE7 hold the target's **context hash**, found through |CONTEXT; 0xE0/0xE1
    (WinHelp 3.0) a topic offset **[data: all 25 jumps of PIT.HLP are 0xE3 and each value is a hash
    in |CONTEXT]**. Topics are numbered by the topic headers in file order; |TTLBTREE's offsets,
    sorted, match them title for title **[data]**.
  - A context string not in the file (the `t…` names) shows the port's own box "Temat pomocy nie
    istnieje." (WinHelp's own wording is not reproduced).
  - WinHelp is a program of its own, so it works under any window of Pitagoras. In the port the help's
    windows become children of the newest modal dialog while one is open, as Qt blocks all others.
    They are also activated, not only raised, because on Wayland raising does nothing and a topic
    chosen in the contents stayed behind the main window.
- Which topic opens where, from the code (table above):
  - Zakres `OkZakres`, Wybór ucznia `OkWybUcz`, the chooser `PrzykWyb`/`ZakZad`, the results windows
    `OkWyn…`: the Pomoc button and F1. Each of these windows has one call in its button handler and
    one in its key handler under wParam 0x70 (VK_F1) **[code 1010:0023, 1010:00b2]**.
  - Tematy's Pomoc: by the tab. The main window's F1 sends the empty topic, so nothing opens.
  - The exercise window: the toolbar's Pomoc `PasOkZad` (`OkPrzyk` in example mode); the answer
    window's MBTHELP2 and F1 `OkOdp`; F1 elsewhere in the window `RozZad` (`OkPrzyk` in example mode,
    `Testy` in test mode). In test mode the original's handler sends `Testy` under F1 and then, with
    no test of the key, `RozZad` too **[code 1030:0771–07b8]**; which one WinHelp ends on is
    **[unconfirmed]**, and the port opens `Testy`.
  - The hints window: F1 `Rozzad`; the textbook: F1 `ZakPod`. One handler serves both and sends
    `ZakPod` when the page object's byte +0x8d is set **[code 1030:29f8–2a2e]**, which the constructor does for the textbook **[code
    1030:60b4–60bc]**.
- Under Wine the original's help shows the contents topic ("Charakterystyka programu") for every
  Pomoc button, because Wine's WinHelp ignores the `JumpID` macro HLOAD.BIN sends after
  HELP_CONTENTS, and Help Topics (HELP_FINDER) opens nothing **[obs: work/m6h/c1.png, c2.png]**.
  This is Wine's limit, not the program's; the port opens the topic.
- `pitagoras --screen help --topic CONTEXT [--item N]` draws a topic (following its Nth jump);
  `--screen helpcontents` the contents. `PIT_TRACE_HELP=1` prints each topic the port opens.
