#!/usr/bin/env python3
"""Differential test on damaged input: both readers must also agree when files are broken.

    python3 -I tools/difftest.py "Pitagoras 2000" build/cli/pit-tool [count]

Takes small real files and archive members, writes truncated and corrupted copies into
work/difftest/ (git-ignored), dumps each with tools/pitfmt.py and with pit-tool, and reports the
first files whose dumps differ. Deterministic (fixed seed).
"""
import os
import random
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import pitfmt  # noqa: E402


def compact_ne(d):
    """A small NE file for the damage test: the original headers and resource table, followed by the
    data of its menus, dialogs and strings and three bitmaps; other resources become empty."""
    _, table, shift, _ = pitfmt.parse_ne(d)
    p = table + 2
    while pitfmt.u16(d, p):
        p += 8 + 12 * pitfmt.u16(d, p + 2)
    p += 2
    while d[p]:
        p += 1 + d[p]
    out = bytearray(d[:p + 1])
    unit = 1 << shift
    bitmaps = 0
    # patch each table entry in place
    q = table + 2
    while pitfmt.u16(d, q):
        t, count = pitfmt.u16(d, q), pitfmt.u16(d, q + 2)
        for i in range(count):
            e = q + 8 + 12 * i
            off, ln = pitfmt.u16(d, e) << shift, pitfmt.u16(d, e + 2) << shift
            keep = t in (0x8004, 0x8005, 0x8006) or (t == 0x8002 and bitmaps < 3)
            if t == 0x8002 and keep:
                bitmaps += 1
            if keep:
                out += bytes(-len(out) % unit)
                new = len(out)
                out += d[off:off + ln]
                out[e:e + 2] = (new >> shift).to_bytes(2, "little")
            else:
                out[e:e + 4] = bytes(4)
        q += 8 + 12 * count
    return bytes(out)


def samples(root):
    """(name, bytes) pairs: top-level files and archive members, each at most 64 KiB."""
    out = []
    for rel in pitfmt.list_folder(root):
        with open(os.path.join(root, rel), "rb") as f:
            d = f.read()
        if d[:5] in pitfmt.ARCHIVE_MAGICS:
            out.append((rel, d[:4096]))  # a damaged archive: directory and the start of the data
            for name, off, size in pitfmt.parse_archive(d)[3][:6]:
                start = off + pitfmt.ARCHIVE_BASE
                out.append((name.decode("cp1250"), d[start:start + min(size, 65536)]))
        elif len(d) <= 65536:
            out.append((rel, d))
        else:
            out.append((rel, d[:65536]))
    return out


def mutate(rng, d):
    d = bytearray(d)
    op = rng.randrange(4)
    if op == 0 and d:
        del d[rng.randrange(len(d)):]
    elif op == 1:
        for _ in range(rng.randrange(1, 8)):
            if d:
                d[rng.randrange(len(d))] = rng.randrange(256)
    elif op == 2 and len(d) > 8:
        p = rng.randrange(min(len(d) - 4, 64))
        d[p:p + 4] = rng.randrange(1 << 32).to_bytes(4, "little")
    else:
        d += bytes(rng.randrange(256) for _ in range(rng.randrange(1, 9)))
    return bytes(d)


MARKUP_KEYS = [b"\\begin text", b"\\end text", b"\\begin question", b"\\end question",
               b"\\begin help", b"\\end help", b"\\begin pictures", b"\\end pictures",
               b"\\end exercise", b"\\points 3", b"\\length 2", b"/C/ 1", b"/W/ x", b"[TL] T",
               b"\\globalexit", b"\\evaluate", b"\\scale 0,0,1,1", b"\\window 1,1,2,2", b":E", b"/E/",
               b".topic X", b"/def D", b"/pict p.bmp", b"/end", b".play a.wav", b".ex tas", b"$\\circ$ $",
               b"\\ex", b"[TP] c", b"\\half", b"\\8"]


def markup_samples(root):
    """(name, records, xor key) of markup members: exercises, textbooks, glossaries."""
    out = []
    import pitmarkup
    for arc, name, data in pitmarkup.members(root):
        up = name.upper()
        if up.endswith(b".EXF"):
            out.append((name, pitfmt.parse_strings(data, 4), 4))
        elif up in (b"PODR.DAT", b"DICT.DAT", b"GPOS.DAT", b"LIST.DAT"):
            out.append((name, pitfmt.parse_strings(data, 0), 0))
    return out


def mutate_lines(rng, recs):
    recs = list(recs)
    for _ in range(rng.randrange(1, 6)):
        op = rng.randrange(6)
        i = rng.randrange(len(recs)) if recs else 0
        if op == 0 and recs:
            del recs[i]
        elif op == 1 and recs:
            recs.insert(i, recs[rng.randrange(len(recs))])
        elif op == 2:
            recs.insert(i, rng.choice(MARKUP_KEYS))
        elif op == 3 and recs:
            recs[i] = rng.choice(MARKUP_KEYS)
        elif op == 4 and recs:
            del recs[rng.randrange(len(recs)):]
        elif recs:
            j = rng.randrange(len(recs))
            recs[i], recs[j] = recs[j], recs[i]
    return recs


def brf_archive(members):
    """A BRF archive holding (name, bytes) members."""
    head = bytearray(b"\x01BRF\x01") + len(members).to_bytes(2, "little")
    dir_size = sum(1 + len(n) + 8 for n, _ in members)
    pos = len(head) + dir_size
    body = bytearray()
    for n, d in members:
        head += bytes([len(n)]) + n + (pos - 5).to_bytes(4, "little") + len(d).to_bytes(4, "little")
        pos += len(d)
        body += d
    return bytes(head + body)


def encode_strings(recs, key):
    out = bytearray()
    for r in recs:
        r = r[:255]
        out += bytes([len(r)]) + bytes(b ^ key for b in r)
    return bytes(out)


def markup_difftest(root, tool, count, work):
    rng = random.Random(2000)
    base = markup_samples(root)
    failures = 0
    for i in range(count):
        folder = os.path.join(work, f"m{i:04d}")
        os.makedirs(folder)
        picks = [base[rng.randrange(len(base))] for _ in range(rng.randrange(1, 4))]
        members = [(n, encode_strings(mutate_lines(rng, recs), key)) for n, recs, key in picks]
        with open(os.path.join(folder, "T.RES"), "wb") as f:
            f.write(brf_archive(members))
        for cmd in (["dump"], ["selftest"]):
            py = subprocess.run([sys.executable, "-I", os.path.join(HERE, "pitmarkup.py")] + cmd + [folder],
                                capture_output=True, timeout=60)
            cc = subprocess.run([tool, "markup" if cmd == ["dump"] else "selftest", folder],
                                capture_output=True, timeout=60)
            if py.returncode != cc.returncode or py.stdout != cc.stdout or py.stderr:
                failures += 1
                if failures <= 5:
                    print(f"DIFF markup {cmd[0]} {folder}: python rc={py.returncode} c++ rc={cc.returncode}")
                    pl, cl = py.stdout.decode(errors="replace").splitlines(), cc.stdout.decode(errors="replace").splitlines()
                    for a, b in zip(pl + [""] * len(cl), cl + [""] * len(pl)):
                        if a != b:
                            print(f"  py : {a}\n  c++: {b}")
                            break
                    if py.stderr:
                        print("  py stderr:", py.stderr.decode(errors="replace").strip().splitlines()[-1])
    print(f"{count} damaged markup folders, {failures} differences")
    return failures


CATALOG_KEYS = [b"/E/", b"E", b"S", b"21#7SYM-01.exf", b"2#P-SYM-7.exf", b"1#", b"#", b"%Topic[21]",
                b"*SECT[10,21,]", b"%[", b"]x[", b"\\ex", b"[TP] \\ex", b"klasa 9", b"pit-p7.res", b"PIT-P8.RES"]


def gtsys_archive(members):
    return b"GTSYS" + brf_archive(members)[5:]


def catalog_difftest(root, tool, count, work):
    """Damaged copies of the files the catalog reads: CONTROL.DAT (MOD.DAT), both banks' trees and
    a few level archives with their lists, names and exercise files."""
    import pitmarkup
    rng = random.Random(2001)
    real = pitmarkup.DataFolder(root)
    mod = real.records(b"CONTROL.DAT", b"MOD.DAT")
    trees = [real.records(b, t) for b in (b"pit-p.bnk", b"pit-l.bnk") for t in (b"MTREE.DAT", b"MPODR.DAT")]
    levels = [m for m in mod if m != b"/E/"]
    failures = 0

    def damage(recs):
        return mutate_lines(rng, recs + [rng.choice(CATALOG_KEYS)]) if rng.random() < 0.7 else recs

    for i in range(count):
        folder = os.path.join(work, f"c{i:04d}")
        os.makedirs(folder)
        files = {"CONTROL.DAT": gtsys_archive([(b"MOD.DAT", encode_strings(damage(list(mod)), 0))])}
        for bank in (b"pit-p.bnk", b"pit-l.bnk"):
            files[bank.decode()] = gtsys_archive([(t, encode_strings(damage(rng.choice(trees)), 0))
                                                  for t in (b"MTREE.DAT", b"MPODR.DAT")])
        for lv in rng.sample(levels, rng.randrange(1, len(levels) + 1)):
            lst = real.records(lv, b"list.dat")
            members = [(b"list.dat", encode_strings(damage(lst), 0)),
                       (b"name.dat", encode_strings(damage(real.records(lv, b"name.dat")), 0))]
            for r in rng.sample(lst[1:], min(len(lst) - 1, 12)):
                name = r.split(b"#")[-1]
                recs = real.records(lv, name)
                if recs:
                    members.append((name, encode_strings(damage(recs[:4]), 4)))
            files[lv.decode().upper() if rng.random() < 0.5 else lv.decode()] = brf_archive(members)
        for name, d in files.items():
            with open(os.path.join(folder, name), "wb") as f:
                f.write(d)
        py = subprocess.run([sys.executable, "-I", os.path.join(HERE, "pitmarkup.py"), "catalog", folder],
                            capture_output=True, timeout=60)
        cc = subprocess.run([tool, "catalog", folder], capture_output=True, timeout=60)
        if py.returncode != cc.returncode or py.stdout != cc.stdout or py.stderr:
            failures += 1
            if failures <= 5:
                print(f"DIFF catalog {folder}: python rc={py.returncode} c++ rc={cc.returncode}")
                pl, cl = py.stdout.decode(errors="replace").splitlines(), cc.stdout.decode(errors="replace").splitlines()
                for a, b in zip(pl + [""] * len(cl), cl + [""] * len(pl)):
                    if a != b:
                        print(f"  py : {a}\n  c++: {b}")
                        break
                if py.stderr:
                    print("  py stderr:", py.stderr.decode(errors="replace").strip().splitlines()[-1])
    print(f"{count} damaged catalog folders, {failures} differences")
    return failures


def main():
    root, tool = sys.argv[1], sys.argv[2]
    count = int(sys.argv[3]) if len(sys.argv) > 3 else 400
    work = os.path.join(HERE, "..", "work", "difftest")
    shutil.rmtree(work, ignore_errors=True)
    rng = random.Random(1999)
    base = samples(root)
    failures = 0
    def one(i, name, d):
        nonlocal failures
        folder = os.path.join(work, f"{i:04d}")
        os.makedirs(folder)
        path = os.path.join(folder, os.path.basename(name))
        with open(path, "wb") as f:
            f.write(mutate(rng, d))
        py = subprocess.run([sys.executable, "-I", os.path.join(HERE, "pitfmt.py"), "dump", path],
                            capture_output=True, timeout=60)
        cc = subprocess.run([tool, "dump", path], capture_output=True, timeout=60)
        if py.returncode != 0 or cc.returncode != 0 or py.stdout != cc.stdout:
            failures += 1
            if failures <= 5:
                print(f"DIFF {path}: python rc={py.returncode} c++ rc={cc.returncode}")
                pl, cl = py.stdout.decode(errors="replace").splitlines(), cc.stdout.decode(errors="replace").splitlines()
                for a, b in zip(pl + [""] * len(cl), cl + [""] * len(pl)):
                    if a != b:
                        print(f"  py : {a}\n  c++: {b}")
                        break
                if py.stderr:
                    print("  py stderr:", py.stderr.decode(errors="replace").strip().splitlines()[-1])
                if cc.stderr:
                    print("  c++ stderr:", cc.stderr.decode(errors="replace").strip())
    for i in range(count):
        name, d = base[i % len(base)]
        one(i, name, d)
    print(f"{count} damaged files, {failures} differences")
    # executables: a compact copy of each NE file, so that the resource decoders are reached
    ne = []
    for rel in pitfmt.list_folder(root):
        with open(os.path.join(root, rel), "rb") as f:
            d = f.read()
        if d[:2] == b"MZ" and len(d) > 0x40 and d[pitfmt.u32(d, 0x3C):pitfmt.u32(d, 0x3C) + 2] == b"NE":
            ne.append((rel.rsplit(".", 1)[0] + "-small.exe", compact_ne(d)))
    before = failures
    n = max(count // 5, 1) if ne else 0
    for j in range(n):
        name, d = ne[j % len(ne)]
        one(count + j, name, d)
    print(f"{n} damaged executables, {failures - before} differences")
    # help files: damaged copies of every WinHelp file, so that the topic and picture decoders are
    # reached (docs/help.md)
    hlp = []
    for rel in pitfmt.list_folder(root):
        with open(os.path.join(root, rel), "rb") as f:
            d = f.read()
        if d[:4] == pitfmt.HLP_MAGIC:
            hlp.append((rel, d))
    before = failures
    n_hlp = max(count // 5, 1) if hlp else 0
    for j in range(n_hlp):
        name, d = hlp[j % len(hlp)]
        one(count + n + j, name, d)
    print(f"{n_hlp} damaged help files, {failures - before} differences")
    failures += markup_difftest(root, tool, max(count // 4, 1), work)
    failures += catalog_difftest(root, tool, max(count // 10, 1), work)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
