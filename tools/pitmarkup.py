#!/usr/bin/env python3
"""Reference reader for the Pitagoras 2000 markup: exercise files (.EXF), the textbook (PODR.DAT)
and the glossary (DICT.DAT). Rules: docs/markup.md. The C++ twin is core/src/markup.cpp; both must
print identical dumps (tools/check.sh).

    python3 -I tools/pitmarkup.py dump <folder>       # parse trees of every markup file
    python3 -I tools/pitmarkup.py selftest <folder>   # unknown commands and unresolved references
    python3 -I tools/pitmarkup.py catalog <folder>    # topic trees, levels, the chooser's files (docs/catalog.md)

Lines stay raw CP1250 bytes; the dump quotes them like tools/pitfmt.py.
"""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import pitfmt  # noqa: E402

BLANK = b"---"          # what the EXE writes over a line it has consumed
PAD = b" "              # line appended after a help block

# Picture commands the EXE's interpreter tests for, in its order. COLOR and TEXTCOLOR are tested
# on an upper-cased copy of the line, the others as written.
PICTURE_COMMANDS = [b"\\window", b"\\COLOR", b"\\TEXTCOLOR", b"\\scale", b"\\linefn", b"\\text",
                    b"\\point", b"\\dotted", b"\\solid", b"\\draw", b"\\axis", b"\\segment",
                    b"\\squarefn", b"\\cos", b"\\ctg", b"\\ftrln", b"\\twofn2", b"\\tg", b"\\sin",
                    b"\\powerln", b"\\logln", b"\\cube", b"\\cubeoversqr", b"\\poly4", b"\\poly6",
                    b"\\cls", b"\\sqrbsqrt", b"\\sqroversqr", b"\\ellipse"]
UPPER_MATCHED = {b"\\COLOR", b"\\TEXTCOLOR"}

# Math commands: the substitution table and the structural commands of the math renderer.
MATH_SYMBOLS = [b"\\ldots", b"\\cdot", b"\\Circle", b"\\geq", b"\\leq", b"\\pi", b"\\bigl(",
                b"\\ge", b"\\le", b"\\infty", b"\\Delta", b"\\delta", b"\\quad", b"\\cap",
                b"\\rightarrow", b"\\leftarrow", b"\\gamma", b"\\atp", b"\\btm", b"\\alpha",
                b"\\Alpha", b"\\int", b"\\in", b"\\{", b"\\}", b"\\vec", b"\\neq", b"\\cup",
                b"\\beta", b"\\setminus", b"\\Omega", b"\\Sigma", b"\\vln", b"\\not", b"\\ "]
MATH_STRUCTURE = [b"\\frac", b"\\fraq", b"\\sqrt", b"\\text", b"\\bigr", b"\\bigl"]


def upper(b):
    return bytes(c - 32 if 97 <= c <= 122 else c for c in b)


def nospace(b):
    return b.replace(b" ", b"")


def pascal_val(b):
    """Turbo Pascal Val into an integer: optional sign, decimal or $hex digits, nothing else."""
    m = re.fullmatch(rb"[+-]?(\$[0-9A-Fa-f]{1,8}|[0-9]{1,9})", b)
    if not m:
        return None
    neg = b[:1] == b"-"
    digits = b.lstrip(b"+-")
    v = int(digits[1:], 16) if digits[:1] == b"$" else int(digits)
    return -v if neg else v


def parse_int(b):
    v = pascal_val(b)
    return "?" if v is None else str(v)


# --- line classes (the page painter's rules) -----------------------------------------------------

def classify(line):
    """(class, detail) for one line of a text, help, pictures or textbook block."""
    if b".ex" in line:
        return "exlink", nospace(line[4:])
    for k in (b".bankpic", b".respic", b".controlpic"):
        if k in line:
            return "bitmap", line
    if b".play" in line:
        return "sound", nospace(line[6:])
    if b"." in line and b"textcolor" in line:
        return "color", line
    if b"[NX]" in line:
        return "page", b""
    if line[:1] == b"\\":
        if b"\\lose" in line:
            return "lose", nospace(line[5:])
        if b"\\cr" in line:
            return "cr", b""
        if b"\\cls" in line:
            return "cls", b""
        if line.startswith(b"\\inside"):
            return "inside", b""
        if line.startswith(b"\\firstfree"):
            return "firstfree", b""
        return "picture", line
    if b"\\cr" in line:
        return "crtext", line
    return "text", line


def picture_matches(line):
    """EXE picture keywords contained in the line (substring test, as the interpreter does)."""
    up = upper(line)
    return [k for k in PICTURE_COMMANDS if k in (up if k in UPPER_MATCHED else line)]


def math_commands(line):
    """Commands used inside $...$ segments of a text line."""
    out = []
    parts = line.split(b"$")
    for seg in parts[1::2]:
        out += re.findall(rb"\\[A-Za-z]+|\\.", seg, re.S)
    return out


def math_known(cmd):
    return cmd in MATH_STRUCTURE or any(cmd == s or (s.endswith(b"(") and cmd == s[:-1])
                                        for s in MATH_SYMBOLS)


# --- exercise files (the loader's rules) ---------------------------------------------------------

class Lines:
    """The loader's working list: 1-based, consumed lines overwritten with BLANK."""

    def __init__(self, items):
        self.items = items  # [record index, bytes]

    def find(self, key, window):
        for i in range(1, min(window, len(self.items)) + 1):
            if key in self.items[i - 1][1]:
                return i
        return 0

    def get(self, i):
        return self.items[i - 1][1] if 1 <= i <= len(self.items) else b""

    def blank(self, i):
        self.items[i - 1][1] = BLANK

    def block(self, start, end_key):
        """Lines after start up to the first one containing end_key (not included)."""
        out = []
        i = start + 1
        while i <= len(self.items) and end_key not in self.items[i - 1][1]:
            out.append(self.items[i - 1][1])
            i += 1
        if i > len(self.items):
            raise pitfmt.FormatError(f"no {end_key.decode()} after line {start}")
        return out


def help_window_fixup(lines):
    """Default \\window lines the loader inserts before a \\scale that has none."""
    lines = list(lines)
    n = len(lines)
    k = 2
    while k <= n - 1:
        if (b"\\scale" in lines[k - 1] and b"\\window" not in lines[k]
                and b"\\window" not in lines[k - 2]
                and not any(b"\\window" in lines[j - 1] for j in range(1, k))):
            lines.insert(k - 1, b"\\window 0,0,35,7")
        k += 1
    if lines and b"\\scale" in lines[0] and (len(lines) == 1 or b"\\window" not in lines[1]):
        lines.insert(0, b"\\window 0,0,45,9")
    return lines


def punctuation_spaces(lines):
    """A space after , - . : ; followed by anything but a space (exercise and question text)."""
    out = []
    for s in lines:
        s = bytearray(s)
        i = 0
        while i + 1 < len(s):
            if s[i] in b",-.:;" and s[i + 1] != 0x20:
                s.insert(i + 1, 0x20)
                del s[255:]
            i += 1
        out.append(bytes(s))
    return out


def parse_exercise(items):
    L = Lines(items)
    ex = {"globalexit": False, "disabled": False, "title": None, "text": None, "questions": []}
    for flag in ("globalexit", "disabled"):
        i = L.find(b"\\" + flag.encode(), len(L.items))
        if i:
            ex[flag] = True
            del L.items[i - 1]
    i = L.find(b"\\begin text", len(L.items))
    if i:
        L.blank(i)
        ex["text"] = punctuation_spaces(L.block(i, b"\\end text"))
    i = L.find(b"[TL]", len(L.items))
    if i:
        ex["title"] = L.get(i)[7:][:70]
        L.blank(i)
    while True:
        qend = L.find(b"\\end question", len(L.items)) or 1
        q = {"title": None, "points": None, "weight": None, "length": None, "evaluate": False,
             "answers": [], "text": None, "help": None, "pictures": None}
        i = L.find(b"[TL]", qend)
        if i:
            q["title"] = L.get(i)[7:][:75]
            L.blank(i)
        i = L.find(b"\\points", qend)
        if not i:
            raise pitfmt.FormatError("question without \\points")
        q["points"] = nospace(L.get(i)[7:])
        i = L.find(b"/W/", qend)
        if i:
            q["weight"] = nospace(L.get(i)[4:])
        i = L.find(b"\\length", qend)
        if not i:
            raise pitfmt.FormatError("question without \\length")
        q["length"] = nospace(L.get(i)[7:])
        q["evaluate"] = L.find(b"\\evaluate", qend) != 0
        while True:
            i = L.find(b"/C/", qend)
            if not i:
                raise pitfmt.FormatError("question without /C/")
            q["answers"].append(nospace(L.get(i)[4:]))
            L.blank(i)
            if not L.find(b"/C/", qend):
                break
        for key, end, field in ((b"\\begin text", b"\\end text", "text"),
                                (b"\\begin help", b"\\end help", "help"),
                                (b"\\begin pictures", b"\\end pictures", "pictures")):
            i = L.find(key, qend)
            if i:
                L.blank(i)
                q[field] = L.block(i, end)
        if q["text"] is not None:
            q["text"] = punctuation_spaces(q["text"])
        if q["help"] is not None:
            q["help"] = help_window_fixup(q["help"] + [PAD])
        ex["questions"].append(q)
        del L.items[:qend]
        qend = L.find(b"\\end question", len(L.items)) or 1
        if not L.find(b"\\begin question", qend):
            break
    return ex


def parse_exf(recs):
    """Header and exercises of one decoded .EXF record list."""
    f = {"ex": False, "code": b"", "exercises": [], "errors": [], "discarded": 0}
    pos = 0
    if not recs:
        raise pitfmt.FormatError("empty file")
    if b"\\ex" in recs[0]:
        f["ex"] = True
        pos = 1
    if pos >= len(recs):
        raise pitfmt.FormatError("no header line")
    f["header"] = recs[pos][:5]
    f["code"] = nospace(recs[pos][5:])
    pos += 1
    while True:
        items = []
        done = False
        while True:
            if pos >= len(recs):
                f["errors"].append("no :E")
                done = True
                break
            r = recs[pos]
            pos += 1
            if r == b":E":
                done = True
                break
            items.append([pos - 1, r])
            if b"\\end exercise" in r:
                break
        if done:
            f["discarded"] = len(items)
            break
        try:
            f["exercises"].append(parse_exercise(items))
        except pitfmt.FormatError as e:
            f["errors"].append(f"exercise {len(f['exercises'])}: {e}")
            f["exercises"].append(None)
    return f


# --- textbook and glossary -----------------------------------------------------------------------

def parse_textbook(recs):
    """PODR.DAT: sections opened by .topic, up to the /E/ record."""
    topics = []
    for r in recs:
        if r == b"/E/":
            break
        if b".topic" in r:
            topics.append([r[7:], []])
        elif topics:
            topics[-1][1].append(r)
    return topics


def parse_dict(recs):
    entries = []
    cur = None
    for r in recs:
        if r == b"/E/":
            break
        if r.startswith(b"/def"):
            cur = {"term": r[5:], "lines": [], "pict": None}
        elif r.startswith(b"/pict") and cur is not None:
            cur["pict"] = nospace(r[5:])
        elif r.startswith(b"/end") and cur is not None:
            entries.append(cur)
            cur = None
        elif cur is not None:
            cur["lines"].append(r)
    return entries


# --- dump ----------------------------------------------------------------------------------------

q = pitfmt.esc


def dump_block(out, name, lines, indent):
    if lines is None:
        return
    out.append(f"{indent}{name} {len(lines)}")
    for ln in lines:
        cls, detail = classify(ln)
        extra = ""
        if cls == "picture":
            extra = " match=" + ",".join(k[1:].decode() for k in picture_matches(ln))
        elif cls in ("text", "crtext"):
            cmds = math_commands(ln)
            unknown = [c for c in cmds if not math_known(c)]
            if unknown:
                extra = " math_unknown=" + q(b" ".join(unknown))
        out.append(f"{indent}  {cls} {q(ln)}{extra}")


def opt(b):
    return "-" if b is None else q(b)


def dump_exf(path, recs, out):
    f = parse_exf(recs)
    out.append(f"exf {q(path)} ex={'yes' if f['ex'] else 'no'} header={q(f['header'])} "
               f"code={q(f['code'])} exercises={len(f['exercises'])} discarded={f['discarded']}")
    for e in f["errors"]:
        out.append(f"  error {q(e.encode())}")
    for n, ex in enumerate(f["exercises"]):
        if ex is None:
            continue
        out.append(f"  exercise {n} title={opt(ex['title'])} globalexit={int(ex['globalexit'])} "
                   f"disabled={int(ex['disabled'])} questions={len(ex['questions'])}")
        dump_block(out, "text", ex["text"], "    ")
        for m, qq in enumerate(ex["questions"]):
            out.append(f"    question {m} title={opt(qq['title'])} points={q(qq['points'])}="
                       f"{parse_int(qq['points'])} weight={opt(qq['weight'])} "
                       f"length={q(qq['length'])}={parse_int(qq['length'])} "
                       f"evaluate={int(qq['evaluate'])}")
            for a in qq["answers"]:
                out.append(f"      answer {q(a)}")
            dump_block(out, "text", qq["text"], "      ")
            dump_block(out, "help", qq["help"], "      ")
            dump_block(out, "pictures", qq["pictures"], "      ")


def dump_textbook(path, recs, out):
    topics = parse_textbook(recs)
    out.append(f"textbook {q(path)} topics={len(topics)}")
    for name, lines in topics:
        out.append(f"  topic {q(name)}")
        dump_block(out, "lines", lines, "    ")


def dump_dict(path, recs, out):
    entries = parse_dict(recs)
    out.append(f"glossary {q(path)} entries={len(entries)}")
    for e in entries:
        out.append(f"  def {q(e['term'])} pict={opt(e['pict'])}")
        dump_block(out, "lines", e["lines"], "    ")


def members(root):
    """(archive path, member name, bytes) of every archive member, in dump order."""
    for rel in pitfmt.list_folder(root):
        with open(os.path.join(root, rel), "rb") as fh:
            d = fh.read()
        if d[:5] not in pitfmt.ARCHIVE_MAGICS:
            continue
        try:
            entries = pitfmt.parse_archive(d)[3]
        except pitfmt.FormatError:
            continue  # the format dump reports it
        for name, off, size in entries:
            start = off + pitfmt.ARCHIVE_BASE
            yield rel, name, d[start:start + size]


def dump(root):
    out = ["pitagoras-markup 1"]
    for arc, name, data in members(root):
        up = name.upper()
        path = arc.encode() + b"/" + name
        try:
            if up.endswith(b".EXF"):
                dump_exf(path, pitfmt.parse_strings(data, 4), out)
            elif up == b"PODR.DAT":
                dump_textbook(path, pitfmt.parse_strings(data, 0), out)
            elif up == b"DICT.DAT":
                dump_dict(path, pitfmt.parse_strings(data, 0), out)
        except pitfmt.FormatError as e:
            out.append(f"  error {q(str(e).encode())}")
    return "\n".join(out) + "\n"


# --- catalog (docs/catalog.md); the C++ twin is core/src/catalog.cpp ---------------------------

def parse_tree(records):
    nodes = []
    for r in records:
        if r == b"/E/":
            break
        stars = [i for i in (r.find(b"*"), r.find(b"%")) if i >= 0]
        node = {"raw": r, "marker": len(r), "section": False, "label": b"", "ids": b""}
        if stars:
            m = min(stars)
            node["marker"] = m
            node["section"] = r[m:m + 1] == b"*"
            op = r.find(b"[", m)
            node["label"] = r[m + 1:] if op < 0 else r[m + 1:op]
            if op >= 0:
                cl = r.find(b"]", op)
                node["ids"] = r[op + 1:] if cl < 0 else r[op + 1:cl]
        nodes.append(node)
    return nodes


def scope_bank(scope):
    return b"pit-l.bnk" if scope == 2 else b"pit-p.bnk"


def scope_levels(scope, checked, mod):
    first = 5 if scope == 2 else 0
    return [mod[first + k] for k in range(5)
            if checked[first + k] and first + k < len(mod) and mod[first + k] != b"/E/"]


class DataFolder:
    def __init__(self, root):
        self.root = root
        self.files = pitfmt.list_folder(root)
        self.archives = {}

    def open(self, archive):
        key = archive.upper()
        if key in self.archives:
            return self.archives[key]
        members = {}
        self.archives[key] = members
        for f in self.files:
            if f.encode("utf-8", "surrogateescape").upper() != key:
                continue
            try:
                with open(os.path.join(self.root, f), "rb") as fh:
                    d = fh.read()
                for name, off, size in pitfmt.parse_archive(d)[3]:
                    start = off + pitfmt.ARCHIVE_BASE
                    members.setdefault(name.upper(), d[start:start + size])
            except (OSError, pitfmt.FormatError):
                members.clear()
            break
        return members

    def records(self, archive, name):
        data = self.open(archive).get(name.upper())
        if data is None:
            return []
        try:
            return pitfmt.parse_strings(data, 4 if name.upper().endswith(b".EXF") else 0)
        except pitfmt.FormatError:
            return []


def chooser_entries(folder, levels, ids, examples):
    out = []
    keys = ids.split(b",")
    for level in levels:
        lst = folder.records(level, b"list.dat")
        name = folder.records(level, b"name.dat")
        level_name = name[0] if name else b""
        for r in lst[1:]:
            if r == b"/E/":
                break
            h = r.find(b"#")
            key = r if h < 0 else r[:h]
            member = b"" if h < 0 else r[h + 1:]
            for k in keys:
                if not k or k not in key:
                    continue
                recs = folder.records(level, member)
                if not recs:
                    continue
                if (b"\\ex" in recs[0][:20]) == examples:
                    out.append((level, member, level_name))
    return out


def catalog(root):
    folder = DataFolder(root)
    out = ["pitagoras-catalog 1"]
    mod = folder.records(b"CONTROL.DAT", b"MOD.DAT")
    for scope in (1, 2):
        bank = scope_bank(scope)
        levels = scope_levels(scope, [True] * 10, mod)
        out.append(f"scope {scope} bank={q(bank)}")
        for lv in levels:
            name = folder.records(lv, b"name.dat")
            out.append(f"  level {q(lv)} name={q(name[0] if name else b'')}")
        for tree in (b"MTREE.DAT", b"MPODR.DAT"):
            nodes = parse_tree(folder.records(bank, tree))
            out.append(f"  tree {tree.decode()} nodes={len(nodes)}")
            for i, n in enumerate(nodes):
                out.append(f"    node {i} marker={n['marker']} section={1 if n['section'] else 0} "
                           f"label={q(n['label'])} ids={q(n['ids'])}")
                if tree != b"MTREE.DAT" or n["marker"] == len(n["raw"]) or n["section"]:
                    continue
                for ex in (False, True):
                    entries = chooser_entries(folder, levels, n["ids"], ex)
                    out.append(f"      {'examples' if ex else 'exercises'}={len(entries)}")
                    for a, m, lv in entries:
                        out.append(f"        {q(a)} {q(m)} {q(lv)}")
    return "\n".join(out) + "\n"


def main():
    if len(sys.argv) != 3 or sys.argv[1] not in ("dump", "selftest", "catalog"):
        print(__doc__, file=sys.stderr)
        return 2
    if sys.argv[1] == "dump":
        sys.stdout.buffer.write(dump(sys.argv[2]).encode("utf-8"))
        return 0
    if sys.argv[1] == "catalog":
        sys.stdout.buffer.write(catalog(sys.argv[2]).encode("utf-8"))
        return 0
    return selftest(sys.argv[2])


# Lines and math commands that do nothing in the EXE, documented one by one in docs/markup.md.
INERT_PICTURE_LINES = {b"\\half", b"\\full", b"\\cont", b"\\par", b"\\texcolor", b"\\frac"}
MATH_PENDING = {b"\\circ", b"\\,", b"\\cos", b"\\sin", b"\\.", b"\\8"}

# Defects of the shipped data (docs/markup.md#defects-of-the-original). The self-test fails only on
# problems not listed here.
KNOWN_DEFECTS = {
    'missing glossary picture "trown.bmp"',
    'missing glossary picture "twys.bmp"',
    'link to missing exercise set "try"',
    'link to missing exercise set "sym"',
    'PIT-P6.RES/LIST.DAT names missing member "P-OST"',
    'PIT-P8.RES/LIST.DAT names missing member "P-ROW"',
}


def blocks_of(path, data):
    """(where, lines) of every classified block in one markup member."""
    up = path.upper()
    if up.endswith(b".EXF"):
        f = parse_exf(pitfmt.parse_strings(data, 4))
        if f["errors"]:
            raise pitfmt.FormatError("; ".join(f["errors"]))
        for n, ex in enumerate(f["exercises"]):
            yield f"exercise {n} text", ex["text"] or []
            for m, qq in enumerate(ex["questions"]):
                for k in ("text", "help", "pictures"):
                    yield f"exercise {n} question {m} {k}", qq[k] or []
    elif up.endswith(b"/PODR.DAT"):
        for name, lines in parse_textbook(pitfmt.parse_strings(data, 0)):
            yield f"topic {q(name)}", lines
    elif up.endswith(b"/DICT.DAT"):
        for e in parse_dict(pitfmt.parse_strings(data, 0)):
            yield f"def {q(e['term'])}", e["lines"]


def selftest(root):
    problems = []
    counts = {"files": 0, "lines": 0, "inert": 0, "math_pending": 0, "sounds": 0, "links": 0,
              "pictures": 0}
    files = {}
    codes = set()
    for arc, name, data in members(root):
        files[(arc, name.upper())] = data
        if name.upper().endswith(b".EXF"):
            try:
                codes.add(parse_exf(pitfmt.parse_strings(data, 4))["code"])
            except pitfmt.FormatError:
                pass
    for (arc, up), data in files.items():
        path = arc.encode() + b"/" + up
        if not (up.endswith(b".EXF") or up in (b"PODR.DAT", b"DICT.DAT")):
            continue
        counts["files"] += 1
        where0 = q(path)
        try:
            blocks = list(blocks_of(path, data))
        except pitfmt.FormatError as e:
            problems.append(f"{where0}: {e}")
            continue
        for where, lines in blocks:
            for ln in lines:
                counts["lines"] += 1
                cls, detail = classify(ln)
                tag = f"{where0} {where}: {q(ln)}"
                if cls == "picture":
                    if picture_matches(ln):
                        counts["pictures"] += 1
                    elif re.match(rb"\\[A-Za-z]*", ln).group(0) in INERT_PICTURE_LINES:
                        counts["inert"] += 1
                    else:
                        problems.append(f"unknown picture command: {tag}")
                elif cls in ("text", "crtext"):
                    if ln.count(b"$") % 2:
                        problems.append(f"unterminated $: {tag}")
                    for c in math_commands(ln):
                        if math_known(c):
                            continue
                        if c in MATH_PENDING:
                            counts["math_pending"] += 1
                        else:
                            problems.append(f"unknown math command {q(c)}: {tag}")
                elif cls == "sound":
                    counts["sounds"] += 1
                    if (arc, detail.upper()) not in files:
                        problems.append(f"missing sound {q(detail)}: {tag}")
                elif cls == "exlink":
                    counts["links"] += 1
                    if detail not in codes:
                        problems.append(f"link to missing exercise set {q(detail)}")
                elif cls in ("bitmap", "color"):
                    pass
        if up == b"DICT.DAT":
            for e in parse_dict(pitfmt.parse_strings(data, 0)):
                if e["pict"] and (arc, e["pict"].upper()) not in files:
                    problems.append(f"missing glossary picture {q(e['pict'])}")
    for (arc, up), data in files.items():
        if up == b"PODR.DAT":
            recs = pitfmt.parse_strings(data, 0)
            offs, p = [], 0
            for r in recs:
                if b".topic" in r:
                    offs.append(p)
                p += 1 + len(r)
            if (arc, b"GPOS.DAT") not in files:
                problems.append(f"{arc}/GPOS.DAT missing")
                continue
            gpos = [pascal_val(x) for x in pitfmt.parse_strings(files[(arc, b"GPOS.DAT")], 0)[:-1]]
            if gpos != offs:
                problems.append(f"{arc}/GPOS.DAT does not match the .topic offsets in PODR.DAT")
        if up == b"LIST.DAT":
            for r in pitfmt.parse_strings(data, 0)[1:-1]:
                target = r.rpartition(b"#")[2].upper()
                if (arc, target) not in files:
                    problems.append(f"{arc}/LIST.DAT names missing member {q(target)}")
    known = [p for p in problems if p in KNOWN_DEFECTS]
    new = [p for p in problems if p not in KNOWN_DEFECTS]
    for k, v in counts.items():
        print(f"{k:13} {v}")
    print(f"{'known_defects':13} {len(known)} of {len(KNOWN_DEFECTS)}")
    for p in known:
        print("  " + p)
    print(f"{'problems':13} {len(new)}")
    for p in new:
        print("  " + p)
    return 1 if new else 0


if __name__ == "__main__":
    sys.exit(main())
