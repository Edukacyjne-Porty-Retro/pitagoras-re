#!/usr/bin/env python3
"""Write made-up student files, whole and cut short, for comparing the two readers.

    python3 -I tools/studentfixtures.py work/students-test

The files hold invented values only (docs/formats.md#student-files): a results file with three
records and four progress points, every prefix of it, one with trailing bytes, a student list and
an empty results file; a test results file (usr0001.tst) with every prefix of it (usrNNNN.tst from
usr0300) and one with trailing bytes.
"""
import os
import struct
import sys


def record(file, topics, percent, exercises, day, month, year, hour, minute, level):
    topics = (topics + [0] * 4)[:4]
    exercises = (exercises + [200] * 15)[:15]
    return struct.pack("<H4BB15BBBHBBB", file, *topics, percent, *exercises, day, month, year, hour, minute, level)


def results():
    recs = [record(25, [11], 70, [70], 20, 12, 2026, 10, 5, 81),
            record(19, [11, 12], 45, [45, 30], 21, 12, 2026, 11, 30, 81),
            record(4, [29], 100, [100], 22, 12, 2026, 9, 0, 82)]
    points = [(20, 10, 12, 2026), (35, 15, 12, 2026), (50, 20, 12, 2026), (1, 22, 12, 2026)]
    return (struct.pack("<H", len(recs)) + b"".join(recs) + struct.pack("<H", len(points))
            + b"".join(struct.pack("<BBBH", *p) for p in points))


def tests():
    items = [(b"&&alg", 1), (b"*1*alg^ 00:02:10   ", 28), (b"&&alg", 2), (b"*2*alg^ 01:00:05   ", 68),
             (b"&&geo", 1), (b"alg", 68)]
    return struct.pack("<H", len(items)) + b"".join(bytes([len(s)]) + s + bytes([v]) for s, v in items)


def main(argv):
    out = argv[1]
    os.makedirs(out, exist_ok=True)
    for name in os.listdir(out):
        os.remove(os.path.join(out, name))
    d = results()
    with open(os.path.join(out, "usr0001.DT2"), "wb") as f:
        f.write(d)
    for n in range(len(d)):
        with open(os.path.join(out, f"usr{n + 100:04d}.DT1"), "wb") as f:
            f.write(d[:n])
    with open(os.path.join(out, "usr0002.DT2"), "wb") as f:
        f.write(d + b"\x07\x08\x09")
    with open(os.path.join(out, "usr0003.DT2"), "wb") as f:
        f.write(struct.pack("<HH", 0, 0))
    t = tests()
    with open(os.path.join(out, "usr0001.tst"), "wb") as f:
        f.write(t)
    for n in range(len(t)):
        with open(os.path.join(out, f"usr{n + 300:04d}.tst"), "wb") as f:
            f.write(t[:n])
    with open(os.path.join(out, "usr0002.tst"), "wb") as f:
        f.write(t + b"\x01")
    with open(os.path.join(out, "usr0003.tst"), "wb") as f:
        f.write(b"\x00\x00")
    with open(os.path.join(out, "userlist.pit"), "wb") as f:
        f.write("Uczeń|usr0001\r\nAla Kot|usr0002\r\n".encode("cp1250"))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
