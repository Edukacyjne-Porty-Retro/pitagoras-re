#include "pit/markup.hpp"

#include "pit/archive.hpp"
#include "pit/dump.hpp"
#include "pit/strings.hpp"

#include <algorithm>
#include <array>
#include <map>
#include <set>

namespace pit {

namespace {

const Line blank_line = "---";  // what the loader writes over a line it has consumed
const Line pad_line = " ";      // line appended after a help block

// Picture keywords in the interpreter's order; the two upper-case ones are tested on an
// upper-cased copy of the line.
const std::array<const char*, 29> picture_commands = {
    "\\window", "\\COLOR", "\\TEXTCOLOR", "\\scale", "\\linefn", "\\text", "\\point", "\\dotted",
    "\\solid", "\\draw", "\\axis", "\\segment", "\\squarefn", "\\cos", "\\ctg", "\\ftrln", "\\twofn2",
    "\\tg", "\\sin", "\\powerln", "\\logln", "\\cube", "\\cubeoversqr", "\\poly4", "\\poly6", "\\cls",
    "\\sqrbsqrt", "\\sqroversqr", "\\ellipse"};

const std::set<Line> math_symbols = {
    "\\ldots", "\\cdot", "\\Circle", "\\geq", "\\leq", "\\pi", "\\bigl(", "\\ge", "\\le", "\\infty",
    "\\Delta", "\\delta", "\\quad", "\\cap", "\\rightarrow", "\\leftarrow", "\\gamma", "\\atp", "\\btm",
    "\\alpha", "\\Alpha", "\\int", "\\in", "\\{", "\\}", "\\vec", "\\neq", "\\cup", "\\beta", "\\setminus",
    "\\Omega", "\\Sigma", "\\vln", "\\not", "\\ "};
const std::set<Line> math_structure = {"\\frac", "\\fraq", "\\sqrt", "\\text", "\\bigr", "\\bigl"};

// Lines and math commands that do nothing or wait for M3 (docs/markup.md).
const std::set<Line> inert_picture_lines = {"\\half", "\\full", "\\cont", "\\par", "\\texcolor", "\\frac"};
const std::set<Line> math_pending = {"\\circ", "\\,", "\\cos", "\\sin", "\\.", "\\8"};

const std::set<std::string> known_defects = {
    "missing glossary picture \"trown.bmp\"",
    "missing glossary picture \"twys.bmp\"",
    "link to missing exercise set \"try\"",
    "link to missing exercise set \"sym\"",
    "PIT-P6.RES/LIST.DAT names missing member \"P-OST\"",
    "PIT-P8.RES/LIST.DAT names missing member \"P-ROW\"",
};

bool has(const Line& s, const std::string& key)
{
    return s.find(key) != Line::npos;
}

bool starts(const Line& s, const std::string& key)
{
    return s.compare(0, key.size(), key) == 0;
}

Line from(const Line& s, std::size_t n)
{
    return n < s.size() ? s.substr(n) : Line{};
}

Line nospace(Line s)
{
    s.erase(std::remove(s.begin(), s.end(), ' '), s.end());
    return s;
}

Line upper_ascii(Line s)
{
    for (auto& c : s)
        if (c >= 'a' && c <= 'z')
            c = static_cast<char>(c - 'a' + 'A');
    return s;
}

bool is_letter(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

std::string q(const Line& s)
{
    return dump_quote(ByteView(reinterpret_cast<const std::uint8_t*>(s.data()), s.size()));
}

std::string opt(const std::optional<Line>& s)
{
    return s ? q(*s) : "-";
}

Lines to_lines(const std::vector<Bytes>& recs)
{
    Lines out;
    out.reserve(recs.size());
    for (const auto& r : recs)
        out.emplace_back(r.begin(), r.end());
    return out;
}

std::string int_text(const Line& s)
{
    const auto v = pascal_val(s);
    return v ? std::to_string(*v) : "?";
}

// --- exercise files -----------------------------------------------------------------------------

// The loader's working list: 1-based, consumed lines overwritten with blank_line.
struct WorkList {
    Lines items;

    std::size_t find(const std::string& key, std::size_t window) const
    {
        const std::size_t n = std::min(window, items.size());
        for (std::size_t i = 1; i <= n; ++i)
            if (has(items[i - 1], key))
                return i;
        return 0;
    }
    Line get(std::size_t i) const { return i >= 1 && i <= items.size() ? items[i - 1] : Line{}; }
    void blank(std::size_t i) { items[i - 1] = blank_line; }
    Lines block(std::size_t start, const std::string& end_key) const
    {
        Lines out;
        std::size_t i = start + 1;
        while (i <= items.size() && !has(items[i - 1], end_key)) {
            out.push_back(items[i - 1]);
            ++i;
        }
        if (i > items.size())
            throw FormatError("no " + end_key + " after line " + std::to_string(start));
        return out;
    }
};

Lines help_window_fixup(Lines lines)
{
    const std::size_t n = lines.size();
    for (std::size_t k = 2; k + 1 <= n; ++k) {
        if (has(lines[k - 1], "\\scale") && !has(lines[k], "\\window") && !has(lines[k - 2], "\\window")) {
            bool earlier = false;
            for (std::size_t j = 1; j < k; ++j)
                earlier = earlier || has(lines[j - 1], "\\window");
            if (!earlier)
                lines.insert(lines.begin() + static_cast<std::ptrdiff_t>(k - 1), "\\window 0,0,35,7");
        }
    }
    if (!lines.empty() && has(lines[0], "\\scale") && (lines.size() == 1 || !has(lines[1], "\\window")))
        lines.insert(lines.begin(), "\\window 0,0,45,9");
    return lines;
}

// The loader puts a space after ',' '-' '.' ':' ';' that is followed by anything but a space, in the
// exercise text and the question text (docs/markup.md). The last character is never looked at.
Lines punctuation_spaces(Lines lines)
{
    for (Line& s : lines) {
        for (std::size_t i = 0; i + 1 < s.size(); ++i) {
            const char c = s[i];
            if ((c == ',' || c == '-' || c == '.' || c == ':' || c == ';') && s[i + 1] != ' ') {
                s.insert(s.begin() + static_cast<std::ptrdiff_t>(i + 1), ' ');
                if (s.size() > 255)
                    s.resize(255);
            }
        }
    }
    return lines;
}

Exercise parse_exercise(Lines items)
{
    WorkList L{std::move(items)};
    Exercise ex;
    for (const char* flag : {"\\globalexit", "\\disabled"}) {
        if (const auto i = L.find(flag, L.items.size())) {
            (flag[1] == 'g' ? ex.globalexit : ex.disabled) = true;
            L.items.erase(L.items.begin() + static_cast<std::ptrdiff_t>(i - 1));
        }
    }
    if (const auto i = L.find("\\begin text", L.items.size())) {
        L.blank(i);
        ex.text = punctuation_spaces(L.block(i, "\\end text"));
    }
    if (const auto i = L.find("[TL]", L.items.size())) {
        ex.title = from(L.get(i), 7).substr(0, 70);
        L.blank(i);
    }
    while (true) {
        std::size_t qend = L.find("\\end question", L.items.size());
        if (!qend)
            qend = 1;
        Question q;
        if (const auto i = L.find("[TL]", qend)) {
            q.title = from(L.get(i), 7).substr(0, 75);
            L.blank(i);
        }
        auto i = L.find("\\points", qend);
        if (!i)
            throw FormatError("question without \\points");
        q.points = nospace(from(L.get(i), 7));
        if ((i = L.find("/W/", qend)))
            q.weight = nospace(from(L.get(i), 4));
        i = L.find("\\length", qend);
        if (!i)
            throw FormatError("question without \\length");
        q.length = nospace(from(L.get(i), 7));
        q.evaluate = L.find("\\evaluate", qend) != 0;
        while (true) {
            i = L.find("/C/", qend);
            if (!i)
                throw FormatError("question without /C/");
            q.answers.push_back(nospace(from(L.get(i), 4)));
            L.blank(i);
            if (!L.find("/C/", qend))
                break;
        }
        struct Part {
            const char* begin;
            const char* end;
            std::optional<Lines>* field;
        };
        for (const Part& p : {Part{"\\begin text", "\\end text", &q.text}, Part{"\\begin help", "\\end help", &q.help},
                              Part{"\\begin pictures", "\\end pictures", &q.pictures}}) {
            if ((i = L.find(p.begin, qend))) {
                L.blank(i);
                *p.field = L.block(i, p.end);
            }
        }
        if (q.text)
            q.text = punctuation_spaces(*q.text);
        if (q.help) {
            q.help->push_back(pad_line);
            q.help = help_window_fixup(*q.help);
        }
        ex.questions.push_back(std::move(q));
        L.items.erase(L.items.begin(), L.items.begin() + static_cast<std::ptrdiff_t>(std::min(qend, L.items.size())));
        qend = L.find("\\end question", L.items.size());
        if (!qend)
            qend = 1;
        if (!L.find("\\begin question", qend))
            break;
    }
    return ex;
}

// --- dump ---------------------------------------------------------------------------------------

void out_line(std::string& out, const std::string& s)
{
    out += s;
    out += '\n';
}

void dump_block(std::string& out, const char* name, const std::optional<Lines>& lines, const std::string& indent)
{
    if (!lines)
        return;
    out_line(out, indent + name + " " + std::to_string(lines->size()));
    for (const auto& ln : *lines) {
        const auto c = classify(ln);
        std::string extra;
        if (c.cls == LineClass::Picture) {
            extra = " match=";
            bool first = true;
            for (const auto& k : picture_matches(ln)) {
                extra += (first ? "" : ",") + k.substr(1);
                first = false;
            }
        } else if (c.cls == LineClass::Text || c.cls == LineClass::CrText) {
            Line unknown;
            for (const auto& cmd : math_commands(ln))
                if (!math_known(cmd))
                    unknown += (unknown.empty() ? "" : " ") + cmd;
            if (!unknown.empty())
                extra = " math_unknown=" + q(unknown);
        }
        out_line(out, indent + "  " + class_name(c.cls) + " " + q(ln) + extra);
    }
}

void dump_exf(const Line& path, const Lines& recs, std::string& out)
{
    const ExerciseFile f = parse_exf(recs);
    out_line(out, "exf " + q(path) + " ex=" + (f.ex ? "yes" : "no") + " header=" + q(f.header) + " code=" + q(f.code)
                      + " exercises=" + std::to_string(f.exercises.size())
                      + " discarded=" + std::to_string(f.discarded));
    for (const auto& e : f.errors)
        out_line(out, "  error " + q(e));
    for (std::size_t n = 0; n < f.exercises.size(); ++n) {
        if (!f.exercises[n])
            continue;
        const Exercise& ex = *f.exercises[n];
        out_line(out, "  exercise " + std::to_string(n) + " title=" + opt(ex.title)
                          + " globalexit=" + (ex.globalexit ? "1" : "0") + " disabled=" + (ex.disabled ? "1" : "0")
                          + " questions=" + std::to_string(ex.questions.size()));
        dump_block(out, "text", ex.text, "    ");
        for (std::size_t m = 0; m < ex.questions.size(); ++m) {
            const Question& qq = ex.questions[m];
            out_line(out, "    question " + std::to_string(m) + " title=" + opt(qq.title) + " points=" + q(qq.points)
                              + "=" + int_text(qq.points) + " weight=" + opt(qq.weight) + " length=" + q(qq.length)
                              + "=" + int_text(qq.length) + " evaluate=" + (qq.evaluate ? "1" : "0"));
            for (const auto& a : qq.answers)
                out_line(out, "      answer " + q(a));
            dump_block(out, "text", qq.text, "      ");
            dump_block(out, "help", qq.help, "      ");
            dump_block(out, "pictures", qq.pictures, "      ");
        }
    }
}

struct Member {
    std::string archive;  // relative path of the archive
    Line name;
    ByteView data;
};

struct Folder {
    std::vector<Bytes> files;  // archive contents, kept alive for the views
    std::vector<Member> members;
};

Folder load_members(const std::string& root)
{
    Folder f;
    for (const auto& rel : list_folder(root)) {
        Bytes d = read_file(root + "/" + rel);
        if (archive_magic(ByteView(d.data(), d.size())).empty())
            continue;
        f.files.push_back(std::move(d));
        const Bytes& keep = f.files.back();
        try {
            const Archive a = parse_archive(ByteView(keep.data(), keep.size()));
            for (const auto& e : a.entries)
                f.members.push_back({rel, Line(e.name.begin(), e.name.end()), e.data});
        } catch (const FormatError&) {
            // the format dump reports it
        }
    }
    return f;
}

Lines records(ByteView data, std::uint8_t key)
{
    return to_lines(parse_strings(data, key));
}

} // namespace

// --- public -------------------------------------------------------------------------------------
Lines member_records(const std::string& folder, const std::string& archive, const std::string& member)
{
    const Folder f = load_members(folder);
    for (const auto& m : f.members) {
        if (upper_ascii(m.archive) != upper_ascii(archive) || upper_ascii(m.name) != upper_ascii(member))
            continue;
        const Line up = upper_ascii(m.name);
        const bool exf = up.size() >= 4 && up.compare(up.size() - 4, 4, ".EXF") == 0;
        return records(m.data, exf ? exf_xor_key : 0);
    }
    throw FormatError("no member " + archive + "/" + member);
}


const char* class_name(LineClass c)
{
    switch (c) {
    case LineClass::ExLink: return "exlink";
    case LineClass::Bitmap: return "bitmap";
    case LineClass::Sound: return "sound";
    case LineClass::Color: return "color";
    case LineClass::Page: return "page";
    case LineClass::Lose: return "lose";
    case LineClass::Cr: return "cr";
    case LineClass::Cls: return "cls";
    case LineClass::Inside: return "inside";
    case LineClass::FirstFree: return "firstfree";
    case LineClass::Picture: return "picture";
    case LineClass::CrText: return "crtext";
    case LineClass::Text: return "text";
    }
    return "?";
}

Classified classify(const Line& line)
{
    if (has(line, ".ex"))
        return {LineClass::ExLink, nospace(from(line, 4))};
    for (const char* k : {".bankpic", ".respic", ".controlpic"})
        if (has(line, k))
            return {LineClass::Bitmap, line};
    if (has(line, ".play"))
        return {LineClass::Sound, nospace(from(line, 6))};
    if (has(line, ".") && has(line, "textcolor"))
        return {LineClass::Color, line};
    if (has(line, "[NX]"))
        return {LineClass::Page, {}};
    if (starts(line, "\\")) {
        if (has(line, "\\lose"))
            return {LineClass::Lose, nospace(from(line, 5))};
        if (has(line, "\\cr"))
            return {LineClass::Cr, {}};
        if (has(line, "\\cls"))
            return {LineClass::Cls, {}};
        if (starts(line, "\\inside"))
            return {LineClass::Inside, {}};
        if (starts(line, "\\firstfree"))
            return {LineClass::FirstFree, {}};
        return {LineClass::Picture, line};
    }
    if (has(line, "\\cr"))
        return {LineClass::CrText, line};
    return {LineClass::Text, line};
}

std::vector<std::string> picture_matches(const Line& line)
{
    const Line up = upper_ascii(line);
    std::vector<std::string> out;
    for (const char* k : picture_commands) {
        const std::string key = k;
        const bool upper_matched = key == "\\COLOR" || key == "\\TEXTCOLOR";
        if (has(upper_matched ? up : line, key))
            out.push_back(key);
    }
    return out;
}

std::vector<Line> math_commands(const Line& line)
{
    std::vector<Line> out;
    std::size_t seg = 0;  // index of the current '$'-separated segment
    std::size_t i = 0;
    while (i < line.size()) {
        const char c = line[i];
        if (c == '$') {
            ++seg;
            ++i;
            continue;
        }
        if (seg % 2 == 1 && c == '\\' && i + 1 < line.size() && line[i + 1] != '$') {
            std::size_t j = i + 1;
            if (is_letter(line[j])) {
                while (j < line.size() && is_letter(line[j]))
                    ++j;
            } else {
                ++j;
            }
            out.push_back(line.substr(i, j - i));
            i = j;
            continue;
        }
        ++i;
    }
    return out;
}

bool math_known(const Line& cmd)
{
    return math_structure.count(cmd) || math_symbols.count(cmd) || (cmd == "\\bigl");
}

std::optional<long long> pascal_val(const Line& s)
{
    std::size_t i = 0;
    bool neg = false;
    if (i < s.size() && (s[i] == '+' || s[i] == '-'))
        neg = s[i++] == '-';
    if (i >= s.size())
        return std::nullopt;
    long long v = 0;
    if (s[i] == '$') {
        const std::size_t n = s.size() - i - 1;
        if (n < 1 || n > 8)
            return std::nullopt;
        for (++i; i < s.size(); ++i) {
            const char c = s[i];
            int d;
            if (c >= '0' && c <= '9')
                d = c - '0';
            else if (c >= 'a' && c <= 'f')
                d = c - 'a' + 10;
            else if (c >= 'A' && c <= 'F')
                d = c - 'A' + 10;
            else
                return std::nullopt;
            v = v * 16 + d;
        }
    } else {
        const std::size_t n = s.size() - i;
        if (n > 9)
            return std::nullopt;
        for (; i < s.size(); ++i) {
            if (s[i] < '0' || s[i] > '9')
                return std::nullopt;
            v = v * 10 + (s[i] - '0');
        }
    }
    return neg ? -v : v;
}

ExerciseFile parse_exf(const Lines& recs)
{
    ExerciseFile f;
    std::size_t pos = 0;
    if (recs.empty())
        throw FormatError("empty file");
    if (has(recs[0], "\\ex")) {
        f.ex = true;
        pos = 1;
    }
    if (pos >= recs.size())
        throw FormatError("no header line");
    f.header = recs[pos].substr(0, 5);
    f.code = nospace(from(recs[pos], 5));
    ++pos;
    while (true) {
        Lines items;
        bool done = false;
        while (true) {
            if (pos >= recs.size()) {
                f.errors.push_back("no :E");
                done = true;
                break;
            }
            const Line& r = recs[pos++];
            if (r == ":E") {
                done = true;
                break;
            }
            items.push_back(r);
            if (has(r, "\\end exercise"))
                break;
        }
        if (done) {
            f.discarded = items.size();
            break;
        }
        try {
            f.exercises.emplace_back(parse_exercise(std::move(items)));
        } catch (const FormatError& e) {
            f.errors.push_back("exercise " + std::to_string(f.exercises.size()) + ": " + e.what());
            f.exercises.emplace_back(std::nullopt);
        }
    }
    return f;
}

std::vector<Topic> parse_textbook(const Lines& recs)
{
    std::vector<Topic> topics;
    for (const auto& r : recs) {
        if (r == "/E/")
            break;
        if (has(r, ".topic"))
            topics.emplace_back(from(r, 7), Lines{});
        else if (!topics.empty())
            topics.back().second.push_back(r);
    }
    return topics;
}

std::vector<GlossaryEntry> parse_dict(const Lines& recs)
{
    std::vector<GlossaryEntry> entries;
    std::optional<GlossaryEntry> cur;
    for (const auto& r : recs) {
        if (r == "/E/")
            break;
        if (starts(r, "/def")) {
            cur = GlossaryEntry{from(r, 5), {}, std::nullopt};
        } else if (starts(r, "/pict") && cur) {
            cur->pict = nospace(from(r, 5));
        } else if (starts(r, "/end") && cur) {
            entries.push_back(std::move(*cur));
            cur.reset();
        } else if (cur) {
            cur->lines.push_back(r);
        }
    }
    return entries;
}

std::string markup_dump(const std::string& folder)
{
    std::string out = "pitagoras-markup 1\n";
    const Folder f = load_members(folder);
    for (const auto& m : f.members) {
        const Line up = upper_ascii(m.name);
        const Line path = m.archive + "/" + m.name;
        try {
            if (up.size() >= 4 && up.compare(up.size() - 4, 4, ".EXF") == 0) {
                dump_exf(path, records(m.data, exf_xor_key), out);
            } else if (up == "PODR.DAT") {
                const auto topics = parse_textbook(records(m.data, 0));
                out_line(out, "textbook " + q(path) + " topics=" + std::to_string(topics.size()));
                for (const auto& [name, lines] : topics) {
                    out_line(out, "  topic " + q(name));
                    dump_block(out, "lines", lines, "    ");
                }
            } else if (up == "DICT.DAT") {
                const auto entries = parse_dict(records(m.data, 0));
                out_line(out, "glossary " + q(path) + " entries=" + std::to_string(entries.size()));
                for (const auto& e : entries) {
                    out_line(out, "  def " + q(e.term) + " pict=" + opt(e.pict));
                    dump_block(out, "lines", e.lines, "    ");
                }
            }
        } catch (const FormatError& e) {
            out_line(out, "  error " + q(e.what()));
        }
    }
    return out;
}

int markup_selftest(const std::string& folder, std::string& report)
{
    const Folder f = load_members(folder);
    // Lookup by (archive, upper-case name), in first-seen order like the Python dict.
    std::map<std::pair<std::string, Line>, ByteView> files;
    std::vector<std::pair<std::string, Line>> order;
    std::set<Line> codes;
    for (const auto& m : f.members) {
        const auto key = std::make_pair(m.archive, upper_ascii(m.name));
        if (!files.count(key))
            order.push_back(key);
        files[key] = m.data;
        const Line& up = key.second;
        if (up.size() >= 4 && up.compare(up.size() - 4, 4, ".EXF") == 0) {
            try {
                codes.insert(parse_exf(records(m.data, exf_xor_key)).code);
            } catch (const FormatError&) {
            }
        }
    }
    const auto ends_with = [](const Line& s, const char* suffix) {
        const std::string x = suffix;
        return s.size() >= x.size() && s.compare(s.size() - x.size(), x.size(), x) == 0;
    };

    std::vector<std::string> problems;
    std::vector<std::pair<const char*, std::size_t>> counts = {{"files", 0},  {"lines", 0}, {"inert", 0},
                                                              {"math_pending", 0}, {"sounds", 0},
                                                              {"links", 0}, {"pictures", 0}};
    auto count = [&](const char* k) {
        for (auto& c : counts)
            if (std::string(c.first) == k)
                ++c.second;
    };

    for (const auto& key : order) {
        const auto& [arc, up] = key;
        const ByteView data = files.at(key);
        const bool is_exf = ends_with(up, ".EXF");
        if (!(is_exf || up == "PODR.DAT" || up == "DICT.DAT"))
            continue;
        count("files");
        const std::string where0 = q(arc + "/" + up);
        std::vector<std::pair<std::string, Lines>> blocks;
        try {
            if (is_exf) {
                const ExerciseFile ef = parse_exf(records(data, exf_xor_key));
                if (!ef.errors.empty()) {
                    std::string msg;
                    for (const auto& e : ef.errors)
                        msg += (msg.empty() ? "" : "; ") + e;
                    throw FormatError(msg);
                }
                for (std::size_t n = 0; n < ef.exercises.size(); ++n) {
                    const Exercise& ex = *ef.exercises[n];
                    const std::string en = "exercise " + std::to_string(n);
                    blocks.emplace_back(en + " text", ex.text.value_or(Lines{}));
                    for (std::size_t m = 0; m < ex.questions.size(); ++m) {
                        const Question& qq = ex.questions[m];
                        const std::string qn = en + " question " + std::to_string(m);
                        blocks.emplace_back(qn + " text", qq.text.value_or(Lines{}));
                        blocks.emplace_back(qn + " help", qq.help.value_or(Lines{}));
                        blocks.emplace_back(qn + " pictures", qq.pictures.value_or(Lines{}));
                    }
                }
            } else if (up == "PODR.DAT") {
                for (const auto& [name, lines] : parse_textbook(records(data, 0)))
                    blocks.emplace_back("topic " + q(name), lines);
            } else {
                for (const auto& e : parse_dict(records(data, 0)))
                    blocks.emplace_back("def " + q(e.term), e.lines);
            }
        } catch (const FormatError& e) {
            problems.push_back(where0 + ": " + e.what());
            continue;
        }
        for (const auto& [where, lines] : blocks) {
            for (const auto& ln : lines) {
                count("lines");
                const auto c = classify(ln);
                const std::string tag = where0 + " " + where + ": " + q(ln);
                if (c.cls == LineClass::Picture) {
                    std::size_t j = 1;
                    while (j < ln.size() && is_letter(ln[j]))
                        ++j;
                    if (!picture_matches(ln).empty())
                        count("pictures");
                    else if (inert_picture_lines.count(ln.substr(0, j)))
                        count("inert");
                    else
                        problems.push_back("unknown picture command: " + tag);
                } else if (c.cls == LineClass::Text || c.cls == LineClass::CrText) {
                    if (std::count(ln.begin(), ln.end(), '$') % 2)
                        problems.push_back("unterminated $: " + tag);
                    for (const auto& cmd : math_commands(ln)) {
                        if (math_known(cmd))
                            continue;
                        if (math_pending.count(cmd))
                            count("math_pending");
                        else
                            problems.push_back("unknown math command " + q(cmd) + ": " + tag);
                    }
                } else if (c.cls == LineClass::Sound) {
                    count("sounds");
                    if (!files.count({arc, upper_ascii(c.detail)}))
                        problems.push_back("missing sound " + q(c.detail) + ": " + tag);
                } else if (c.cls == LineClass::ExLink) {
                    count("links");
                    if (!codes.count(c.detail))
                        problems.push_back("link to missing exercise set " + q(c.detail));
                }
            }
        }
        if (up == "DICT.DAT") {
            for (const auto& e : parse_dict(records(data, 0)))
                if (e.pict && !files.count({arc, upper_ascii(*e.pict)}))
                    problems.push_back("missing glossary picture " + q(*e.pict));
        }
    }
    for (const auto& key : order) {
        const auto& [arc, up] = key;
        const ByteView data = files.at(key);
        if (up == "PODR.DAT") {
            std::vector<std::optional<long long>> offs;
            std::size_t p = 0;
            for (const auto& r : records(data, 0)) {
                if (has(r, ".topic"))
                    offs.emplace_back(static_cast<long long>(p));
                p += 1 + r.size();
            }
            const auto g = files.find({arc, "GPOS.DAT"});
            if (g == files.end()) {
                problems.push_back(arc + "/GPOS.DAT missing");
                continue;
            }
            const Lines gl = records(g->second, 0);
            std::vector<std::optional<long long>> gpos;
            for (std::size_t i = 0; i + 1 < gl.size(); ++i)
                gpos.push_back(pascal_val(gl[i]));
            if (gpos != offs)
                problems.push_back(arc + "/GPOS.DAT does not match the .topic offsets in PODR.DAT");
        }
        if (up == "LIST.DAT") {
            const Lines recs = records(data, 0);
            for (std::size_t i = 1; i + 1 < recs.size(); ++i) {
                const auto hash = recs[i].rfind('#');
                const Line target = upper_ascii(hash == Line::npos ? recs[i] : recs[i].substr(hash + 1));
                if (!files.count({arc, target}))
                    problems.push_back(arc + "/LIST.DAT names missing member " + q(target));
            }
        }
    }

    std::vector<std::string> known, fresh;
    for (const auto& p : problems)
        (known_defects.count(p) ? known : fresh).push_back(p);
    const auto pad = [](std::string s) {
        s.resize(std::max<std::size_t>(s.size(), 13), ' ');
        return s;
    };
    for (const auto& [k, v] : counts)
        report += pad(k) + " " + std::to_string(v) + "\n";
    report += pad("known_defects") + " " + std::to_string(known.size()) + " of " + std::to_string(known_defects.size()) + "\n";
    for (const auto& p : known)
        report += "  " + p + "\n";
    report += pad("problems") + " " + std::to_string(fresh.size()) + "\n";
    for (const auto& p : fresh)
        report += "  " + p + "\n";
    return fresh.empty() ? 0 : 1;
}

} // namespace pit
