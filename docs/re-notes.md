# Reverse-engineering notes

Addresses are Ghidra `segment:offset` for `Pit2000.exe` (MD5 `1cd07aee6ad18ec125a5043b86ac75c2`). Ghidra
numbers NE segment *n* as `0x1000 + (n-1)*8`; the NE segment number is given in brackets. Evidence labels as
in [PLAN.md](PLAN.md).

## Recreating the Ghidra project

1. Project `work/ghidra/pitagoras.gpr` (git-ignored). Import `Pit2000.exe` (Ghidra detects
   `x86:LE:16:Protected Mode`, NE, and applies its Win16 `.exports` symbol files).
2. Before the first analysis set: *Decompiler Parameter ID* on, its *Prototype Evaluation* `__stdcall16far`,
   *Stack.Create Param Variables* on. Then run auto-analysis (about a minute).
3. Borland Pascal procedures use the Pascal convention: arguments are pushed left to right and the callee
   pops them. `__stdcall16far` gets the stack cleanup right but lists the parameters in **reverse**
   order: Ghidra's `param_1` is the *last* Pascal argument.
4. String constants live in the code segment as Pascal strings and are loaded as immediates
   (`mov di, imm; push cs; push di`), so Ghidra makes no references to them. Find them with a byte search
   (length byte + text), then search for the offset as an immediate.
5. Far calls show as `lcall 0:ffff` in a raw `objdump` of a segment; only Ghidra resolves the
   relocations.

## Runtime library (Borland Pascal 7 for Windows) [NE 38, Ghidra 1128]

**[code]**, named in the Ghidra project:

| Address | Name | Rule |
|---|---|---|
| 1128:0388 | `RTL_IOResult` | returns `InOutRes` (`DS:33BE`) and clears it |
| 1128:038f | `RTL_IOCheck` | `{$I+}` check: if `InOutRes ≠ 0`, run-time error `InOutRes` |
| 1128:03c5 | `RTL_RangeOverflowError215` | run-time error 215 (arithmetic overflow, `{$Q+}`) |
| 1128:03cb | `RTL_StackCheck` | `{$S+}` stack check, error 202 |
| 1128:0d5f / 0da3 | `RTL_Assign` / `RTL_ResetRecSize` | `Assign`, `Reset(f, RecSize)` |
| 1128:0e8e | `RTL_BlockRead` | `CX := Count·RecSize` (16-bit), `int 21h/3Fh`, then `Records := BytesRead div RecSize`; without a result variable, `Records ≠ Count` sets `InOutRes := 100` |
| 1128:0ef6 | `RTL_Seek` | `int 21h/42h` at `Pos·RecSize` |
| 1128:219e | `RTL_Move` | `Move` |

The program's own exit handler (code near 1000:5fad) shows `"Wystąpił błąd o numerze <ExitCode>.
Program zostanie zakończony."`, so the number is the Turbo Pascal run-time error code.

## Start-up [NE 1, Ghidra 1000]

`App_Startup` (1000:60e0) **[code]**:

1. Opens `control.dat` and closes it again: an existence check only (`RTL_IOResult`; on failure it
   beeps and halts).
2. Creates the splash window `TSplashWindow_Init` (1000:5d33) with `n_wait.bmp`, a popup with style
   `0x90800000` (`WS_POPUP|WS_VISIBLE|WS_BORDER`).
3. Then reads `bank.cfg`, creates its fonts (`CreateFont` ×7) and continues (not traced yet).

**[obs]** Before step 2 the program creates `pit.wts` and writes one byte (Wine `+int21` trace).

## Archives [NE 25, Ghidra 10c0; NE 26, Ghidra 10c8]

- `OpenDataFile` (10c8:0153): `Reset(f, 1)` on the name, first tried under a prefix path
  (`10c8:0149`), then as given. **[code]**
- `ResArchive_Open` (10c0:0588): opens the archive, seeks to 5, reads the entry count (capped at 0x3FF),
  and builds a table of 12-byte entries {far pointer to name, offset + 5, size}. That is the "+5" rule
  found from the data. If the archive cannot be opened, it shows a message and halts. **[code]**
- `ResArchive_OpenEntry` (10c0:03c0): looks the name up. If found, it copies the archive's 128-byte
  `FileRec` into the caller's and seeks to the entry; **if not found, it opens a loose file of that name
  instead**. A port should keep that fallback in mind (a loose file overrides nothing; it is used only
  for names missing from the archive). **[code]**
- `ResFile_ReadString` (10c0:018e) reads one short string (u8 length, bytes);
  `ResFile_ReadXorString` (10c0:00ea) does the same and XORs every text byte with 4. The XOR reader
  is called from 15 places (1000:41ed…, 1020:1efa…, 10b8:06a1…); per the data, only for `.EXF`. **[code]**
- `Bmp_LoadFromFile` (1088:0169) [NE 18]: reads the 14-byte `BITMAPFILEHEADER`, allocates
  `bfSize − 14`, reads the rest in 0x8000-byte chunks, builds the bitmap with `CreateDIBitmap`, and
  returns width and height. It places the pixels after a colour table of 0 entries for 24 bpp and
  2^bpp otherwise, ignoring `bfOffBits` and `biClrUsed` (code before `CreateDIBitmap`). **[code]**

## Markup [Ghidra 10b8, 1030, 1068, 1078]

Rules written up in [markup.md](markup.md).

- `ExerciseFile_Load` (10b8:0656): header, then per exercise the line list and the field searches.
  `ExLines_Find` (10b8:04d9) returns the first line in the window that contains a key (0 if none);
  `ExLines_FindRequired` (10b8:03fc) shows a message box and calls `TerminateApp` instead. Keywords
  are Pascal strings in the code segment at 10b8:0565–0646. Consumed lines become `---` (10b8:059e).
  The punctuation spaces (`markup.md`) are two copies of one loop: 10b8:0a62–0afe over the exercise
  text (field +0x49, skipped with the text search when the last parameter, at BP+6, is non-zero) and
  10b8:1149–11e5 over the question text (+0x9d); the test is the byte ranges 0x2c–0x2e and 0x3a–0x3b
  and a following byte other than 0x20, then `Insert(' ', s, i+1)` (1128:180c). The help (+0xad) and
  the pictures (+0xb3) are not touched.
- `HelpPages_Prepare` (1030:2ef6): `\inside`, `\firstfree`, the leading `[NX]`.
- Hints window: `HintsWin_NextHint` 1030:2dd3 (the *Wskazówka* button: reveals a page, sends 0x4d2
  with the page's cost from page object +0xa3 to the exercise window), `HintsPage_Reveal` 1030:419d
  (next page: +0xa0 first unrevealed line, +0xa2 pages revealed, +0xa3 cost, +0x9f more pages;
  Pascal constants `[NX]`, `\lose`, " " at 1030:4190), `HintsWin_Setup` 1030:290b (re-reveals when
  +0x44 is set, without 0x4d2). `ExerciseWin_HintPenalty` takes the cost as
  its message's wParam; that 0x4d2 is routed to it is inferred from the observed charges.
- Timing: the only "Czas" strings are in test results (`TestResult_Paint` 1060:0353, "Wynik:",
  "Czas:", "godz.", "min.", "sek."; and "Czas rozwiązywania:" at 1030:b702 near "Uczeń:",
  "Osiągnięty wynik:"). The 0x113 timers of segment 1030 are short blink timers (50 or 300 ms,
  counter +0x8e), so exercises are not timed.
- `TextPage_Paint` (1030:4622): the line classes; the math segments go to 1078:0ab1 (measure) and
  1078:0617 (draw). Its keywords are at 1030:45ba–461c.
  Page rule at 1030:54b7–5598: a line containing `[NX]` (string 1030:460c), or the line index
  reaching the revealed count (local 0xfcd2, from object +0xa8 + 1), adds 10 to y (object +0x8f),
  draws MoveTo(0, y)/LineTo(+0x2d, y) unless object +0x8d is set, then adds 10 again. Seen in the
  hints window's trace (`render.md#text-pages`).
- `Picture_Draw` (1068:1572): one `RTL_Pos` test per keyword, keywords from 1068:144f; a
  near-copy at 1068:8224 measures (1068:823c).
- Math substitution table: 1130:21f4, entries of 23 bytes (`string[10]` name, `string[11]`
  replacement; `|` switches to the symbol font).
- RTL string helpers in 1128: `RTL_Pos` 176e, `RTL_Delete` 186b, `RTL_Insert` 180c, `RTL_ValInt` 2052.
  With the `__stdcall16far` prototype Ghidra shows their arguments in reverse order.

## Maths renderer [Ghidra 1078]

Rules written up in [render.md](render.md).

- `Math_Draw` (1078:0617) and `Math_Measure` (1078:0ab1): the preparation pass of a `$…$` segment,
  then `Math_Box`. `Math_Measure` also sets the text colour and adds 25 to both heights when the
  segment has `\atp`. Their strings and character sets: 1078:05e4–0616 and 1078:0a7b–0ab0 (same set).
- `Math_TextSpaces` (1078:002b): spaces after `xt{` become F2 up to the next `}`.
- `Math_Box` (1078:0fb8): recursive layout, arguments (mode, &U, draw, &H, &W, &small font,
  &base font, y, x, string, dc). Box rewrites at 1078:0f5b–0f97; symbol set at 1078:0f98.
- Glyph strings for `TextOut` in DS: 258c `A` (height probe), 258e AF, 2590 AD, 2592 `yes_b`,
  2598 `no_b`, 259d E6, 259f E8, 25a1 F3, 25a3 F5, 25a5 F6, 25a7 F8.
- Fonts: `App_Startup` 1000:63e0–6480 creates them; handles in DS 4238 (base), 4236 (small),
  4234 (PitagorasSymbol). `TextPage_Paint` passes 4236/4238 to the maths.
- `GDI` calls in Ghidra's output show their arguments reversed (Pascal order): `TEXTOUT(seg, count,
  str, strseg, y, x)`, `MOVETO(seg, y, x)`, `RECTANGLE(seg, bottom, right, top, left)`.


## Picture interpreter [Ghidra 1068]

Rules in `docs/render.md#pictures`; addresses here.

- `Picture_Draw` 1068:1572 (dc, lines, font, y, var maxRight, var maxY): keyword chains at
  16b4 (`\window`) … 24ee (`\draw`), then 2678 (`\axis`), then 281d (`\segment`) … 6902
  (`\ellipse`); strings at 1068:144f–1565. Frame: left/top/right/bottom at BP-0x70/-0x72/-0x74/-0x76,
  sx BP-0x24, sy BP-0x2a, x and y ranges BP-0x68/-0x6e, the `\scale` values at BP-0xa6/-0xb8/-0xb2/-0xac
  (and -0xf4/-0xfa for the plain mapping), text colour BP-0x2c/-0x2e/-0x30, pen style BP-0x23d
  (DS:1f24 solid, DS:1f25 dotted).
- `Picture_Measure` 1068:823c: the same interpreter without drawing; its y mappings (74dd, 7133)
  keep min |Y − y| in the caller's BP-0x118 (starts at 20000).
- `PicArg_Real` 00a2, `PicArg_Int` 02d5 (number parser 1080:0904, shared with answers);
  `Pic_MapX` 0bff, `Pic_MapY` 07b4, `Pic_AxisMapX` 08c7, `Pic_AxisMapY` 0438, `Pic_DrawAxes` 0ccf.
- Runtime: `RTL_Round` 1128:11d8 (FISTP, default rounding), `RTL_Sin` 121d and `RTL_Cos` 1221
  (one kernel 126d, CL = 0 or 2; zero gives 1 only for CL = 2).
- Constants: 1068:0cc7 = 3.0 (tick threshold), 0ccb = 1.0, 14d4 = π (extended), 14f2 = 2.0,
  14f6 = 3.0, 156e = 180.0; DS:1f26 "1", DS:1f28 "0", DS:1f2a "1".
- Plots: `\squarefn` 2b48, `\cos` 2e2f, `\ctg` 309d, `\ftrln` 3552, `\twofn2` 3bb1, `\tg` 3f4a,
  `\sin` 4440, `\powerln` 46ae, `\logln` 4a34, `\cube` 4e2e, `\cubeoversqr` 50e8, `\poly4` 5486,
  `\poly6` 5869, `\cls` 5d71, `\sqrbsqrt` 5d95, `\sqroversqr` 6353. Frame: p1… at BP-0xbe, -0xc4,
  -0xca, … (6 bytes each), x BP-0x82, step BP-0x7c, y BP-0x88, first-point flag BP-0x5b. Runtime:
  sqrt 1128:1219, ln 1229, exp 122d (and arctan 1225, unused here). The y multiplier DS:3aac is
  only ever set to 1 (by `\scale`, 1068:1d35 and twin 894a).
- `Picture_Measure` draws into a memory DC (CreateCompatibleDC of DS:41ee, 1030:51f2), so it
  shows nothing; its plot loops map every point, which counts toward the picture's placement.
- Number parser 1080:0904 is an expression evaluator; 1080:0766 is its `*`/`/` level.
- Callers: `TextPage_Paint` 1030:526f / 52f9 (block handling 1030:50c1–5379, flag DS:3a9e,
  heights DS:3a9c), plus 1030:a3ed and 1030:bc8d (not looked at yet).
- `HelpWindow_Init` 1030:5dc3: the hint / solution / textbook window ("Wskazówki",
  "Rozwiązanie zadania", "Podręcznik"); its flag argument sets the text page's byte +0x8d.
## Answers [Ghidra 1070, 1080]

Rules in [answers.md](answers.md).

- `Eval_Expression` 1080:0904 (var error, var value, text): nested procedures `Eval_NextChar` 0002,
  `Eval_Sum` 0834, `Eval_Product` 0766, `Eval_Power` 06a1, `Eval_Signed` 0633, `Eval_Primary` 00d3,
  `Eval_Fact` 0067. Strings 1080:08fa `pi`, 08fd `3.14`, 0902 `0`. Function names DS:25ca (7-byte
  `string[6]`, ABS … FACT), digit set DS:25aa, 10.0 at 1080:00cf, 0.0 at 1080:069d.
- `Answer_Check` 1070:0bc9 (self): typed answer at self+0xab, correct answers a collection at
  self+0x47 (count +0x4b, `At` 10d8:04a9), `\evaluate` flag at self+0x4d (inferred from the two
  branches **[unconfirmed]**). Verdict: `SendMessage(GetParent(GetParent(self+4)), 0x6c6 / 0x6c7)`;
  bad typed expression: `MessageBox` DS:20a2 "Błąd w wyrażeniu!", title DS:20b4 "Komunikat". Its
  strings are at 1070:0b6a–0bc6 (`*`, `+`, `\frac`, `/`, `|`, `\`, ` `, `i*`, `i`, `p/`, `p)`,
  `p(`, `)S`, `)s`, `*p*`, `*pi*`, `s(`, `sqrt(`, `**`, `pi`, `3.1415926`, `)(`, `SQRT`, `(`, `)`,
  `S(`, `((`, `I`, `PI`); symbol pairs DS:201c (12-byte records: `string[6]`, `string[4]`); no
  caller (a method).
- `Answer_EqualAsFunctions` 1070:04f1 (correct, typed): variable set 1070:04b8, variables
  DS:2093 (`AaBbCcXxYyZzMm`), start 0.1 as a Real in its locals, step 0.09221 at 1070:04dd and
  limit 1.3 at 1070:04e7 (extended), `Str(v:2:2)` and `Str(x:4:4)` + `Val` (1128:2083, 20dd).
- `RTL_Trunc` 1128:11b9 (FISTP with the chop control word); `RTL_StrPCopy` 1120:009f.
- `RTL_Round` 1128:11d8 (FISTP with the default control word: nearest, ties to even).
- Exercise window (1030), self = the window: exercise list self+0x594 indexed by self+0x115
  (`LES DI,[list+i*4-1]`), current question self+0xb6, question records 0x68 bytes from record+0x51
  (+0x9d text lines, +0xa3 `\points` byte, +0xa4 `\evaluate`, +0xa5 `\length`, +0xa6 `/C/`
  collection, +0xac `/W/` byte, +0xad help lines, +0xb3 picture lines); exercise record +0
  `\disabled`, +1 `\globalexit`, +0x4f question count. Per question: self+0x5c6[q] points left,
  self+0x642[q] done, self+0x623[q] help pages revealed, self+0x5e5[q] help scroll. The answer
  field object is self+0x116; self+0x9b a preview mode that skips scoring, self+0xb0 test mode.
  - `ExerciseWin_Init` 1030:e336, `ExerciseWin_PaintHeader` 1030:d1b5 ("Zadanie za", "Do
    uzyskania", "ODP:" in teacher mode DS:422f).
  - `ExerciseWin_AnswerCorrect` 1030:71ea, `ExerciseWin_AnswerWrong` 1030:7f0a (strings DS:17fe
    "Odpowiedź poprawna.", DS:181e "Bardzo źle!" whose tail DS:1825 is the "źle!" box, appended
    lines at 1030:71ac and 7ecf). Both end with `SendMessage(0x44c, 100 / 0x58)` when every question
    is done.
  - `ExerciseWin_HintPenalty` 1030:96fe (message wParam = `\lose` amount), `ExerciseWin_EndScore`
    1030:8dc6 (wParam 100, 0x58, 0x32 or other; 100.0 single at 1030:8dc2; results 200 = not done;
    writes to the collections DS:4022 and DS:401e), `ExerciseWin_Niedostateczny` 1030:7030 (DS:17d0;
    reached with wParam 100 from 0x456: test mode +0xb0 → 0x44c 0x58; one question or
    `\globalexit` → box, 0x44c 0x32; else 0x44c 0), `ExerciseWin_Close` 1030:6ce5 (sends 0x456 with
    100 instead of closing when the touched flag +0x96 is 1, the wParam is not 99 and +0x9b is 0;
    +0x96 is cleared in `ExerciseWin_Init` and set at 96fe, 71ea, 7f0a, and always in test mode).
- Answer field (1070): `AnswerField_Key` 1070:48d5 (keys and cursor moves; allowed keys set
  1070:489d, cursor-position glyphs set 1070:487b, inserted symbols 1070:48bd–48d1),
  `AnswerField_Clear` 1070:02c2 (`||`), `AnswerField_FillTeacher` 1070:2bae, the toolbar buttons
  1070:034a–046a (`AnswerField_BtnPi` …, each `SendMessage(WM_CHAR, c)`).
  The repaint 1070:6427 (rewrite, T/N rule, layout, cursor clamp, the XOR caret), the caret blink handler
  1070:2957 (flips +0x4e and XOR-draws the caret when it has the focus, else invalidates its box), the mouse handler 1070:3393, the power button 1070:4127, fraction 1070:4189, root
  1070:44c3, the key-down handler 1070:47e8 (arrows as VK + 500, Delete as 0x222, F1, Return as
  0x43c), the editor-mode layout entry 1078:0177 and its character path in `Math_Box` 1078:0fb8
  (stops, lowercase variables, the YES_B/NO_B bitmaps; strings DS:2592 `yes_b`, DS:2598 `no_b`).
  Rules in `answers.md#the-answer-field`.

## Exercise window, tips, hint pictures [Ghidra 1030, 10a0]

- `ExerciseWin_Init` 1030:e6ec–ef2c: the toolbar buttons and their tips (strings in DS); the hint
  pictures window "Wskazówki - rysunki" (DS:1905) made at 1030:ec7c, class constructor 1030:a2e7,
  kept at +0xbd; MBT10 at +0x160, made disabled.
- `ExerciseWin_SyncHintPictures` 1030:0816: shows the hint pictures window and enables MBT10 when the
  hint page's list (+0x93, count +0x97) has more than 2 lines and +0xb4 is set; re-sizes it when the
  count differs from +0xb2.
- `PicturePane_Size` 1030:a39a: the picture pane's and hint pictures' first-paint sizing
  (largest mapped x + 50, y + 60).
- `QuestionWin_Init` 1030:9e5a and `QuestionWin_Size` 1030:afce: Pytanie's size from its text.
- Sizes (read from the EXE with objdump, not named in Ghidra yet): the exercise window's `WM_SIZE`
  1030:a808, `WM_GETMINMAXINFO` 1030:281f; Pytanie's `WM_MOVE` 1030:9c7a and `WM_SIZE` 1030:9f79 (DMT
  DS:1340); the hint pictures' 1030:a0cf and a494 (DS:13b0); Wskazówki's 1030:0206, a57a and
  `WM_GETMINMAXINFO` 2c89 (DS:1568); Odpowiedź's `WM_MOVE` 1070:0084 (DS:1f34); Obrazki's `WM_SIZE`
  1030:24ed (DS:12dc); the caption's `WM_LBUTTONDOWN` 10a0:24ed (DS:2c44).
- `ExerciseWin_ShowQuestion` 1030:0a44: switching questions (copies the answers to the field,
  re-sizes Pytanie, repositions the windows).
- `TextPage_Paint` 1030:559f → 5a5b–5abb: picture lines without `\inside` appended to +0x93.
- `BitmapButton_Init` 10a0:5470 (tip text at +0x18d), `BitmapButton_MouseMove` 10a0:57f3 (timer
  0x113, 504 ms), `BitmapButton_Timer` 10a0:566d, `BitmapButton_ShowTip` 10a0:1421, `ToolTip_Init`
  10a0:16fb; the tip font DS:402a from `App_Startup` 1000:63aa.
- `AnswerField_Init` 1070:3a4d: the answer field's keys and tips (symbol tips at DS:20be).

## Settings files

- `PIT.CFG`: read at 1000:30a6, written at 1000:4ac9, eight fields (globals 1130:4142, 4104, 4105,
  3cdc, 2e66 (2 bytes), 3414, 33fc, 341a).
- `PIT.WTS`: 10c8:000a opens it with record size 1 and reads one byte; only success matters.
- `ZK.DAT`: `ResultsPrintout_Init` 1008:0048 (the Drukuj wyniki printout, [results.md](results.md#drukuj-wyniki)) reads 11 bytes into its object at +0x0e; also used at 1010:00c6, 1010:0dd3.

## Catalog: Zakres, levels, chooser [Ghidra 1010, 1020, 10a0]

Rules in [catalog.md](catalog.md).

- 1010:00c5 `Zakres` set-up: reads `ZK.DAT` and sets the scope picture and the five boxes.
- 1010:029a `Zakres` OK: writes `ZK.DAT`, `BANK.CFG` (names at 1010:0272 `pit-p.bnk`, 1010:027c
  `pit-l.bnk`) and `PIT.LST` (`E` + `MOD.DAT` entry *k* or *k* + 5 per ticked box, then `/E/`).
  The class names beside the boxes are Pascal strings at 1130:06c8–089f.
- 10a0:0441 loads the levels: `PIT.LST` records `E` (archive, into the collection at DS:48b4, at
  most 8) and `S`, up to `/E/`; each archive's `LIST.DAT` is read and its `COUNT.DAT` summed.
- 1020:1be7 builds the chooser list: the topic's ids between `[` `]` split at `,`; each `LIST.DAT`
  record split at the first `#`; `Pos(id, key) > 0` takes it, once per matching id; constants at
  1020:1bcc (`[`, `]`, `,`, `#`, `1`, `2`, `\ex`, `name.dat`).
- 1020:2336 reads a file's first record and tests for `\ex` in its first 20 bytes (example or not).
- 1020:2d33 labels the entries: `W_EXER` (PIT.WRD record 0x28) or `Przykład`, `N`, and the level's
  `NAME.DAT` in parentheses; LB_INSERTSTRING in order.

## Results [Ghidra 1000, 1018, 1020, 1028, 1030, 1090, 10a0, 10b0, 10c0]

Rules in [results.md](results.md), layout in [formats.md](formats.md#student-files).

- 10b0:002d saves and 10b0:0434 loads the results file; 10b0:07bd adds a finished attempt,
  10b0:0895 builds the record. The record in memory has the file's layout shifted by 2 (+2 file,
  +4 percent, +6 exercises, +0x15 topics, +0x19 date, +0x1f level).
- 10c0:01f4: a member's 1-based index in an archive's directory. 10a0:0b89: topic ids of a tree
  code from `TREE_ID.DAT`.
- 1028:0ef1: the stem of a new student. 1018:0002: choosing a student (saves the previous one,
  clears the session list at DS:401e, computes Przed into 3e02–3e04).
- 1090:0ad5: totals of a group. 1090:06e0: exit summary set-up (adds the progress point).
  1000:21e7: the Postępy command (adds the progress point).
- 1020:0fe5: the chooser's selection, "Poprzedni wynik". 1030:697e: the exercise a file opens with.
- 1090:1bbc paints Wyniki ogólne, 1090:43db Bieżąca sesja, 1090:3806 Postępy, 1090:4a78 the chart
  axes, 1090:4103 the date labels; 1090:2ea6 sets Postępy's first point.

## Tools [Ghidra 1000, 1030]

Rules in [tools.md](tools.md). All are `WinExec` calls; the strings are at DS:030c and DS:0350
("calc.exe"), DS:0315 "Brak kalkulatora.", DS:0327 "Problem", DS:172a "pbrush.exe", DS:1838
"notepad.exe zadanie", and in the code segment 1000:2e8b ".txt", 1000:2e90 "notepad.exe ".

- Main window DMT DS:00c0: command 305 (0xa131) → `Cmd_Notes` 1000:1757 (sends 0x424), 0x424 →
  `Main_OpenNotes` 1000:2e9d (DS:3962 is the student's stem, set in 1028:1056), command 306
  (0xa132) → `Cmd_Calculator` 1000:16e8, 0x448 → `Main_CalculatorButton` 1000:0fac.
- Exercise window DMT DS:1614 (27 entries): 0x457 → `ExerciseWin_Notes` 1030:97da, 0x458 →
  `ExerciseWin_PictureEditor` 1030:2800.

## Textbook and examples [Ghidra 1000, 1030]

Rules in [textbook.md](textbook.md).

- `Cmd_OpenTextbook` 1000:19a5: the Podręcznik tab's topic, through `podrls.dat`, `gpos.dat` and
  `podr.dat` (names at 1000:1975–199e with " ", "[", "]", "/E/", "=", ".topic"); "Brak tematu." and
  "Informacja" at DS:0360; the window placed from `GetSystemMetrics`, or at the open one's place.
- `HelpWindow_Init` 1030:5dc3, VMT DS:15c4, DMT DS:1568: 0x709 → `HelpWin_ShowExamples` 1030:5c14,
  button 0x563 → `HelpWin_ExamplesClicked` 1030:5c45 (ids into DS:489e, title into DS:3cf4, then
  0x629 with wParam 100 to the main window). The text page's VMT DS:1518, DMT DS:14d4: 0x115 →
  `TextPage_VScroll` 1030:3c0a (real arithmetic; +0x50 the top record, +0xa8 the record count).
- Main window DMT DS:00c0 (64 entries): 0x629 → `Main_OpenChooser` 1000:3b05 (the chooser with
  examples), command 401 → `Cmd_Glossary` 1000:177f (sends 0x422; 0x422 → 1000:48a5, the glossary window 1028:6142; unreachable, [ui.md](ui.md#menus-and-the-menu-checklist)); 0x9e6 → 1000:02ff (shows or hides Tematy's Przykłady, +0x6e). `App_Startup` 1000:60e0 compares ParamStr(2) with `182021` (clears DS:4154) and ParamStr(1) with `120281` (DS:422f, DS:3a88). `Main_OpenExercise` 1000:3740 opens the
  chosen file, in example mode for wParam 100.

## Tests [Ghidra 1000, 1030, 1060, 1090]

Rules in [tests.md](tests.md).

- `TestsTab_Build` 1060:1712 reads `mtree.dat` (string at 1060:16fa) and `TESTS.DAT`, matching the
  codes with the levels' `LIST.DAT` keys; +0x4c the "last section" flag. `TestsTab_AddTests`
  1060:0e79 adds a section's test rows; its constants at 1060:0e4b: `#`, `*`, `%`, `[`, `]`, `&&`,
  nine spaces + `%Test `, `[10]`, `|`, `-`, `^`, `^[10]`. `TestResult_Paint` 1060:0353 is the panel.
- Test mode is the exercise window's +0xb0. `TestResultDlg_Paint` 1030:b72a draws "Wyniki testu";
  it reads the time from a string at +0x7a.
- `TestsOverall_Init` 1090:229b sizes Wyniki testów, `TestsOverall_Paint` 1090:2937 draws it (labels
  at 1090:2907). 1090:205f sends 0x715 to the parent, which computes the figures; the handler was
  not found. `Cmd_TestResults` 1000:0fe7 opens it after sending 0x4c0 to Tematy.

## Media: Pomocnik, sounds, window positions [Ghidra 1000, 1030, 1090; HELP.BIN]

Rules in [media.md](media.md).

- Pit2000: `Main_StartPomocnik` 1000:01b3 (message 0x5a9), `Cmd_Pomocnik` 1000:1464 (520),
  `Cmd_Sound` 1000:13a6 (521), `SoundButton_Click` 1000:22c9, `Cmd_StdWindows` 1000:4d08 (515),
  `Main_Close` 1000:3287 (sends 0x4c7), `Main_Goodbye` 1000:3627 (remark 28),
  `ExerciseWin_LoadPos` 1030:db56 and `ExerciseWin_SavePos` 1030:deca (`wpos.dat`),
  `PlayPageSound` 1030:3686 (disabled by DS:2dad = 1). The Pomocnik's window handle is DS:4156,
  the sound toggle DS:4144 (state byte +0x4d), the sound flag DS:3cdc, the sound lists DS:4148
  (`*.snc`) and DS:414e (`*.snw`), the Tematy quiet flag DS:2dac.
- HELP.BIN (Delphi, imported into the same project; Ghidra does not decompile it, read with
  objdump): the form's message table at 0x42c28f (0x464 → 0x42c2f8, 0x465 → 0x42c2ec,
  0x4c7 → 0x42c2dc), the remark handler 0x42c318, Timer1Timer 0x42c820, FormCreate 0x42c8d8,
  FormClose 0x42cad8, the animation names at 0x42d8ac (21-byte entries), the last remark at
  0x42e768, the counter at form +0x1e8.

## Keyboard [Ghidra 1000, 1010, 1020, 1028, 1060, 10a0, 10a8]

- Message tables: a BP7 DMT is a word parent, cache index, cache entry, count, then `count` message
  numbers and `count` far pointers; the pointers are relocations (to movable entries, so through
  the entry table). Scanning the data segment for runs whose pointer slots are all relocations
  finds them (some matches start inside another table's index list, e.g. DS:0b04 inside DS:0aec:
  drop those). A VMT names its DMT at +4 (size at +0, −size at +2); constructors push the VMT
  offset (`MOV AX, vmt; PUSH AX`), which `search_bytes` finds. Rules: [ui.md](ui.md#keyboard).
- `WM_KEYDOWN` handlers: `Window_KeyDown` 10a8:012b (base DMT DS:2dae, F1-F10 to the parent),
  `Main_KeyDown` 1000:493c (F2-F6 call the main window's own messages 0x420 Wyniki ogólne
  `Main_OverallResults` 1000:2488, 0x421 `Main_SessionResults` 1000:24fa, 0x427 `Cmd_Progress`
  1000:21e7, 0x424 Notes 1000:2e9d, 0x672 `Main_OpenZakres` 1000:1657; F7 builds the student
  dialog VMT DS:10de as `Cmd_ChooseStudent` 1000:2f83; F8 sends `WM_LBUTTONDOWN` at (3, 0) to the
  sound toggle DS:4144; F9 `About_Init`), `TematyList_KeyDown` 1060:3b0a (VMT DS:1d5e, three
  instances in `Tematy_Init`), `ChooserList_KeyDown` 1020:0099, `Chooser_KeyDown` 1020:0167,
  `Zakres_KeyDown` 1010:0090, `StudentDialog_KeyDown` 1028:030b, `Control_ForwardFKeys` 1050:04bf;
  F1-only handlers at 1018:0ec4, 1018:0ef6, 1028:01da, 1028:033d, 1028:586a (glossary), 1028:6663,
  1028:6ee4, 1090:0f8a, 1090:0fc2, 1090:0ff9, 1090:1033, 1090:223b.
- Unreachable: `Cmd_LanguageDialog` 1000:36aa (command 105) → `LanguageDialog_Init` 1028:71e7
  (caption PIT.WRD record 25 "Source Language", a `CheckList_KeyDown` 10a0:2c9f list of every
  third record of DS:3cde, OK); `Main_OpenTextWindow` 1000:48f0 (message 0x423, no sender found)
  → VMT DS:1056, `TextWindow_Init` 1028:4738 (630 × 385, a text pane VMT DS:0f40 scrolled by
  `TextPane_KeyDown` 1028:3edc, Wyjście).

## Wine: crash after choosing a student is a Wine bug **[obs]**

Under Wine 10.0 and 8.0 alike, confirming the student dialog (preset `Uczeń` or a new name)
crashes the original with a page fault at 1000:2593 in `MainWnd_OnStudentLoaded` (the name is a
guess), the handler of message 0x464 that 1028:1617 sends after it has read the student's files.
There the code follows main object (DS:3a8e) → +0x75 (a window built by 1060:402d) → +0x4e (a
control built by 1100:1559 at 1060:42a2, set once) and reads through a selector that is no longer
valid.

Cause, from `+relay` and `+global,+selector` traces:

1. The program loads the system wait cursor, `LOADCURSOR(0, IDC_WAIT)`, several times; Wine's
   16-bit USER returns the same handle, 046e (selector 046f).
2. Code at 0307:0c2f calls `DESTROYCURSOR(046e)`. Stock Wine (`DestroyIcon16`) treats a system
   cursor as the program's own and frees its global block: `GlobalFree16(046e)`, selector 046f
   freed.
3. The program's heap (Borland's suballocator) later asks for an 8 KB block and gets the same
   handle and selector, 046e/046f; window objects are created in it.
4. Code at 02ef:5c51 calls `DESTROYCURSOR(046e)` again. Wine frees the heap block holding live
   objects, and the next access through them faults.

Windows keeps system cursors as USER's own and does not free them for a program **[unconfirmed]**,
so the original never sees this there. The harness therefore runs a Wine whose 16-bit USER registers
system cursors and icons as shared, which `DestroyIcon16` never frees
(`tools/wine/patches/user16-system-cursors.patch`, built into the container image). The EXE is
not touched. Steps for reproducing it with stock Wine: build the image with
`--build-arg PATCH_USER16=0`, then `tools/wine/run.sh --steps` with `click 421 475`.

## Wine: driving the original to a page **[obs]**

With the patched image, `tools/wine/steps/textbook.steps` opens the first textbook topic from a
fresh install (confirm the student, confirm *Zakres*, the *Podręcznik* tab, then `Down` and
`Return`). The topic lists in the *Tematy* panel are owner-drawn list boxes (style 0x54200110).

Windows shown with a zero rectangle: the program shows and hides many windows with
`SetWindowPos(hwnd, 0, 0, 0, 0, 0, SWP_SHOWWINDOW)` (or `SWP_HIDEWINDOW`) and no `SWP_NOSIZE`
**[obs, relay trace: 20 calls with flags 0x0080, 14 with 0x0040]**. Windows does not move or size
a window when either flag is set (SetWindowPos remarks in the Win32 documentation); stock Wine
10's 16-bit `SetWindowPos` passes the call on and the windows become 0×0. With stock Wine the
*Tematy* lists then get their items but are never painted (no `WM_PAINT`, so no `WM_DRAWITEM`;
clicks go to the panel), and an open exercise stops with runtime error 213 (below). The image
patches `SetWindowPos16` to add `SWP_NOMOVE | SWP_NOSIZE` with either flag
(`tools/wine/patches/user16-showwindow-keeps-rect.patch`); with it the lists are painted and take
clicks, and the error is gone **[obs]**.

The program registers its symbol font with `AddFontResource("C:\PIT-D\pit-smb.fot")` (string at
1000:658e, called from 02ef:6658 under Wine). The user's folder has only `PIT-SMB.TTF`, so the call
returns 0 and symbols come out in Arial (α as `a`, δ as `D`); the `.fot` was presumably made by the
installer **[obs, unconfirmed for the installer]**. `setup.sh` copies `PIT-SMB.TTF` into the prefix's
Fonts folder, which makes PitagorasSymbol available.

Textbook topics are reached with `Down` in the Podręcznik list: 2 opens Przeksztalcenia, 4
Nierownosci, 5 Funkcja_liniowa, 10 Trojkat (so the list holds more than the topics, probably
headings; 9 opens nothing). `key Next` pages through a topic.

Exercises (`tools/wine/steps/exercise.steps`): in the Zadania list, `Down` n then `Return` opens the
set chooser for 1 Obliczenia liczbowe, 2 Przekształcenia algebraiczne, 3 Równania, 4 Nierówności,
5 Funkcja liniowa, 6 Układy równań, 7 Zadania tekstowe, 8 Trygonometria, 11 Trójkąt, 12 Czworokąt,
13 Okrąg, 14 Symetria, 16 Graniastosłup (9, 10 and 15 open nothing). In the chooser `Return` is OK;
Escape does not close it, its Anuluj button (552, 505) does. The keys need the pointer over the
main window: with no window manager X sends them to the window under the pointer. The exercise
picked can differ from the chooser's preview (the preview showed `x^2y^3z`, the question
`x^3y^2z`, of the same set).

Runtime error 213 **[obs, stock Wine only]**: once an exercise is open, the first mouse move over its window stops
with "Runtime error 213 at 0023:03B1" (collection index out of range; logical segment 0x23 is
1110, the collection code). The handler 1070:2957 compares `GetFocus` with its own window; when
they differ it reads item `[+0xa7]` of the collection at DS:3abe (1110:026e) without checking the
count, while the focus-owning path checks it (1070:2aae). Under stock Wine the focus is on another
window (01a4) when the move arrives, and the collection is empty; with the `SetWindowPos16` patch
above the error does not occur, so the zero-sized windows were behind it **[obs]**.

The picture pane (`tools/wine/steps/pane.steps`): in the Zadania list, double-click *Symetria*,
`Return` in the chooser, then the exercise toolbar's third button (axes, at (417, 162) when the
exercise window is at its first place) opens "Obrazki". The toolbar's sixth button (page) starts
Notepad on `zadanie.txt`. With no window manager, `winedbg "info wnd"` lists the windows, but in a
Wine virtual desktop (`explorer /desktop`) it sees only the desktop's own **[obs]**.

Fonts: without Arial in the prefix Wine substitutes Liberation Sans, whose average width (OS/2
xAvgCharWidth 1187 against Arial's 904) makes `CreateFont(16, 6)` text about 15 % narrower than
with Arial (one line: 290 px against 340 px). For layout comparisons run with `PIT_FONTS` pointing at a folder with the user's own
Arial and Courier New (`container.sh`); the fonts are copied into the prefix, never into the repo
or the image.

Answers (`tools/wine/steps/answer.steps`): the answer field takes keys only after a click into it
(at (750, 570) when the exercise window is at its first place); its OK button is at (898, 479), the
C (clear) button at (865, 479). A set's exercise is drawn at random each time it is opened (7SYM-01
gave four different questions in eight runs), so runs that need one exercise repeat until its
question appears (compare the question area with a reference screenshot). The advanced scope: in
the *Zakres* dialog click "Zakres zaawansowany" (283, 165), then OK; its tree lists FUNKCJE →
Trygonometryczne at (167, 492), and ANALIZA → Pierwotne after scrolling. In a chooser the items
are the set's files in order (Pierwotne: Zadanie 3 is AN-FP-03; Trygonometryczne: Zadanie 8
(klasa I) is FU-TR-09, since L1 has no FU-TR-04). The exercise toolbar's `>>` (565, 161) goes to
the next question; in a two-question exercise the hints window opens lower, with its *Wskazówka*
button at (416, 390). `type` passes its text after `--`, so it may start with `-` **[obs]**.

## Wine: start-up error 100 is a Wine bug

Under Wine 11.23 (Arch, WoW64 mode: only `i386-windows`, no `i386-unix`) the program stops with error
100 in `Bmp_LoadFromFile`, at its first `BlockRead` (14 bytes from `GPH.RES` at offset 438500).

Evidence:

- **[obs]** `+int21` trace: `LSEEK` to 438500 and `READ … 14 bytes` both succeed, and the very next API
  call is `MessageBox` with error 100 (`+relay`). `LoadCursor`/`SetCursor` just before have return
  addresses at offsets 0185/018b of the segment, matching 1088:0180/0186.
- **[code]** `RTL_BlockRead` reads `RecSize` at `ES:[DI+4]` twice: before `int 21h` (for the multiply) and
  after it (for the division).
- **[obs]** At the `int 21h`, `CX = 000E`, so the multiply saw `RecSize = 1`, as set by
  `Reset(f, 1)`. Wine's trace shows `DI=020E` and `ES=041F` (= `DS`) for both the seek and the read.
- **[obs]** `winedbg` attached after the failure shows that `DS:020E` holds a table of far pointers
  (`02EF:172F 02EF:159C …`), not a `FileRec`. So the `FileRec` is in the heap-allocated window object, at
  `<object selector>:020E`, and the program is correct.
- With `ES = DS` after `int 21h`, the division uses `DS:0212 = 02EF`: `14 div 0x2EF = 0 ≠ 14`, which gives
  exactly error 100. Earlier `BlockRead`s in the same run worked because their `FileRec` was on the stack
  (`ES = SS = DS` anyway).

Conclusion: this Wine's 16-bit `int 21h` path (`__WINE_CALL_INT_HANDLER`) does not preserve `ES` for the
caller. Not checked in Wine's source.

**[obs]** Confirmation: the same files start normally under Debian's classic 32-bit Wine 10.0
(`i386-unix`) in the container `tools/wine/Containerfile`: the splash, then the main window and the
"Wybór ucznia" dialog. So the data and the program are fine, and the failure belongs to the host's Wine.
Use the container for every run of the original. Never patch the EXE for this.

## First screen **[obs]**

From `tools/wine/container.sh tools/wine/run.sh` (1024×768 Xvfb):

- Main window (title "Pitagoras"), maximised, with menu *Plik, Wyniki, Narzędzia, Opcje, Pomoc*, and a
  toolbar of bitmap buttons with captions: *Zakres, Zadania, Sesja, Postępy, Testy, Drukuj, Notes,
  Kalkulat., Wyjście, Pomoc*, then a sound toggle and a clock (`HH:MM:SS`).
- The client area shows one of the `tlopit*.btm` backgrounds (3D shapes on a grid), picked at random
  from `\*.btm` and stretched (1050:0090, 1050:0385; details in [ui.md](ui.md#the-first-screen)).
- A modal dialog "Wybór ucznia": "Wybierz ucznia z listy lub dopisz nowego:", an edit field pre-filled
  with "Uczeń" (the contents of `PIT.NAM`), an empty list, and buttons *OK, Usuń, Pomoc* in the BWCC
  style.
