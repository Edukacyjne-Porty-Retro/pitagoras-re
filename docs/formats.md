# File formats

Formats of the Pitagoras 2000 data files, as read by `core/` (C++) and `tools/pitfmt.py` (Python
reference). Evidence labels as in [PLAN.md](PLAN.md): **[data]** checked byte-exact over every file,
**[code]** traced in the EXE (Ghidra address, see [re-notes.md](re-notes.md)), **[unconfirmed]** otherwise.

All integers are little-endian. All text is Windows-1250 (CP1250) unless stated otherwise.

Acceptance (milestone M1): both readers produce byte-identical [canonical dumps](#canonical-dump)
over all 83 files and 902 archive members, with no parse errors, and also agree on 1000 damaged copies
(`tools/check.sh`). Since M5 the dump also decodes the EXE's resources ([executables](#executables)),
and 200 damaged copies of a compact NE file are checked as well.

## Contents

| Files | Format |
|---|---|
| `*.RES` (11), `*.BNK` (2), `CONTROL.DAT` | [archives](#archives) |
| `.EXF` members (802) | [short-string stream](#short-string-streams), XOR 0x04; [exercise markup](#exercise-markup) |
| `.DAT`/`.WRD` members, `PIT.LST` | [short-string stream](#short-string-streams), plain |
| `.WAV` members (43), `KOM_*.snf`, `sound*.SNC`, `sound*.SNW` | [RIFF WAVE](#riff), PCM |
| `Z-*.DAT` (7) | [RIFF AVI](#riff), uncompressed |
| `tlopit*.btm` (6), `GPH.RES` members (2) | [BMP](#bmp), 24 bpp |
| `BANK.CFG`, `PIT.NAM`, `PIT.CFG`, `PIT.WTS`, `ZK.DAT` | [small files](#small-files) |
| `Pit.cnt`, `KS.url`, `ns.url` | CRLF text lines |
| `Pit2000.exe` | [NE executable](#executables): resources |
| `HELP.BIN`, `HLOAD.BIN`, `CTL3D32.DLL` | PE executables: only the MZ header is read ([executables](#executables)) |
| `PIT.HLP` | WinHelp 4: container, indexes, fonts, phrases, topic text, pictures ([help.md](help.md#pithlp)) |
| `PIT-SMB.TTF` | not parsed; see [Not yet parsed](#not-yet-parsed) |

## Archives

Two magics, one layout **[data]**, **[code]** `ResArchive_Open` (10c0:0588):

| Offset | Size | Field |
|---|---|---|
| 0 | 5 | magic: `01 'BRF' 01` (`*.RES`) or `'GTSYS'` (`*.BNK`, `CONTROL.DAT`). The EXE skips it unchecked. |
| 5 | 2 | entry count (the EXE caps it at 0x3FF) |
| 7 | … | entries: u8 name length, name (CP1250), u32 offset, u32 size |

- A member's data starts at **offset + 5**: stored offsets count from the count field.
- In every archive on the disc the members follow the directory in directory order, with no gaps or
  overlaps, and the last one ends at the end of the file. **[data]**
- Names keep their case as stored (`FI-PW-01.EXF`, `n_wait.bmp`). The EXE looks names up in the
  directory; a name it cannot find is opened as a loose file of that name instead
  (`ResArchive_OpenEntry`, 10c0:03c0). **[code]**
- `CONTROL.DAT` lists the level archives in `MOD.DAT`; `BANK.CFG` names the active bank. **[data]**

## Short-string streams

A sequence of Pascal short strings: u8 length, then that many bytes. Records may be empty. A stream
must end exactly at a record boundary. **[data]**

| Kind | Applies to | Bytes | Last record |
|---|---|---|---|
| plain | every `.DAT`/`.WRD` archive member, `PIT.LST`, `CONTROL.DAT` members | as stored | `/E/` |
| exercise | `.EXF` members | every text byte XOR 0x04 (the length byte is not XORed) | `:E` (stored `>A`) |

The two readers in the EXE are `10c0:018e` (plain) and `10c0:00ea` (XOR 4, "for i := 1 to len"). **[code]**
Across all 904 non-media members, XOR applies to `.EXF` and only to `.EXF`: no plain file contains an
XORed `\begin`, `\end`, `.topic`, `/E/` or `[TL]`, and every `.EXF` contains `\begin exercise` only after
XOR. **[data]**

Exercise files, the textbook and the glossary are specified in [markup.md](markup.md). For the other
records, what is visible **[data]**, meaning **[unconfirmed]** unless marked:

| File | Records |
|---|---|
| `LIST.DAT` (per level) | first: archive number (`51` … `85`); then `<key>#<file>`: key is a topic id (`22`) or a test code (`mgra`, `alg`); file is an `.EXF` member; the split is at the first `#` **[code 1020:1be7]** |
| `COUNT.DAT` (per level) | `<topic id> <number>` |
| `NAME.DAT` (per level) | level name (`klasa 5`) |
| `MTREE.DAT`, `MPODR.DAT` | topic tree, one node per line, drawn with DOS box characters (bytes `0xDA` ┌, `0xC3` ├, `0xC0` └, ASCII `|`), then `*NAME[ids]` (section) or `%Name[id]` (topic) |
| `TREE_ID.DAT` | `<code> = <topic id>` (`5tas = 10`) |
| `BARS.DAT`, `SESSION.DAT` | `"Name" [ids]` lines with empty lines between |
| `LINK.DAT` | `left|right` topic name pairs |
| `PODRLS.DAT` | `<id>=<Name_with_underscores>` |
| `PODR.DAT` | textbook in the same markup family (`.topic`, `.textcolor`, `$…$`) |
| `GPOS.DAT` | byte offset of each `.topic` record in `PODR.DAT` **[data]** |
| `TESTS.DAT` | `<number>=<code>` |
| `START.DAT`, `EXT.DAT` | one value each (`10`; `.DT1`) |
| `DICT.DAT` | glossary: `/def <term>`, text lines, `/pict <file>.bmp`, `/end` |
| `MOD.DAT` | level archive names |
| `PIT.WRD` | `KEY = "value"` settings and UI strings (`PNAME = "Pitagoras+"`, `W_ENDEX = "Koniec ćwiczenia"`) |
| `PIT.LST` | pairs `E`, `<archive>` |

### Damage in `LIST.DAT` **[data]**

20 records carry something other than a topic id before the `#`. 12 are test codes (`mgra`, `malg`,
`7fli`, `alg`, …). The other 8 start with **memory junk from the authoring tool**: a WAV header fragment
(`mt\x10\x00…data`) or runs of `FE`/`FF` bytes. In two records (`PIT-P6.RES`, `PIT-P8.RES`) the junk
fills the 255-byte limit, so the file name is cut short (`#P-OST`, `#P-ROW`). Readers must keep raw
bytes and take the text after the **last** `#`. How the EXE copes with the cut names is for M2.

Not listed in any `LIST.DAT` **[data]**:

- one `.EXF` per L archive: `UKLAD-05.EXF`, `WIELO-07.EXF`, `ST-OS-05.EXF`, `ST-W4-05.EXF`, `WYK8.EXF`;
- all 43 `.WAV` members. Each has an `.EXF` of the same base name in the same archive
  (`P-OBL-5.WAV` ↔ `P-OBL-5.EXF`), so the sound probably belongs to that exercise file **[unconfirmed]**.

Whether code refers to them is for M2.

## Exercise markup

Decoded `.EXF` text, `PODR.DAT` and `DICT.DAT` use a TeX-like markup with inline math `$…$`. How the
EXE reads it is in [markup.md](markup.md).

## BMP

`BITMAPFILEHEADER` (14 bytes) + `BITMAPINFOHEADER` (40 bytes), uncompressed. All BMPs on the disc are
24 bpp, bottom-up. **[data]**

The colour table and pixels are located the way the EXE's loader does **[code]** `Bmp_LoadFromFile`
(1088:0169): no table for 24 bpp, otherwise 2^bpp entries, and the pixels right after the table.
`bfOffBits` and `biClrUsed` are not used. This matters: the `tlopit*.btm` backgrounds set
`biClrUsed = 16777216`, which a reader honouring it would treat as a 64 MB colour table. Rows are
padded to 4 bytes (`stride = (width·bpp + 31) / 32 · 4`).

| File | Size |
|---|---|
| `tlopit1/2/3/5/6/7.btm` | 722×481 (background of the main window) |
| `GPH.RES/n_about.bmp` | 365×400 (about box) |
| `GPH.RES/n_wait.bmp` | 480×280 (start-up splash) |

## RIFF

Standard RIFF chunks (`id`, u32 size, body, a pad byte after odd sizes), walked recursively through
`RIFF` and `LIST`. **[data]**

**WAV:** `fmt ` (16 bytes, PCM tag 1) and `data`; three files also carry `LIST INFO/ISFT`. Formats:
8-bit mono at 8000, 11025 or 22050 Hz (`sound*.SN?`), 16-bit mono at 22050 Hz (`KOM_*.snf` and
archive members). Damage **[data]**:

- `soundc08.SNC`: the RIFF size is 8 bytes larger than the file; the `data` chunk itself fits exactly.
- `soundc03.SNC`: odd-sized `data` chunk at the end of the file without its pad byte.

**AVI** (`Z-*.DAT`): `hdrl` (`avih`, one `strl` with `strh` `vids` and `strf` BITMAPINFOHEADER), a
`JUNK` chunk (1816 bytes), `movi` with uncompressed frames `00db` (115×160, 24 bpp bottom-up, 55680
bytes each, 2–7 frames), and `idx1`. 5 fps (`scale=200`, `rate=1000`). After the RIFF chunk every file
except `Z-G.DAT` is padded to a multiple of 512 bytes (104–408 bytes: `FF` fill in `Z-A.DAT`, leftover
bytes in the others). **[data]**

## Small files

| File | Content **[data]** | Meaning |
|---|---|---|
| `BANK.CFG` | `pit-p.bnk`, no line end | the current bank, written by *Zakres* ([catalog.md](catalog.md#zakres)) **[code 1010:029a]** |
| `PIT.NAM` | `Uczeń` + CRLF | default student name: pre-fills "Wybór ucznia" **[obs]** |
| `PIT.CFG` | 9 bytes `00 01 01 01 00 00 ff 01 01` | eight settings read in a row: six bytes, a 2-byte value at offset 4, two more bytes (reader 1000:30a6, writer 1000:4ac9) **[code]**; what each one is set by is for M5 **[unconfirmed]** |
| `PIT.WTS` | 1 byte `00` | a probe: the EXE opens it and reads one byte to test that the data folder is readable, and ignores the value (10c8:000a) **[code]**; written at start-up **[obs]** |
| `ZK.DAT` | 11 bytes `01` | the *Zakres* dialog: the scope (1 basic, 2 advanced), then ten check boxes, five per scope ([catalog.md](catalog.md#zakres)) **[code 1010:00c5, 1010:029a]** |
| `PIT.LST` | short strings `E`, `pit-p5.res`, … `E`, `pit-pe.res`, `/E/` | the active levels: `E` + archive per level, written by *Zakres* ([catalog.md](catalog.md#zakres)) **[code 10a0:0441]** |

## Student files

Written by the original into its folder; none is in an installed copy. The port keeps its own copies
under `QStandardPaths::AppDataLocation/students`, in the same formats. The rules that read and
write them are in [results.md](results.md) **[obs: work/m6r, work/m6w; code 10b0:002d (save),
10b0:0434 (load)]**.

| File | When | Contents |
|---|---|---|
| `userlist.pit` | on choosing a new student | a text line per student: name, `\|`, file stem (`Uczeń\|usr0001`, CR LF, CP1250) |
| `usrNNNN` + `EXT.DAT` record 0 | on switching student and on exit, when there are records | results, below; `.DT2` for `PIT-L.BNK`, `.DT1` for `PIT-P.BNK` **[data]** |
| `usrNNNN.tst` | on switching student and on exit | test items, below; `00 00` without tests **[obs]** |
| `wpos.dat` | truncated at start, written when an exercise window closes | 36 bytes, 18 words: the exercise window's place and size and its inner windows' **[code 1030:deca]**; only the place and size are read back ([media.md](media.md#standardowe-ustawienia-okien-and-wposdat)) |

**Results file**, little-endian **[code 10b0:002d; obs: a crafted file round-tripped byte for
byte]**:

| Field | Size | Meaning |
|---|---|---|
| N | 2 | record count |
| records | 29 each | one per exercise file tried, oldest first |
| · file | 2 | 1-based entry of the exercise file in its archive's directory |
| · topics | 4 | topic ids from the file's tree code via `TREE_ID.DAT`, 0 = none |
| · percent | 1 | the latest attempt's score |
| · exercises | 15 | latest score per exercise of the file, 200 = not done |
| · day, month | 1 each | date of the latest attempt |
| · year | 2 | |
| · hour, minute | 1 each | |
| · level | 1 | the level's code: record 0 of its `LIST.DAT` (81 `PIT-L1` … 85 `PIT-LM`) |
| M | 2 | progress point count |
| points | 5 each | percent (1), day (1), month (1), year (2) |

**Test file** `usrNNNN.tst`, the same for both banks **[obs: work/m6t/p1–p3.tst; code 1060:0e79]**:
a little-endian u16 count, then per item a Pascal string (length byte, CP1250 text) and one byte.
The items and their use are in [tests.md](tests.md):

| Text | Byte | Meaning |
|---|---|---|
| `&&code` | *k* | test *k* of the code was started |
| `*k*code^ hh:mm:ss   ` | percent | test *k* ended with this score after this time |
| `code` | percent | the code's latest score; one item, moved to the end on each result |

After Test 1 (28 %) and then Test 2 (68 %) of `alg` the file is
`05 00 | 05 "&&alg" 01 | 13 "*1*alg^ 00:02:10   " 1c | 05 "&&alg" 02 | 13 "*2*alg^ 00:02:10   " 44 | 03 "alg" 44`.
In the dump (kind `tests`, for `USR*.TST`): `tests records=N`, `test i value= text=`, and
`tests trailing len= fnv=` for bytes after the last item; a cut file prints what was read and
`record count beyond end` or `record i beyond end`.

In the dump (kind `results`, for `USR*.DT?`): `results records=N`, then per record
`record i file= topics=a,b,c,d percent= exercises=` with the 15 values, `date=d.m.y time=h:mm
level=`; `progress points=M`, `point i percent= date=`; bytes after the last point give
`results trailing len= fnv=`. A cut file prints what was read and one of the errors `record count
beyond end`, `record i beyond end`, `point count beyond end`, `point i beyond end`.
`USERLIST.PIT` is dumped as lines, `WPOS.DAT` as bytes. `tools/studentfixtures.py` writes
made-up files (and every cut of one) for `tools/check.sh`.

## Executables

Every file starting with `MZ` is an executable. The 32-bit offset at 0x3c points to the new header,
whose first two bytes name its format: `NE` for `Pit2000.exe` (Win16), `PE` for `HELP.BIN`,
`HLOAD.BIN` and `CTL3D32.DLL` **[data]**. Only the NE resources are read. The layout below is the
published NE format, written down from Microsoft's documentation; nothing here comes from the EXE's
own code.

**Resource table** (at the new header's offset +0x24, relative to the new header; when it equals the
resident-name table offset at +0x26 there are no resources):

| Field | Size | Meaning |
|---|---|---|
| alignment shift | 2 | offsets and lengths below are in units of 2^shift bytes (8 here: 256 bytes) |
| type entries | | until a type id of 0 |
| · type id | 2 | high bit set: integer type (1 cursor, 2 bitmap, 3 icon, 4 menu, 5 dialog, 6 string table, 9 accelerators, 10 raw data, 12 cursor group, 14 icon group, 16 version); else the offset of a name, from the table start |
| · count | 2 | resources of this type |
| · reserved | 4 | |
| · resources | 12 each | offset (2), length (2), flags (2), name id (2: high bit set for an integer, else a name offset), two reserved words |
| names | | length-prefixed strings, ended by a 0 byte |

`Pit2000.exe` has 173 resources **[data]**: 154 bitmaps (toolbar and button faces, e.g. `ZAD1`/`ZAD2`,
`FRAC1`/`FRAC2`, `MBT1A`…), 12 dialogs (the print, printer set-up, abort and file dialogs of the
Borland library, each also in a `BorDlg` variant), one string table (block 2033: print error
messages), two icons and icon groups, and the menus `PITMENU` and `PITMENU2`. Its own windows (student
choice, scope, chooser, exercise) are no dialog resources; they are built in code.

**Bitmap:** a BITMAPINFOHEADER, the colour table and the pixels, without a file header.

**Menu:** a version and a header offset (2 bytes each); items from 4 + offset. Each item is flags (2);
for anything but a popup (flag 0x10) an id (2); a NUL-terminated text. A popup is followed by its
items. Flag 0x80 marks the last item of a level. Other flags: 0x08 checked, 0x01 greyed.

**Dialog:** style (4), item count (1), x, y, cx, cy (2 each, dialog units); menu, class and caption
(each a NUL-terminated string, the menu possibly `FF` + a 2-byte ordinal); with style flag 0x40 a point
size (2) and a face name. Each item: x, y, cx, cy, id (2 each), style (4), class (a byte with the high
bit set: 0x80 button, 0x81 edit, 0x82 static, 0x83 list box, 0x84 scroll bar, 0x85 combo box; else a
string), text (a string or `FF` + ordinal), and a count byte with that many extra bytes.

**String table:** block *n* holds the strings of ids 16(*n* − 1) to 16(*n* − 1) + 15, each a length
byte and the characters.

In the dump an executable prints `exe lfanew= signature=`; an NE file adds
`ne resource_table= align_shift= resources=`, then one `res type= name= offset= length= flags= fnv=`
line per resource, decoded as `bitmap …` (header fields), `menu …` plus `item level= flags= id=|popup
text=`, `dialog …` plus `control …`, or `string id= text=`. A resource whose data lies past the end of
the file, or that fails to decode, prints `error "<message>"` under its `res` line.

## Not yet parsed

| File | Plan |
|---|---|
| `HELP.BIN`, `HLOAD.BIN` | Delphi helper programs; behaviour reimplemented in M6, not parsed |
| `PIT-SMB.TTF` | loaded by Qt/FreeType from the user's folder (M3) |
| `CTL3D32.DLL` | redistributable, dropped |

## Canonical dump

`pit-tool dump <folder|file>` and `python3 -I tools/pitfmt.py dump <folder|file>` print the same text,
UTF-8, one item per line:

- Header `pitagoras-dump 1`.
- Files in case-insensitive path order. Each starts with
  `file "<path>" size=<n> fnv=<FNV-1a 64> kind=<kind>`, followed by indented detail lines. Archive
  members follow their archive as `"<archive>/<name>"`.
- The kind is chosen by magic first (archive, `RIFF`, `BM`, `MZ` → `exe`, `3F 5F 03 00` → `hlp`), then by name: `.EXF` → `exf`; any other
  archive member or `PIT.LST` → `strings`; `PIT.NAM`, `PIT.CNT`, `*.URL` → `lines`; `BANK.CFG` → `text`;
  `PIT.CFG`, `PIT.WTS`, `ZK.DAT` → `bytes`; everything else → `opaque` (header line only).
- Strings are quoted: CP1250 characters as UTF-8; `\` and `"` escaped; bytes below 0x20, 0x7F and the
  five undefined CP1250 bytes (0x81, 0x83, 0x88, 0x90, 0x98) as `\xHH`.
- Content hashes are FNV-1a 64-bit in 16 lowercase hex digits.
- Every layout fact is printed, including damage: `layout gap|overlap|trailing`, `riff overrun`,
  `riff pad_missing`, `riff size_beyond_file`, `riff trailing … fill=`, `bmp off_bits_differs`.
  A failed parse prints `error "<message>"` with the same message in both readers.
- A help file (`hlp`) prints, in reading order: `hlp directory=` and one `hlp file name=` per internal
  file; `system …` and its records; `context hash= topic=`; `title topic= text=`; `ctxomap`; `font …`
  (faces and descriptors); `phrases …` and one `phrase index= text=` each; `topic block …`; one
  `link pos= type= …` per topic record, followed by `topic …`/`title`/`macro` (topic headers) or
  `display`, `table`, `para …` and one line per string or command (`text`, `font`, `par`, `break`,
  `tab`, `picture`, `jump`, `macro`, `external`, `hotspot_end`, …); then `pictures file=` and one
  `picture …` per picture with the hash of its unpacked pixels, and `hotspot …` lines. Damage stops
  the reading; what was read before it is printed, then the `error` line.

The dump holds only hashes and decoded text, so it is derived from the original: keep it in `work/`,
never commit it.
