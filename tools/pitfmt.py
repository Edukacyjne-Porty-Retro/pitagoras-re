#!/usr/bin/env python3
"""Reference reader for the Pitagoras 2000 file formats (docs/formats.md).

    python3 -I tools/pitfmt.py dump "Pitagoras 2000" > work/dump-py.txt
    python3 -I tools/pitfmt.py dump "Pitagoras 2000/GPH.RES"

Prints the canonical dump: a deterministic text form of every file, which the C++ reader
(`pit-tool dump`) must reproduce byte for byte. Written independently of the C++ code, from the
format notes; keep it simple rather than fast.
"""
import os
import struct
import sys

DUMP_VERSION = 1


class FormatError(Exception):
    pass


# --- primitives -------------------------------------------------------------------------------

def fnv1a64(data: bytes) -> str:
    h = 0xCBF29CE484222325
    for b in data:
        h ^= b
        h = (h * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    return f"{h:016x}"


_CP1250_UNDEFINED = {0x81, 0x83, 0x88, 0x90, 0x98}


def esc(data: bytes) -> str:
    """Quote CP1250 bytes for the dump: printable characters as UTF-8, the rest as \\xHH."""
    out = ['"']
    for b in data:
        if b == 0x5C:
            out.append("\\\\")
        elif b == 0x22:
            out.append('\\"')
        elif b < 0x20 or b == 0x7F or b in _CP1250_UNDEFINED:
            out.append(f"\\x{b:02x}")
        else:
            out.append(bytes([b]).decode("cp1250"))
    out.append('"')
    return "".join(out)


def u16(d, p):
    if p + 2 > len(d):
        raise FormatError(f"u16 at {p} beyond end {len(d)}")
    return struct.unpack_from("<H", d, p)[0]


def u32(d, p):
    if p + 4 > len(d):
        raise FormatError(f"u32 at {p} beyond end {len(d)}")
    return struct.unpack_from("<I", d, p)[0]


def i32(d, p):
    if p + 4 > len(d):
        raise FormatError(f"i32 at {p} beyond end {len(d)}")
    return struct.unpack_from("<i", d, p)[0]


def fourcc(d, p):
    if p + 4 > len(d):
        raise FormatError(f"range at {p} beyond end {len(d)}")
    return esc(d[p:p + 4])


# --- archives ---------------------------------------------------------------------------------

ARCHIVE_MAGICS = {b"\x01BRF\x01": "BRF", b"GTSYS": "GTSYS"}
ARCHIVE_BASE = 5  # stored offsets count from the end of the 5-byte magic
ARCHIVE_MAX_ENTRIES = 0x3FF  # the EXE caps the count (ResArchive_Open, 10c0:0588)


def parse_archive(d):
    magic = ARCHIVE_MAGICS.get(d[:5])
    if magic is None:
        raise FormatError("not an archive")
    count = u16(d, 5)
    if count > ARCHIVE_MAX_ENTRIES:
        raise FormatError(f"entry count {count} above {ARCHIVE_MAX_ENTRIES}")
    p = 7
    entries = []
    for i in range(count):
        if p >= len(d):
            raise FormatError("directory beyond end")
        n = d[p]
        if p + 1 + n > len(d):
            raise FormatError("entry name beyond end")
        name = d[p + 1:p + 1 + n]
        p += 1 + n
        off, size = u32(d, p), u32(d, p + 4)
        p += 8
        start = off + ARCHIVE_BASE
        if start + size > len(d):
            raise FormatError(f"entry {i} beyond end")
        entries.append((name, off, size))
    return magic, count, p, entries


def dump_archive(path, d, out, depth_prefix):
    magic, count, dir_end, entries = parse_archive(d)
    out.append(f"  archive magic={magic} count={count} dir_end={dir_end}")
    pos = dir_end
    for i, (name, off, size) in enumerate(entries):
        start = off + ARCHIVE_BASE
        out.append(f"  entry {i} name={esc(name)} offset={off} size={size}")
        if start != pos:
            out.append(f"  layout {'gap' if start > pos else 'overlap'} at={pos} len={abs(start - pos)}")
        pos = start + size
    if pos != len(d):
        out.append(f"  layout trailing at={pos} len={len(d) - pos} fnv={fnv1a64(d[pos:])}")
    members = []
    for name, off, size in entries:
        start = off + ARCHIVE_BASE
        members.append((path + "/" + name.decode("cp1250"), d[start:start + size], True))
    return members


# --- short-string streams ---------------------------------------------------------------------

def parse_strings(d, key):
    recs = []
    p = 0
    while p < len(d):
        n = d[p]
        if p + 1 + n > len(d):
            raise FormatError(f"string at {p} (length {n}) beyond end {len(d)}")
        s = d[p + 1:p + 1 + n]
        if key:
            s = bytes(b ^ key for b in s)
        recs.append(s)
        p += 1 + n
    return recs


def dump_strings(d, out, key, terminator):
    recs = parse_strings(d, key)
    term = "yes" if recs and recs[-1] == terminator else "no"
    out.append(f"  strings count={len(recs)} xor={key} terminator={term}")
    for i, s in enumerate(recs):
        out.append(f"  s {i} {esc(s)}")


# --- plain text and bytes ---------------------------------------------------------------------

def dump_lines(d, out):
    parts = d.split(b"\r\n")
    final = parts[-1] == b""
    if final:
        parts = parts[:-1]
    out.append(f"  lines count={len(parts)} final_crlf={'yes' if final else 'no'}")
    for i, s in enumerate(parts):
        out.append(f"  l {i} {esc(s)}")


def dump_text(d, out):
    out.append(f"  text {esc(d)}")


def dump_results(d, out):
    """A student's results file (docs/formats.md#student-files), field by field."""
    if len(d) < 2:
        raise FormatError("record count beyond end")
    n = u16(d, 0)
    out.append(f"  results records={n}")
    p = 2
    for i in range(n):
        if p + 29 > len(d):
            raise FormatError(f"record {i} beyond end")
        r = d[p:p + 29]
        ex = ",".join(str(b) for b in r[7:22])
        out.append(f"  record {i} file={u16(r, 0)} topics={r[2]},{r[3]},{r[4]},{r[5]} percent={r[6]} "
                   f"exercises={ex} date={r[22]}.{r[23]}.{u16(r, 24)} time={r[26]}:{r[27]:02d} level={r[28]}")
        p += 29
    if p + 2 > len(d):
        raise FormatError("point count beyond end")
    m = u16(d, p)
    p += 2
    out.append(f"  progress points={m}")
    for i in range(m):
        if p + 5 > len(d):
            raise FormatError(f"point {i} beyond end")
        out.append(f"  point {i} percent={d[p]} date={d[p + 1]}.{d[p + 2]}.{u16(d, p + 3)}")
        p += 5
    if p < len(d):
        out.append(f"  results trailing len={len(d) - p} fnv={fnv1a64(d[p:])}")


def dump_tests(d, out):
    """A student's test results (docs/formats.md#student-files): Pascal strings with a byte each."""
    if len(d) < 2:
        raise FormatError("record count beyond end")
    n = u16(d, 0)
    out.append(f"  tests records={n}")
    p = 2
    for i in range(n):
        if p >= len(d) or p + 1 + d[p] + 1 > len(d):
            raise FormatError(f"record {i} beyond end")
        ln = d[p]
        out.append(f"  test {i} value={d[p + 1 + ln]} text={esc(d[p + 1:p + 1 + ln])}")
        p += ln + 2
    if p < len(d):
        out.append(f"  tests trailing len={len(d) - p} fnv={fnv1a64(d[p:])}")


def dump_bytes(d, out):
    out.append(f"  bytes {d.hex()}")


# --- executables (NE resources) ----------------------------------------------------------------

RT_NAMES = {1: "CURSOR", 2: "BITMAP", 3: "ICON", 4: "MENU", 5: "DIALOG", 6: "STRING", 7: "FONTDIR",
            8: "FONT", 9: "ACCELERATOR", 10: "RCDATA", 12: "GROUP_CURSOR", 14: "GROUP_ICON",
            16: "VERSION"}


def u8(d, p):
    if p >= len(d):
        raise FormatError(f"u8 at {p} beyond end {len(d)}")
    return d[p]


def i16(d, p):
    if p + 2 > len(d):
        raise FormatError(f"i16 at {p} beyond end {len(d)}")
    return struct.unpack_from("<h", d, p)[0]


def take(d, p, n):
    if p + n > len(d):
        raise FormatError(f"range at {p} beyond end {len(d)}")
    return d[p:p + n]


def cstr(d, p):
    """A NUL-terminated string at p and the position after its NUL."""
    end = d.find(b"\0", p)
    if end < 0:
        raise FormatError(f"string at {p} not terminated")
    return d[p:end], end + 1


def pname(d, p):
    return take(d, p + 1, u8(d, p))


def parse_ne(d):
    """(lfanew, resource table offset, align shift, resources); each resource is
    (type id, type name, name id, name, offset, length, flags)."""
    lfanew = u32(d, 0x3C)
    if take(d, lfanew, 2) != b"NE":
        raise FormatError("not an NE executable")
    rsrc, resident = u16(d, lfanew + 0x24), u16(d, lfanew + 0x26)
    table = lfanew + rsrc
    if rsrc == resident:
        return lfanew, table, 0, []
    shift = u16(d, table)
    if shift > 15:
        raise FormatError(f"align shift {shift} above 15")
    p = table + 2
    res = []
    while True:
        t = u16(d, p)
        if t == 0:
            break
        count = u16(d, p + 2)
        p += 8
        tname = b"" if t & 0x8000 else pname(d, table + t)
        for _ in range(count):
            off, ln, flags, nid = u16(d, p) << shift, u16(d, p + 2) << shift, u16(d, p + 4), u16(d, p + 6)
            name = b"" if nid & 0x8000 else pname(d, table + nid)
            res.append((t, tname, nid, name, off, ln, flags))
            p += 12
    return lfanew, table, shift, res


def menu_items(d, p, depth, level, lines):
    if depth > 16:
        raise FormatError("menu nested deeper than 16")
    while True:
        flags = u16(d, p)
        p += 2
        popup = flags & 0x10
        if not popup:
            mid = u16(d, p)
            p += 2
        text, p = cstr(d, p)
        lines.append(f"    item level={level} flags=0x{flags:04x} " + ("popup" if popup else f"id={mid}")
                     + f" text={esc(text)}")
        if popup:
            p = menu_items(d, p, depth + 1, level + 1, lines)
        if flags & 0x80:
            return p


def name_or_id(d, p):
    if u8(d, p) == 0xFF:
        return f"#{u16(d, p + 1)}", p + 3
    text, p = cstr(d, p)
    return esc(text), p


def decode_dialog(d):
    style, count = u32(d, 0), u8(d, 4)
    x, y, cx, cy = i16(d, 5), i16(d, 7), i16(d, 9), i16(d, 11)
    menu, p = name_or_id(d, 13)
    cls, p = cstr(d, p)
    caption, p = cstr(d, p)
    head = (f"    dialog style=0x{style:08x} x={x} y={y} cx={cx} cy={cy} menu={menu} class={esc(cls)} "
            f"caption={esc(caption)}")
    if style & 0x40:
        pt = u16(d, p)
        face, p = cstr(d, p + 2)
        head += f" font={pt},{esc(face)}"
    controls = []
    for _ in range(count):
        ix, iy, icx, icy = i16(d, p), i16(d, p + 2), i16(d, p + 4), i16(d, p + 6)
        iid, istyle = u16(d, p + 8), u32(d, p + 10)
        p += 14
        c = u8(d, p)
        if c & 0x80:
            ccls = f"0x{c:02x}"
            p += 1
        else:
            name, p = cstr(d, p)
            ccls = esc(name)
        text, p = name_or_id(d, p)
        n = u8(d, p)
        extra = take(d, p + 1, n)
        p += 1 + n
        controls.append(f"    control x={ix} y={iy} cx={icx} cy={icy} id={iid} style=0x{istyle:08x} "
                        f"class={ccls} text={text} extra={extra.hex()}")
    return [head + f" items={count} end={p}"] + controls


def decode_strings(d, block):
    if block == 0:
        raise FormatError("string block 0")
    lines, p = [], 0
    for i in range(16):
        n = u8(d, p)
        text = take(d, p + 1, n)
        if n:
            lines.append(f"    string id={(block - 1) * 16 + i} text={esc(text)}")
        p += 1 + n
    return lines


def dump_resource(d, r, out):
    t, tname, nid, name, off, ln, flags = r
    tlabel = esc(tname) if not t & 0x8000 else RT_NAMES.get(t & 0x7FFF, f"#{t & 0x7FFF}")
    nlabel = f"#{nid & 0x7FFF}" if nid & 0x8000 else esc(name)
    head = f"  res type={tlabel} name={nlabel} offset={off} length={ln} flags=0x{flags:04x}"
    if off + ln > len(d):
        out.append(head)
        out.append(f"    error {esc(f'resource data at {off} length {ln} beyond end {len(d)}'.encode())}")
        return
    b = d[off:off + ln]
    out.append(head + f" fnv={fnv1a64(b)}")
    kind = t & 0x7FFF if t & 0x8000 else 0
    try:
        if kind == 2:
            out.append(f"    bitmap info={u32(b, 0)} width={i32(b, 4)} height={i32(b, 8)} planes={u16(b, 12)} "
                       f"bpp={u16(b, 14)} compression={u32(b, 16)} image_size={u32(b, 20)} "
                       f"clr_used={u32(b, 32)} clr_important={u32(b, 36)}")
        elif kind == 4:
            version, hoff = u16(b, 0), u16(b, 2)
            lines = []
            end = menu_items(b, 4 + hoff, 0, 0, lines)
            out.append(f"    menu version={version} header_offset={hoff} end={end}")
            out.extend(lines)
        elif kind == 5:
            out.extend(decode_dialog(b))
        elif kind == 6 and nid & 0x8000:
            out.extend(decode_strings(b, nid & 0x7FFF))
    except FormatError as e:
        out.append(f"    error {esc(str(e).encode('cp1250', 'replace'))}")


def dump_exe(d, out):
    lfanew = u32(d, 0x3C)
    sig = take(d, lfanew, 2)
    out.append(f"  exe lfanew={lfanew} signature={esc(sig)}")
    if sig != b"NE":
        return
    _, table, shift, res = parse_ne(d)
    out.append(f"  ne resource_table={table} align_shift={shift} resources={len(res)}")
    for r in res:
        dump_resource(d, r, out)


# --- BMP --------------------------------------------------------------------------------------

def dump_bmp(d, out):
    if d[:2] != b"BM":
        raise FormatError("not a BMP")
    bf_size, r1, r2, off_bits = u32(d, 2), u16(d, 6), u16(d, 8), u32(d, 10)
    hdr = u32(d, 14)
    if hdr != 40:
        raise FormatError(f"unsupported info header size {hdr}")
    w, h = i32(d, 18), i32(d, 22)
    planes, bpp, comp, img = u16(d, 26), u16(d, 28), u32(d, 30), u32(d, 34)
    xppm, yppm, used, important = i32(d, 38), i32(d, 42), u32(d, 46), u32(d, 50)
    out.append(f"  bmp file_size={bf_size} reserved={r1},{r2} off_bits={off_bits}")
    out.append(f"  bmp info={hdr} width={w} height={h} planes={planes} bpp={bpp} compression={comp} "
               f"image_size={img} ppm={xppm},{yppm} clr_used={used} clr_important={important}")
    # Like the EXE's loader (Bmp_LoadFromFile, 1088:0169): no colour table for 24 bpp, else 2^bpp
    # entries; pixels follow the table directly. biClrUsed and bfOffBits are not used.
    if bpp == 0 or bpp > 32:
        raise FormatError(f"unsupported bit depth {bpp}")
    if comp != 0:
        raise FormatError(f"unsupported compression {comp}")
    pal = 0 if bpp == 24 else 1 << bpp
    pix = 54 + 4 * pal
    if pix > len(d):
        raise FormatError("palette beyond end")
    stride = (abs(w) * bpp + 31) // 32 * 4
    size = stride * abs(h)
    if pix + size > len(d):
        raise FormatError("pixels beyond end")
    if pal:
        out.append(f"  bmp palette count={pal} fnv={fnv1a64(d[54:pix])}")
    if off_bits != pix:
        out.append(f"  bmp off_bits_differs expected={pix}")
    out.append(f"  bmp pixels stride={stride} size={size} fnv={fnv1a64(d[pix:pix + size])}")
    end = pix + size
    if end != len(d):
        out.append(f"  bmp trailing len={len(d) - end} fnv={fnv1a64(d[end:])}")


# --- RIFF (WAV and AVI) -----------------------------------------------------------------------

def riff_walk(d, p, end, depth, out, decode):
    while p < end:
        if end - p < 8:
            out.append(f"  riff short depth={depth} at={p} len={end - p}")
            return
        cid = d[p:p + 4]
        size = u32(d, p + 4)
        body = p + 8
        if body + size > end:
            out.append(f"  riff overrun depth={depth} id={esc(cid)} at={p} size={size} available={end - body}")
            size = end - body
        if cid in (b"RIFF", b"LIST"):
            out.append(f"  chunk depth={depth} id={esc(cid)} at={p} size={size} type={fourcc(d, body)}")
            riff_walk(d, body + 4, body + size, depth + 1, out, decode)
        else:
            out.append(f"  chunk depth={depth} id={esc(cid)} at={p} size={size} fnv={fnv1a64(d[body:body + size])}")
            decode(cid, d[body:body + size], out)
        p = body + size
        if size & 1:
            if p < end:
                p += 1
            else:
                out.append(f"  riff pad_missing depth={depth}")


RIFF_MIN_SIZES = {b"fmt ": 16, b"avih": 56, b"strh": 56, b"strf": 40}


def decode_riff_chunk(cid, b, out):
    need = RIFF_MIN_SIZES.get(cid, 0)
    if len(b) < need:
        raise FormatError(f"chunk {cid.decode('latin1')} shorter than {need}")
    if cid == b"fmt ":
        tag, ch, rate, avg, align, bits = struct.unpack_from("<HHIIHH", b, 0)
        out.append(f"  wav format={tag} channels={ch} rate={rate} avg_bytes={avg} align={align} bits={bits}"
                   f" extra={len(b) - 16}")
    elif cid == b"avih":
        v = struct.unpack_from("<14I", b, 0)
        out.append("  avih us_per_frame={} max_bytes_per_sec={} padding={} flags={} total_frames={} "
                   "initial_frames={} streams={} buffer={} width={} height={} reserved={},{},{},{}".format(*v))
    elif cid == b"strh":
        typ, handler = esc(b[0:4]), esc(b[4:8])
        flags, prio, lang = struct.unpack_from("<IHH", b, 8)
        v = struct.unpack_from("<8I", b, 16)
        rect = struct.unpack_from("<4h", b, 48)
        out.append(f"  strh type={typ} handler={handler} flags={flags} priority={prio} language={lang} "
                   "initial_frames={} scale={} rate={} start={} length={} buffer={} quality={} sample_size={}"
                   .format(*v) + " frame={},{},{},{}".format(*rect))
    elif cid == b"strf":
        v = struct.unpack_from("<IiiHHIIiiII", b, 0)
        out.append("  strf size={} width={} height={} planes={} bpp={} compression={} image_size={} "
                   "ppm={},{} clr_used={} clr_important={}".format(*v))
    elif cid == b"idx1":
        for i in range(len(b) // 16):
            ck, flags, off, size = struct.unpack_from("<4sIII", b, 16 * i)
            out.append(f"  idx1 {i} id={esc(ck)} flags={flags} offset={off} size={size}")
        if len(b) % 16:
            out.append(f"  idx1 trailing len={len(b) % 16}")


def dump_riff(d, out):
    if d[:4] != b"RIFF":
        raise FormatError("not RIFF")
    size = u32(d, 4)
    end = 8 + size
    out.append(f"  chunk depth=0 id={esc(b'RIFF')} at=0 size={size} type={fourcc(d, 8)}")
    if end > len(d):
        out.append(f"  riff size_beyond_file by={end - len(d)}")
        end = len(d)
    riff_walk(d, 12, end, 1, out, decode_riff_chunk)
    if end < len(d):
        t = d[end:]
        fill = f" fill={t[0]:02x}" if len(set(t)) == 1 else ""
        out.append(f"  riff trailing len={len(t)} fnv={fnv1a64(t)}{fill}")


# --- kinds ------------------------------------------------------------------------------------

LINES_NAMES = {"PIT.NAM", "PIT.CNT", "USERLIST.PIT"}
TEXT_NAMES = {"BANK.CFG"}
BYTES_NAMES = {"PIT.CFG", "PIT.WTS", "ZK.DAT", "WPOS.DAT"}
STRINGS_NAMES = {"PIT.LST"}


def kind_of(name: str, d: bytes, in_archive: bool) -> str:
    """Decide how to read a file: by magic bytes first, then by name (docs/formats.md)."""
    up = name.upper()
    if d[:5] in ARCHIVE_MAGICS:
        return "archive"
    if d[:4] == b"RIFF":
        return "riff"
    if d[:2] == b"BM":
        return "bmp"
    if d[:2] == b"MZ":
        return "exe"
    if up.endswith(".EXF"):
        return "exf"
    if in_archive or up in STRINGS_NAMES:
        return "strings"
    if len(up) >= 7 and up.startswith("USR") and up[-4:-1] == ".DT":
        return "results"
    if len(up) >= 7 and up.startswith("USR") and up.endswith(".TST"):
        return "tests"
    if up in LINES_NAMES or up.endswith(".URL"):
        return "lines"
    if up in TEXT_NAMES:
        return "text"
    if up in BYTES_NAMES or up.endswith(".TST"):
        return "bytes"
    return "opaque"


def dump_file(path, d, in_archive, out):
    name = path.rsplit("/", 1)[-1]
    kind = kind_of(name, d, in_archive)
    out.append(f"file {esc(path.encode('cp1250'))} size={len(d)} fnv={fnv1a64(d)} kind={kind}")
    members = []
    try:
        if kind == "archive":
            members = dump_archive(path, d, out, "")
        elif kind == "riff":
            dump_riff(d, out)
        elif kind == "bmp":
            dump_bmp(d, out)
        elif kind == "exe":
            dump_exe(d, out)
        elif kind == "exf":
            dump_strings(d, out, 4, b":E")
        elif kind == "strings":
            dump_strings(d, out, 0, b"/E/")
        elif kind == "lines":
            dump_lines(d, out)
        elif kind == "results":
            dump_results(d, out)
        elif kind == "tests":
            dump_tests(d, out)
        elif kind == "text":
            dump_text(d, out)
        elif kind == "bytes":
            dump_bytes(d, out)
    except (FormatError, struct.error) as e:
        out.append(f"  error {esc(str(e).encode('cp1250', 'replace'))}")
    for mpath, md, _ in members:
        dump_file(mpath, md, True, out)


def list_folder(root):
    names = []
    for dirpath, dirnames, filenames in os.walk(root):
        dirnames.sort(key=str.upper)
        for n in filenames:
            names.append(os.path.relpath(os.path.join(dirpath, n), root).replace(os.sep, "/"))
    return sorted(names, key=lambda s: (s.upper(), s))


def main(argv):
    if len(argv) != 3 or argv[1] != "dump":
        print(__doc__.strip(), file=sys.stderr)
        return 2
    target = argv[2]
    out = [f"pitagoras-dump {DUMP_VERSION}"]
    if os.path.isdir(target):
        for rel in list_folder(target):
            with open(os.path.join(target, rel), "rb") as f:
                dump_file(rel, f.read(), False, out)
    else:
        with open(target, "rb") as f:
            dump_file(os.path.basename(target), f.read(), False, out)
    sys.stdout.buffer.write(("\n".join(out) + "\n").encode("utf-8"))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
