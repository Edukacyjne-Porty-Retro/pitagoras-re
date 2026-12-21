#!/usr/bin/env python3
"""Print a manifest of the user's Pitagoras 2000 folder: path, size, MD5, kind.

    python3 -I tools/manifest.py ["Pitagoras 2000"] > docs/manifest.tsv

The manifest holds names, sizes and hashes only, never content, so it may be committed.
"kind" is decided from the first bytes, not the extension.
"""
import hashlib
import os
import sys


def kind(head: bytes) -> str:
    if head.startswith(b"MZ"):
        return "exe"
    if head.startswith(b"\x01BRF\x01"):
        return "archive-brf"
    if head.startswith(b"GTSYS"):
        return "archive-gtsys"
    if head.startswith(b"RIFF") and head[8:12] == b"WAVE":
        return "wav"
    if head.startswith(b"RIFF") and head[8:12] == b"AVI ":
        return "avi"
    if head.startswith(b"BM"):
        return "bmp"
    if head.startswith(b"\x00\x01\x00\x00"):
        return "ttf"
    if head.startswith(b"?_\x03\x00"):
        return "winhelp"
    if head.startswith(b"[InternetShortcut]"):
        return "url"
    return "other"


def main() -> int:
    root = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), "..", "Pitagoras 2000")
    if not os.path.isdir(root):
        print(f"not a folder: {root}", file=sys.stderr)
        return 1
    print("path\tsize\tmd5\tkind")
    for dirpath, dirnames, filenames in os.walk(root):
        dirnames.sort()
        for name in sorted(filenames, key=str.upper):
            path = os.path.join(dirpath, name)
            with open(path, "rb") as f:
                data = f.read()
            rel = os.path.relpath(path, root).replace(os.sep, "/")
            print(f"{rel}\t{len(data)}\t{hashlib.md5(data).hexdigest()}\t{kind(data[:32])}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
