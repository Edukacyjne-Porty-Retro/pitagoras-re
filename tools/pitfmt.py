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


# --- WinHelp (PIT.HLP) -------------------------------------------------------------------------
# docs/help.md#pithlp; the layout follows M. Winterhoff's helpfile.txt (helpdeco).

HLP_MAGIC = b"\x3f\x5f\x03\x00"
HLP_TEXT_RECORDS = {1, 2, 4, 8, 10, 13, 18}


def hlp_internal(d, off):
    """An internal file's header at off: (reserved, used, flags, data)."""
    reserved, used, flags = u32(d, off), u32(d, off + 4), u8(d, off + 8)
    return reserved, used, flags, take(d, off + 9, used)


def hlp_btree(buf, leaf, what):
    """The entries of a B+ tree's leaves, from the leftmost leaf along the next links."""
    magic = u16(buf, 0)
    if magic != 0x293B:
        raise FormatError(f"{what}: bad B+ tree magic {magic}")
    page_size, root, total, levels = u16(buf, 4), i16(buf, 26), i16(buf, 30), i16(buf, 32)

    def page_at(page):
        if page < 0 or page >= total:
            raise FormatError(f"{what}: page {page} out of range")
        return 38 + page * page_size

    page = root
    for _ in range(levels - 1):
        page = i16(buf, page_at(page) + 4)
    entries, seen = [], set()
    while page != -1:
        p = page_at(page)
        if page in seen:
            raise FormatError(f"{what}: page loop at {page}")
        seen.add(page)
        n, nxt = i16(buf, p + 2), i16(buf, p + 6)
        q = p + 8
        for _ in range(n):
            e, q = leaf(buf, q)
            entries.append(e)
        page = nxt
    return entries


def hlp_lz77(src, limit=-1):
    """LZ77 of WinHelp: a flag byte per 8 items (low bit first), literal bytes and 16-bit tokens of
    length (top 4 bits) + 3 and distance (low 12 bits) + 1 into a 4096-byte ring written from 4080."""
    out, ring, w, i = bytearray(), bytearray(4096), 4080, 0
    while i < len(src) and (limit < 0 or len(out) < limit):
        flags = src[i]
        i += 1
        for bit in range(8):
            if i >= len(src) or (limit >= 0 and len(out) >= limit):
                break
            if flags & (1 << bit):
                if i + 1 >= len(src):
                    i = len(src)
                    break
                t = src[i] | (src[i + 1] << 8)
                i += 2
                pos = (w - (t & 0xFFF) - 1) & 0xFFF
                for _ in range((t >> 12) + 3):
                    c = ring[pos]
                    pos = (pos + 1) & 0xFFF
                    out.append(c)
                    ring[w] = c
                    w = (w + 1) & 0xFFF
            else:
                c = src[i]
                i += 1
                out.append(c)
                ring[w] = c
                w = (w + 1) & 0xFFF
    if limit >= 0 and len(out) > limit:
        del out[limit:]
    return bytes(out)


def hlp_runlen(src):
    out, i = bytearray(), 0
    while i < len(src):
        n = src[i]
        i += 1
        if n & 0x80:
            out += take(src, i, n & 0x7F)
            i += n & 0x7F
        else:
            out += bytes([u8(src, i)]) * n
            i += 1
    return bytes(out)


def hlp_unpack(data, packing):
    if packing == 0:
        return data
    if packing == 1:
        return hlp_runlen(data)
    if packing == 2:
        return hlp_lz77(data)
    if packing == 3:
        return hlp_runlen(hlp_lz77(data))
    raise FormatError(f"packing {packing}")


class HlpReader:
    """Compressed integers of the topic and picture headers."""

    def __init__(self, d, p=0):
        self.d, self.p = d, p

    def u8(self):
        v = u8(self.d, self.p)
        self.p += 1
        return v

    def i16(self):
        v = i16(self.d, self.p)
        self.p += 2
        return v

    def u16(self):
        v = u16(self.d, self.p)
        self.p += 2
        return v

    def u32(self):
        v = u32(self.d, self.p)
        self.p += 4
        return v

    def i32(self):
        v = i32(self.d, self.p)
        self.p += 4
        return v

    def cu16(self):
        b = self.u8()
        return (b >> 1) + 128 * self.u8() if b & 1 else b >> 1

    def cs16(self):
        b = self.u8()
        return (b >> 1) + 128 * self.u8() - 16384 if b & 1 else (b >> 1) - 64

    def cu32(self):
        w = self.u16()
        return (w >> 1) + 32768 * self.u16() if w & 1 else w >> 1

    def cs32(self):
        w = self.u16()
        return (w >> 1) + 32768 * self.u16() - 67108864 if w & 1 else (w >> 1) - 16384

    def take(self, n):
        v = take(self.d, self.p, n)
        self.p += n
        return v

    def cstr(self):
        v, self.p = cstr(self.d, self.p)
        return v


def hlp_hall(src, phrases):
    out, i = bytearray(), 0
    while i < len(src):
        ch = src[i]
        i += 1
        if ch & 1 == 0:
            k = ch >> 1
        elif ch & 3 == 1:
            k = (ch >> 2) * 256 + 128 + u8(src, i)
            i += 1
        elif ch & 7 == 3:
            out += take(src, i, (ch >> 3) + 1)
            i += (ch >> 3) + 1
            continue
        elif ch & 15 == 7:
            out += b" " * ((ch >> 4) + 1)
            continue
        else:
            out += b"\0" * ((ch >> 4) + 1)
            continue
        if k >= len(phrases):
            raise FormatError(f"phrase {k} out of range")
        out += phrases[k]
    return bytes(out)


def hlp_paragraph(r, out, indent):
    """The paragraph settings that open a paragraph of a text record (docs/help.md)."""
    u1, u2, pid, bits = r.u8(), r.u8(), r.u16(), r.u16()
    fields = [f"id={pid}", f"bits=0x{bits:04x}", f"unknown={u1},{u2}"]
    if bits & 0x0001:
        fields.append(f"extra={r.cs32()}")
    for mask, name in ((0x0002, "above"), (0x0004, "below"), (0x0008, "lines"), (0x0010, "left"),
                       (0x0020, "right"), (0x0040, "first")):
        if bits & mask:
            fields.append(f"{name}={r.cs16()}")
    if bits & 0x0100:
        fields.append(f"border=0x{r.u8():02x},{r.i16()}")
    if bits & 0x0200:
        tabs = []
        for _ in range(r.cs16()):
            stop = r.cu16()
            tabs.append(f"{stop & 0x3FFF}:{r.cu16()}" if stop & 0x4000 else f"{stop & 0x3FFF}")
        fields.append("tabs=" + ",".join(tabs))
    out.append(indent + "para " + " ".join(fields))


def hlp_commands(r, text, out):
    """Strings of the text part, each followed by its command, up to 0xFF."""
    while True:
        s = text.cstr()
        if s:
            out.append(f"      text {esc(s)}")
        at = r.p
        c = r.u8()
        if c == 0xFF:
            return
        if c == 0x20:
            out.append(f"      vfld {r.i32()}")
        elif c == 0x21:
            out.append(f"      dtype {r.i16()}")
        elif c == 0x80:
            out.append(f"      font {r.i16()}")
        elif c in (0x81, 0x82, 0x83, 0x89, 0x8B, 0x8C):
            out.append("      " + {0x81: "break", 0x82: "par", 0x83: "tab", 0x89: "hotspot_end",
                                   0x8B: "nbsp", 0x8C: "nbhyphen"}[c])
        elif c in (0x86, 0x87, 0x88):
            align = {0x86: "c", 0x87: "l", 0x88: "r"}[c]
            t = r.u8()
            size = r.cs32()
            if size < 0:
                raise FormatError(f"picture size {size} at {at}")
            hot = r.cu16() if t == 0x22 else 0
            body = r.take(size)
            head = f"      picture align={align} type={t} hotspots={hot}"
            if t in (3, 0x22):
                if i16(body, 0) == 0:
                    out.append(f"{head} ref={i16(body, 2)}")
                else:
                    out.append(f"{head} embedded={len(body) - 2} fnv={fnv1a64(body[2:])}")
            elif t == 5:
                s5, _ = cstr(body, 6)
                out.append(f"{head} object={i16(body, 0)},{i16(body, 2)},{i16(body, 4)} text={esc(s5)}")
            else:
                out.append(f"{head} len={len(body)} fnv={fnv1a64(body)}")
        elif c in (0xC8, 0xCC):
            n = r.u16()
            if n < 3:
                raise FormatError(f"macro length {n} at {at}")
            m = r.take(n - 3)
            if m.endswith(b"\0"):
                m = m[:-1]
            out.append(f"      macro kind={c:02x} text={esc(m)}")
        elif c in (0xE0, 0xE1, 0xE2, 0xE3, 0xE6, 0xE7):
            out.append(f"      jump kind={c:02x} topic={r.u32()}")
        elif c in (0xEA, 0xEB, 0xEE, 0xEF):
            sub = HlpReader(r.take(r.u16()))
            t, topic = sub.u8(), sub.u32()
            line = f"      external kind={c:02x} type={t} topic={topic}"
            if t == 1:
                line += f" window={sub.u8()}"
            if t in (4, 6):
                line += f" file={esc(sub.cstr())}"
            if t == 6:
                line += f" name={esc(sub.cstr())}"
            out.append(line)
        else:
            raise FormatError(f"command 0x{c:02x} at {at}")


def hlp_display(rt, ld1, ld2, out):
    r, text = HlpReader(ld1), HlpReader(ld2)
    size = r.cs32()
    length = r.cu16()
    out.append(f"    display size={size} length={length}")
    if rt == 0x23:
        cols, ttype = r.u8(), r.u8()
        minw = r.i16() if ttype in (0, 2) else 0
        widths = [f"{r.i16()}:{r.i16()}" for _ in range(cols)]
        out.append(f"    table columns={cols} type={ttype} min_width={minw} widths={','.join(widths)}")
    while True:
        indent = "    "
        if rt == 0x23:
            col = r.i16()
            if col == -1:
                return
            r.i16()
            r.u8()
            indent = f"    column {col} "
        hlp_paragraph(r, out, indent)
        hlp_commands(r, text, out)
        if rt != 0x23:
            return


def dump_hlp(d, out):
    if d[:4] != HLP_MAGIC:
        raise FormatError("not a WinHelp file")
    dir_start, free, size = u32(d, 4), i32(d, 8), u32(d, 12)
    out.append(f"  hlp directory={dir_start} free={free} size={size}")
    _, _, _, dirbuf = hlp_internal(d, dir_start)

    def dir_leaf(b, q):
        name, q = cstr(b, q)
        return (name, u32(b, q)), q + 4

    files, order = {}, []
    for name, off in hlp_btree(dirbuf, dir_leaf, "directory"):
        reserved, used, flags, data = hlp_internal(d, off)
        out.append(f"  hlp file name={esc(name)} offset={off} reserved={reserved} used={used} flags={flags}"
                   f" fnv={fnv1a64(data)}")
        if name not in files:
            files[name] = data
            order.append(name)

    minor, flags = 21, 0
    if b"|SYSTEM" in files:
        s = files[b"|SYSTEM"]
        magic, minor, major, date, flags = u16(s, 0), u16(s, 2), u16(s, 4), u32(s, 6), u16(s, 10)
        if magic != 0x036C:
            raise FormatError(f"bad |SYSTEM magic {magic}")
        out.append(f"  system minor={minor} major={major} date={date} flags={flags}")
        q = 12
        if minor <= 16:
            title, q = cstr(s, q)
            out.append(f"  system title={esc(title)}")
        else:
            while q + 4 <= len(s):
                t, n = u16(s, q), u16(s, q + 2)
                data = take(s, q + 4, n)
                if t in HLP_TEXT_RECORDS:
                    shown = f"text={esc(data[:-1] if data.endswith(b'\0') else data)}"
                else:
                    shown = f"hex={data.hex()}"
                out.append(f"  system record type={t} size={n} {shown}")
                q += 4 + n
        if q < len(s):
            out.append(f"  system trailing len={len(s) - q}")

    if b"|CONTEXT" in files:
        for h, topic in hlp_btree(files[b"|CONTEXT"], lambda b, q: ((i32(b, q), u32(b, q + 4)), q + 8), "|CONTEXT"):
            out.append(f"  context hash={h} topic={topic}")

    if b"|TTLBTREE" in files:
        def ttl_leaf(b, q):
            topic = u32(b, q)
            title, q2 = cstr(b, q + 4)
            return (topic, title), q2
        for topic, title in hlp_btree(files[b"|TTLBTREE"], ttl_leaf, "|TTLBTREE"):
            out.append(f"  title topic={topic} text={esc(title)}")

    if b"|CTXOMAP" in files:
        m = files[b"|CTXOMAP"]
        for k in range(u16(m, 0)):
            out.append(f"  ctxomap id={i32(m, 2 + 8 * k)} topic={u32(m, 6 + 8 * k)}")

    if b"|FONT" in files:
        f = files[b"|FONT"]
        nf, nd, fo, do = u16(f, 0), u16(f, 2), u16(f, 4), u16(f, 6)
        out.append(f"  font faces={nf} descriptors={nd} face_offset={fo} descriptor_offset={do}")
        if fo >= 12:
            out.append("  font format=new")
        else:
            if do < fo:
                raise FormatError(f"font tables at {fo},{do}")
            slot = (do - fo) // nf if nf else 0
            for k in range(nf):
                name = take(f, fo + k * slot, slot).split(b"\0")[0]
                out.append(f"  font face index={k} name={esc(name)}")
            for k in range(nd):
                e = take(f, do + 11 * k, 11)
                out.append(f"  font descriptor index={k} attributes=0x{e[0]:02x} half_points={e[1]} family={e[2]}"
                           f" face={u16(e, 3)} fg={e[5:8].hex()} bg={e[8:11].hex()}")

    phrases = None
    if b"|PhrIndex" in files and b"|PhrImage" in files:
        pi = files[b"|PhrIndex"]
        n, csize, isize, icsize, bits = i32(pi, 4), i32(pi, 8), i32(pi, 12), i32(pi, 16), u16(pi, 24) & 15
        out.append(f"  phrases count={n} compressed={csize} image_size={isize} image_compressed={icsize} bits={bits}")
        if n < 0 or isize < 0:
            raise FormatError(f"phrase table {n},{isize}")
        p, b, offs = 28, 0, [0]

        def bit():
            nonlocal p, b
            v = (u32(pi, p) >> b) & 1
            b += 1
            if b == 32:
                b, p = 0, p + 4
            return v

        for _ in range(n):
            length = 1
            while bit():
                length += 1 << bits
            for k in range(min(bits, 5)):
                if bit():
                    length += 1 << k
            offs.append(offs[-1] + length)
        image = files[b"|PhrImage"]
        if icsize != isize:
            image = hlp_lz77(image, isize)
        phrases = []
        for k in range(n):
            if offs[k + 1] > len(image):
                raise FormatError(f"phrase {k} beyond image")
            phrases.append(image[offs[k]:offs[k + 1]])
            out.append(f"  phrase index={k} text={esc(phrases[k])}")
    elif b"|Phrases" in files:
        out.append("  phrases format=old")

    if b"|TOPIC" in files:
        t = files[b"|TOPIC"]
        lz = minor > 16 and flags & 0xC != 0
        block_size = 2048 if minor <= 16 or flags & 8 else 4096
        expand = 16384 if lz else block_size - 12
        stream, starts, first = bytearray(), [], -1
        for k, start in enumerate(range(0, len(t), block_size)):
            blk = t[start:start + block_size]
            if len(blk) < 12:
                raise FormatError(f"topic block {k} short")
            last_link, first_link, last_header = i32(blk, 0), i32(blk, 4), i32(blk, 8)
            body = hlp_lz77(blk[12:], expand) if lz else blk[12:]
            out.append(f"  topic block index={k} last_link={last_link} first_link={first_link}"
                       f" last_header={last_header} stored={len(blk) - 12} expanded={len(body)}")
            if k == 0:
                first = first_link
            starts.append((len(stream), len(body)))
            stream += body
        stream = bytes(stream)

        def at(pos):
            q = pos - 12
            if q < 0 or q // expand >= len(starts) or q % expand > starts[q // expand][1]:
                raise FormatError(f"topic position {pos} outside the topic file")
            return starts[q // expand][0] + q % expand

        pos, seen = first, set()
        while pos not in (0, -1) and starts:
            if pos in seen:
                raise FormatError(f"link loop at {pos}")
            seen.add(pos)
            i = at(pos)
            bs, tl, prev, nxt, l1, rt = (i32(stream, i), i32(stream, i + 4), i32(stream, i + 8),
                                        i32(stream, i + 12), i32(stream, i + 16), u8(stream, i + 20))
            if l1 < 21 or bs < l1:
                raise FormatError(f"link at {pos}: sizes {bs},{l1}")
            ld1, ld2 = take(stream, i + 21, l1 - 21), take(stream, i + l1, bs - l1)
            if tl > len(ld2):
                if phrases is None:
                    raise FormatError(f"link at {pos}: compressed text without phrases")
                ld2 = hlp_hall(ld2, phrases)
            lines = [f"  link pos={pos} type={rt} size={bs} text_len={tl} prev={prev} next={nxt} data1={l1}"]
            if rt == 2:
                if minor > 16:
                    r = HlpReader(ld1)
                    v = (r.i32(), r.u32(), r.u32(), r.i32(), r.u32(), r.u32(), r.u32())
                    lines.append("    topic block_size={} back={} forward={} number={} nonscroll={} scroll={} next={}"
                                 .format(*v))
                else:
                    lines.append(f"    topic block_size={i32(ld1, 0)} prev={i32(ld1, 4)} next={i32(ld1, 8)}")
                parts = ld2.split(b"\0")
                lines.append(f"    title {esc(parts[0])}")
                for m in parts[1:]:
                    if m:
                        lines.append(f"    macro {esc(m)}")
            elif rt in (0x20, 0x23):
                hlp_display(rt, ld1, ld2, lines)
            else:
                lines.append(f"    data1 fnv={fnv1a64(ld1)} data2 fnv={fnv1a64(ld2)}")
            out.extend(lines)
            pos = pos + nxt if minor <= 16 else nxt

    for name in order:
        if not name.startswith(b"|bm"):
            continue
        b = files[name]
        magic, n = u16(b, 0), u16(b, 2)
        if magic not in (0x506C, 0x706C):
            raise FormatError(f"bad picture magic {magic}")
        out.append(f"  pictures file={esc(name)} magic=0x{magic:04x} count={n}")
        for k in range(n):
            p = u32(b, 4 + 4 * k)
            r = HlpReader(b, p)
            t, packing = r.u8(), r.u8()
            head = f"  picture file={esc(name)} index={k} type={t} packing={packing}"
            if t in (5, 6):
                xdpi, ydpi, planes, bits = r.cu32(), r.cu32(), r.cu16(), r.cu16()
                w, h, used, important = r.cu32(), r.cu32(), r.cu32(), r.cu32()
                csize, hsize, coff, hoff = r.cu32(), r.cu32(), r.u32(), r.u32()
                colours = used if used else (1 << bits if t == 6 and bits <= 8 else 0)
                palette = r.take(4 * colours) if t == 6 else b""
                pixels = hlp_unpack(take(b, p + coff, csize), packing)
                out.append(f"{head} dpi={xdpi},{ydpi} planes={planes} bits={bits} size={w}x{h} colors={used}"
                           f" important={important} palette={len(palette) // 4} palette_fnv={fnv1a64(palette)}"
                           f" data={csize} unpacked={len(pixels)} fnv={fnv1a64(pixels)}")
            elif t == 8:
                mode, w, h = r.cu16(), r.u16(), r.u16()
                dsize, csize, hsize, coff, hoff = r.cu32(), r.cu32(), r.cu32(), r.u32(), r.u32()
                data = hlp_unpack(take(b, p + coff, csize), packing)
                out.append(f"{head} mode={mode} size={w}x{h} decompressed={dsize} data={csize}"
                           f" unpacked={len(data)} fnv={fnv1a64(data)}")
            else:
                raise FormatError(f"picture type {t}")
            if hsize:
                hb = take(b, p + hoff, hsize)
                nh, msize = u16(hb, 1), u32(hb, 3)
                q = 7 + 15 * nh + msize
                for j in range(nh):
                    e = 7 + 15 * j
                    hn, q = cstr(hb, q)
                    target, q = cstr(hb, q)
                    out.append(f"    hotspot kind={u8(hb, e):02x}:{u8(hb, e + 1):02x}:{u8(hb, e + 2):02x}"
                               f" rect={u16(hb, e + 3)},{u16(hb, e + 5)},{u16(hb, e + 7)},{u16(hb, e + 9)}"
                               f" value={u32(hb, e + 11)} name={esc(hn)} target={esc(target)}")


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
    if d[:4] == HLP_MAGIC:
        return "hlp"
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
        elif kind == "hlp":
            dump_hlp(d, out)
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
