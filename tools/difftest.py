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


def main():
    root, tool = sys.argv[1], sys.argv[2]
    count = int(sys.argv[3]) if len(sys.argv) > 3 else 400
    work = os.path.join(HERE, "..", "work", "difftest")
    shutil.rmtree(work, ignore_errors=True)
    rng = random.Random(1999)
    base = samples(root)
    failures = 0
    for i in range(count):
        name, d = base[i % len(base)]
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
    print(f"{count} damaged files, {failures} differences")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
