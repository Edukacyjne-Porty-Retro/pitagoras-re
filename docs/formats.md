# File formats

Formats of the Pitagoras 2000 data files, as read by `core/` (C++) and `tools/pitfmt.py` (Python
reference). Evidence labels as in [PLAN.md](PLAN.md): **[data]** checked byte-exact over every file,
**[code]** traced in the EXE (Ghidra address, see [re-notes.md](re-notes.md)), **[unconfirmed]** otherwise.

All integers are little-endian. All text is Windows-1250 (CP1250) unless stated otherwise.

Acceptance (milestone M1): both readers produce byte-identical [canonical dumps](#canonical-dump)
over all 83 files and 902 archive members, with no parse errors, and also agree on 1000 damaged copies
(`tools/check.sh`).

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
| `Pit2000.exe`, `HELP.BIN`, `HLOAD.BIN`, `CTL3D32.DLL`, `PIT-SMB.TTF`, `PIT.HLP` | not parsed in M1; see [Not yet parsed](#not-yet-parsed) |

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
| `LIST.DAT` (per level) | first: archive number (`51` … `85`); then `<key>#<file>`: key is a topic id (`22`) or a test code (`mgra`, `alg`); file is an `.EXF` member |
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
| `BANK.CFG` | `pit-p.bnk`, no line end | active exercise bank **[unconfirmed]** |
| `PIT.NAM` | `Uczeń` + CRLF | default student name: pre-fills "Wybór ucznia" **[obs]** |
| `PIT.CFG` | 9 bytes `00 01 01 01 00 00 ff 01 01` | eight settings read in a row: six bytes, a 2-byte value at offset 4, two more bytes (reader 1000:30a6, writer 1000:4ac9) **[code]**; what each one is set by is for M5 **[unconfirmed]** |
| `PIT.WTS` | 1 byte `00` | a probe: the EXE opens it and reads one byte to test that the data folder is readable, and ignores the value (10c8:000a) **[code]**; written at start-up **[obs]** |
| `ZK.DAT` | 11 bytes `01` | eleven flags read into a dialog (1008:0048) **[code]**; which dialog is for M5 **[unconfirmed]** |

## Not yet parsed

| File | Plan |
|---|---|
| `Pit2000.exe` | NE resources (toolbar and UI bitmaps, cursors, menus, dialogs) are read from the user's EXE in M5 |
| `HELP.BIN`, `HLOAD.BIN` | Delphi helper programs; behaviour reimplemented in M6, not parsed |
| `PIT-SMB.TTF` | loaded by Qt/FreeType from the user's folder (M3) |
| `PIT.HLP` | WinHelp 4, parsed at run time for the help viewer (M6) |
| `CTL3D32.DLL` | redistributable, dropped |

## Canonical dump

`pit-tool dump <folder|file>` and `python3 -I tools/pitfmt.py dump <folder|file>` print the same text,
UTF-8, one item per line:

- Header `pitagoras-dump 1`.
- Files in case-insensitive path order. Each starts with
  `file "<path>" size=<n> fnv=<FNV-1a 64> kind=<kind>`, followed by indented detail lines. Archive
  members follow their archive as `"<archive>/<name>"`.
- The kind is chosen by magic first (archive, `RIFF`, `BM`), then by name: `.EXF` → `exf`; any other
  archive member or `PIT.LST` → `strings`; `PIT.NAM`, `PIT.CNT`, `*.URL` → `lines`; `BANK.CFG` → `text`;
  `PIT.CFG`, `PIT.WTS`, `ZK.DAT` → `bytes`; everything else → `opaque` (header line only).
- Strings are quoted: CP1250 characters as UTF-8; `\` and `"` escaped; bytes below 0x20, 0x7F and the
  five undefined CP1250 bytes (0x81, 0x83, 0x88, 0x90, 0x98) as `\xHH`.
- Content hashes are FNV-1a 64-bit in 16 lowercase hex digits.
- Every layout fact is printed, including damage: `layout gap|overlap|trailing`, `riff overrun`,
  `riff pad_missing`, `riff size_beyond_file`, `riff trailing … fill=`, `bmp off_bits_differs`.
  A failed parse prints `error "<message>"` with the same message in both readers.

The dump holds only hashes and decoded text, so it is derived from the original: keep it in `work/`,
never commit it.
