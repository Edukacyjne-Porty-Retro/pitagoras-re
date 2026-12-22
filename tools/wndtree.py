#!/usr/bin/env python3
"""Read a window tree recorded by work/wndtree.exe (`tree FILE` step of tools/wine/run.sh).

    python3 -I tools/wndtree.py work/m5/s4-exercise.txt [--all] [--hidden]

Prints the original's windows one per line, indented by depth, each with its rectangle relative
to its parent's client area (top-level windows: to the screen):

    <class> "<text>" id=<id> style=<hex> <x>,<y> <w>x<h> [client <cx>,<cy> <cw>x<ch>]

The client part appears when the client area differs from the outer rectangle (frames, captions,
menus, borders); cx, cy are the client area's offset inside the outer rectangle. Wine's own
windows (IME, DDE, tray) are left out unless --all; hidden windows unless --hidden.
"""
import re
import sys

LINE = re.compile(r'^( *)([0-9a-f]{8}) class="((?:[^"\\]|\\.)*)" text="((?:[^"\\]|\\.)*)" id=(-?\d+) '
                  r'style=([0-9a-f]{8}) exstyle=([0-9a-f]{8}) vis=([01]) '
                  r'win=(-?\d+),(-?\d+),(\d+)x(\d+) client=(-?\d+),(-?\d+),(\d+)x(\d+)$')
WINE_CLASSES = {"IME", "Wine IME", "WineDdeServerName", "WineDdeEventClass", "Shell_TrayWnd", "#32769"}


def parse(data):
    nodes, stack = [], []
    for raw in data.splitlines():
        m = LINE.match(raw.decode("cp1250", "replace"))
        if not m:
            continue
        depth = len(m.group(1)) // 2
        n = {
            "depth": depth, "hwnd": m.group(2), "cls": m.group(3), "text": m.group(4),
            "id": int(m.group(5)), "style": int(m.group(6), 16), "exstyle": int(m.group(7), 16),
            "vis": m.group(8) == "1",
            "win": tuple(int(m.group(i)) for i in range(9, 13)),
            "client": tuple(int(m.group(i)) for i in range(13, 17)),
            "children": [],
        }
        del stack[depth:]
        n["parent"] = stack[-1] if stack else None
        (stack[-1]["children"] if stack else nodes).append(n)
        stack.append(n)
    return nodes


def show(n, out, hidden):
    if not n["vis"] and not hidden:
        return
    x, y, w, h = n["win"]
    p = n["parent"]
    if p:
        x -= p["client"][0]
        y -= p["client"][1]
    s = f'{"  " * n["depth"]}{n["cls"]} "{n["text"]}" id={n["id"]} style={n["style"]:08x} {x},{y} {w}x{h}'
    cx, cy, cw, ch = n["client"]
    if (cx, cy, cw, ch) != n["win"]:
        s += f' client {cx - n["win"][0]},{cy - n["win"][1]} {cw}x{ch}'
    if not n["vis"]:
        s += " hidden"
    out.append(s)
    for c in n["children"]:
        show(c, out, hidden)


def main(argv):
    args = [a for a in argv[1:] if not a.startswith("--")]
    if len(args) != 1:
        print(__doc__.strip(), file=sys.stderr)
        return 2
    with open(args[0], "rb") as f:
        roots = parse(f.read())
    out = []
    for n in roots:
        if "--all" in argv or n["cls"] not in WINE_CLASSES:
            show(n, out, "--hidden" in argv)
    sys.stdout.write("\n".join(out) + "\n")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
