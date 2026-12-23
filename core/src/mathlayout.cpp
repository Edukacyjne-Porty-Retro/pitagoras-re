// Text line and maths layout, written from the rules in docs/render.md.

#include "pit/mathlayout.hpp"

#include "pit/dump.hpp"

#include <algorithm>
#include <array>
#include <string_view>

namespace pit {

namespace {

using u8 = unsigned char;

std::string sub(std::string_view from, std::size_t pos, std::size_t len = std::string::npos)
{
    if (pos >= from.size()) return {};
    return std::string(from.substr(pos, len));
}

void replace_all(std::string& s, std::string_view name, std::string_view with)
{
    if (name.empty()) return;
    for (std::size_t p; (p = s.find(name)) != std::string::npos;) s.replace(p, name.size(), with);
}

void erase_all(std::string& s, char c) { std::erase(s, c); }

// Inserts a '|' after the first character of every occurrence of a two-byte pair.
void split_pairs(std::string& s, std::string_view pair)
{
    for (std::size_t p; (p = s.find(pair)) != std::string::npos;) s.insert(p + 1, 1, '|');
}

// The substitution table (docs/render.md, preparation step 5), in table order.
struct Sub {
    std::string_view name, with;
};
const std::array<Sub, 40>& table()
{
    static const std::array<Sub, 40> t{{
        {"\\ldots", "..."},       {"\\cdot", "|\xb7|"},      {"\\Circle", "|\xb0|"},
        {"\\geq", "|\xb5|"},      {"\\leq", "|\xa4|"},       {"\\pi", "\xeb"},
        {"U", "\xc8"},            {"\\bigl(", "\xfa"},       {"\\ge", "|\xb5|"},
        {"\\le", "|\xa4|"},       {"\\infty", "|\xa5|"},     {"\\Delta", "\xd2"},
        {"\\delta", "\xd2"},      {"\\quad", "     "},       {"\\cap", "\xf7"},
        {"\\rightarrow", "\xae"}, {"\\leftarrow", "\xac"},   {"\\gamma", "\xf9"},
        {"\\atp", "\\\x91"},      {"\\btm", "\\\x92"},       {"\\alpha", "\xdd"},
        {"\\Alpha", "\xdd"},      {"\\int", "\xc1"},         {"\\in", "\xce"},
        {"\\{", "\xd7"},          {"\\}", "\xd8"},           {"\xde", "|"},
        {"\\vec", "\\V"},         {"\\neq", "|\xf4|"},       {"\\cup", "U|"},
        {"\\alpha", "\xc5"},      {"\\Alpha", "\xc5"},       {"\\beta", "\xcc"},
        {"\\setminus", "\xf1"},   {"\\Omega", "\xf0"},       {"\\Sigma", "\xef"},
        {"\\vln", "\xe3"},        {"\\not", ",|nie jest"},   {"\\ ", "|"},
        {"f'", "f '"},
    }};
    return t;
}

// Characters after which a '|' goes before '\' or '}' (preparation step 6).
bool spaced_before(u8 c)
{
    if (c >= '(' && c <= '9') return true;
    switch (c) {
    case '<': case '=': case '>': case 'A': case 'B': case 'C': case 'M': case 'N': case 'T':
    case 'X': case 'Y': case 'Z': case 'm': case '{':
    case 0xa4: case 0xa5: case 0xb5: case 0xc6: case 0xc8: case 0xeb:
        return true;
    default:
        return false;
    }
}

// Operators that get a '|' on both sides (step 9).
bool operator_char(u8 c)
{
    switch (c) {
    case '*': case '+': case '-': case '/': case '<': case '=': case '>': case 0xa4: case 0xb5:
        return true;
    default:
        return false;
    }
}

bool symbol_code(u8 c)
{
    switch (c) {
    case 0xa4: case 0xa5: case 0xac: case 0xae: case 0xb5: case 0xc5: case 0xc6: case 0xc8:
    case 0xcc: case 0xce: case 0xd2: case 0xd7: case 0xd8: case 0xdd: case 0xeb: case 0xef:
    case 0xf0: case 0xf4: case 0xf7: case 0xf9:
        return true;
    default:
        return false;
    }
}

u8 symbol_glyph(u8 c)
{
    switch (c) {
    case 0xf0: return 'W';
    case 0xef: return 'S';
    case 0xf4: return 0xb9;
    case 0xf7: return 0xc7;
    case 0xb5: return 0xb3;
    case 0xa4: return 0xa3;
    case 0xcc: return 'b';
    case 0xc5: case 0xdd: return 'a';
    case 0xd7: return '{';
    case 0xd8: return '}';
    case 0xd2: return 'D';
    case 0xeb: return 'p';
    case 0xf9: return 'g';
    default: return c;
    }
}

u8 at(const std::string& s, std::size_t i) { return i < s.size() ? static_cast<u8>(s[i]) : 0; }

// Index of the '}' closing a group whose content starts at `from` (brace depth 0 there).
std::size_t group_end(const std::string& s, std::size_t from)
{
    int depth = 0;
    std::size_t k = from;
    for (; k < s.size(); ++k) {
        const u8 c = at(s, k);
        if (c == '}' && depth == 0) break;
        if (c == '{') ++depth;
        if (c == '}') --depth;
    }
    return k;
}

struct Fonts {
    FontId base, small;
};

class Layout {
public:
    Layout(const FontMetrics& m, Rgb color, MathEditor* editor = nullptr)
        : m_(m), color_(color), editor_(editor) {}

    MathBox box(std::string s, Fonts f, int x0, int y, std::vector<DrawOp>* ops) const;

private:
    void text(std::vector<DrawOp>* ops, FontId f, int x, int y, std::string t) const
    {
        if (!ops) return;
        DrawOp op;
        op.kind = DrawOp::Kind::Text;
        op.font = f;
        op.text = std::move(t);
        op.points = {x, y};
        op.color = color_;
        ops->push_back(std::move(op));
    }
    void line(std::vector<DrawOp>* ops, std::vector<int> pts) const
    {
        if (!ops) return;
        DrawOp op;
        op.kind = DrawOp::Kind::Polyline;
        op.points = std::move(pts);
        op.color = color_;
        ops->push_back(std::move(op));
    }
    void rect(std::vector<DrawOp>* ops, int l, int t, int r, int b) const
    {
        if (!ops) return;
        DrawOp op;
        op.kind = DrawOp::Kind::Rect;
        op.points = {l, t, r, b};
        op.color = color_;
        ops->push_back(std::move(op));
    }
    int width(FontId f, std::string_view t) const
    {
        int w = 0;
        for (const char c : t) w += m_.width(f, static_cast<u8>(c));
        return w;
    }

    // Box rewrites before the characters are read (docs/render.md#boxes).
    static void rewrite(std::string& s)
    {
        for (std::size_t p; (p = s.find("\\bigr)")) != std::string::npos;) {
            s.replace(p, 6, "\xfb");
            if (p > 0 && s[p - 1] == '|') s.erase(p - 1, 1);
        }
        for (std::size_t p; (p = s.find("\\text")) != std::string::npos;) {
            s.erase(p, 6);  // the command and its '{'
            const std::size_t k = group_end(s, p);
            if (k < s.size()) s.erase(k, 1);
        }
        replace_all(s, "\\frac", "\\F");
        replace_all(s, "\\fraq", "\\T");
        replace_all(s, "\\sqrt", "   \\S");
        if (s.find("\\\x91") != std::string::npos)
            for (std::size_t p; (p = s.find("||")) != std::string::npos;) s.erase(p, 1);
        if (!s.empty() && (s.back() == '(' || s.back() == '^' || s.back() == '}')) s += ' ';
    }

    // Position of the cancelled character for \atp and \btm: x' of docs/render.md.
    static int cancel_x(const std::string& s, std::size_t i, int x)
    {
        std::size_t j = i;
        do {
            do {
                if (j == 0) break;
                --j;
            } while (s[j] == ' ');
        } while (j > 0 && s[j] == '|');
        return x - 5 * static_cast<int>(i - j + 1) + 4;
    }

    static std::string cancel_digits(const std::string& s, std::size_t& i, bool skip_space)
    {
        std::size_t k = s.find('{', i);
        if (k == std::string::npos) k = s.size();
        std::size_t p = k + 1;
        if (at(s, p) == '|' || (skip_space && at(s, p) == ' ')) ++p;
        std::string n;
        for (; p < s.size() && at(s, p) != '|' && at(s, p) != '}'; ++p) n += s[p];
        i = p + 1;
        if (at(s, i) == '}') ++i;
        return n;
    }

    void bitmap(std::vector<DrawOp>* ops, int x, int y, std::string name) const
    {
        if (!ops) return;
        DrawOp op;
        op.kind = DrawOp::Kind::Bitmap;
        op.text = std::move(name);
        op.points = {x, y};
        ops->push_back(std::move(op));
    }

    const FontMetrics& m_;
    Rgb color_;
    MathEditor* editor_;
};

MathBox Layout::box(std::string s, Fonts f, int x0, int y, std::vector<DrawOp>* ops) const
{
    rewrite(s);
    const int hb = m_.height(f.base);
    int up = 0, height = hb, x = x0, last_t = 0, sym_raise = 0;
    bool first_group_sup = true, sup = false, subs = false;

    std::size_t i = 0;
    while (i < s.size()) {
        const u8 c = at(s, i), n = at(s, i + 1);
        if (c == '\\' && (n == 'F' || n == 'T')) {  // fraction
            const bool bar = n == 'F';
            const std::size_t ka = group_end(s, i + 3);
            const std::size_t kb = group_end(s, ka + 2);
            std::string a = sub(s, i + 3, ka - std::min(ka, i + 3));
            std::string b = sub(s, ka + 2, kb - std::min(kb, ka + 2));
            if (a.empty()) a = "|";
            if (b.empty()) b = "|";
            const MathBox ba = box(a, f, 0, 0, nullptr), bb = box(b, f, 0, 0, nullptr);
            const int t = ba.height + bb.height - hb + 5;
            if (last_t < t) {
                height += t;
                if (ba.height != 3) up += ba.height - 3;
            }
            last_t = t;
            int wide = std::max(ba.width, bb.width);
            const int xa = x + (wide - ba.width) / 2, xb = x + (wide - bb.width) / 2;
            if (ops) {
                if (a.size() > 1 && a[0] == '|' && at(a, 1) == 0xeb) a.erase(0, 1);
                if (b.size() > 1 && b[0] == '|' && at(b, 1) == 0xeb) b.erase(0, 1);
                box(a, f, xa, y + 6 + ba.up - ba.height, ops);
                box(b, f, xb, y + 8 + bb.up, ops);
            }
            if (bar) {
                if (wide < 5) wide += 3;
                line(ops, {x, y + 8, x + wide - 2, y + 8});
            }
            x += wide;
            i = kb + 1;
            continue;
        }
        if (c == '^' || c == 0xc7) {  // exponent or index
            const bool is_sup = c == '^';
            ++i;
            height = std::max(height, is_sup ? 20 : 26);
            if (at(s, i) != '{') {
                height = std::max(height, 20);
                up = std::max(up, 7);
                (is_sup ? sup : subs) = true;
                continue;
            }
            const std::size_t k = group_end(s, i + 1);
            std::string g = sub(s, i + 1, k - std::min(k, i + 1));
            height = std::max(height, 15);
            up = std::max(up, 7);
            const Fonts gf{f.small, f.small};
            if (is_sup) {
                x += 5;
                const MathBox bg = box(g, gf, 0, 0, nullptr);
                box(g, gf, x, y - sym_raise + 12 - (bg.height - bg.up), ops);
                if (up < bg.up) up = bg.up;
                else if (first_group_sup) up += bg.up;
                first_group_sup = false;
                height = std::max(height, bg.height + 3);
                x += bg.width;
            } else {
                // The original keeps the last character of the box's string with the index.
                if (!s.empty()) g += s.back();
                erase_all(g, '|');
                x += 2;
                const MathBox bg = box(g, gf, x, y - sym_raise + 5, ops);
                up = std::max(up, bg.up);
                height = std::max(height, bg.height + 3);
                x += bg.width;
            }
            i = k + 1;
            continue;
        }
        if (c == '\\' && (n == 0x91 || n == 0x92)) {  // cancel marks
            const int xc = cancel_x(s, i, x);
            if (n == 0x91) {
                int e = 0;
                if (i >= 2 && s[i - 2] == '}') {
                    std::size_t k = i - 2;
                    int depth = 0;
                    while (k > 0) {
                        --k;
                        if (s[k] == '}') ++depth;
                        else if (s[k] == '{') {
                            if (depth == 0) break;
                            --depth;
                        }
                    }
                    const bool root = (k >= 2 && s[k - 1] == 'S' && s[k - 2] == '\\') ||
                                      (k >= 3 && s[k - 3] == 'S' && s[k - 2] == '_' &&
                                       s[k - 1] >= '0' && s[k - 1] <= '9');
                    if (root) e = 12;
                }
                text(ops, FontId::Symbol, xc, y - 19 - e, "\xaf");
                const std::string d = cancel_digits(s, i, true);
                text(ops, f.base, xc, y - 29 - e, d);
            } else {
                text(ops, FontId::Symbol, xc, y + 15, "\xad");
                const std::string d = cancel_digits(s, i, false);
                text(ops, f.base, xc, y + 29, d);
                height = std::max(height, 50);
            }
            continue;
        }
        if (c == '\\' && n == 'V') {  // vector
            const int xs = x;
            height = std::max(height, 25);
            up = std::max(up, 6);
            std::size_t k = i + 3;
            std::string g;
            for (; k < s.size() && s[k] != '}'; ++k) {
                x += m_.width(f.base, at(s, k));
                g += s[k];
            }
            line(ops, {xs, y - 2, x, y - 2, x - 3, y - 5});
            line(ops, {x, y - 2, x - 4, y + 1});
            erase_all(g, '|');
            text(ops, f.base, xs, y, g);
            i = k + 1;
            continue;
        }
        if (c == '\\' && n == 'S') {  // root
            std::string index = "2";
            if (at(s, i + 2) == '_') {
                index = std::string(1, s[i + 3]);
                i += 2;
            }
            i += 2;
            const std::size_t k = group_end(s, i + 1);
            std::string g = sub(s, i + 1, k - std::min(k, i + 1));
            if (g.empty()) g = "|";
            const MathBox bg = box(g, f, 0, 0, nullptr);
            const int top = y - bg.up, foot = y + bg.height - bg.up;
            line(ops, {x - 12, foot - 8, x - 8, foot - 8, x - 5, foot - 1, x - 2, top,
                       x + bg.width + 2, top, x + bg.width + 2, top + 4});
            if (index != "2") text(ops, f.small, x - 12, foot - 20, index);  // where the tick starts (Math_Box 1078:0fb8) [obs: work/m6s/root.png]
            box(g, f, x, y, ops);
            if (height < bg.height + 2) {
                height = bg.height + 2;
                up = bg.up + 2;
            }
            x += bg.width + 6;
            i = k + 1;
            continue;
        }

        // A plain character, or one of the special characters drawn by hand.
        FontId font = f.base;
        int r = 0;
        if (sup) {
            font = f.small;
            r = m_.height(f.small) / 2 - 3;
            sup = false;
        }
        if (subs) {
            font = f.small;
            r = -(m_.height(f.small) / 2) - 2;
            subs = false;
        }
        // Only drawing turns '|' into a space; measuring advances by the width of '|' itself
        // [code 1078:2ee6, 1078:2efe, 1078:36dd].
        u8 ch = c == '|' && ops ? ' ' : c;
        const bool slot = c == '|' && ops;
        if (editor_ && ops) {  // the answer field's letters [code 1078:2fd6-3043]
            switch (ch) {
            case 'A': ch = 'a'; break;
            case 'B': ch = 'b'; break;
            case 'C': ch = 'c'; break;
            case 'D': ch = 'd'; break;
            case 'X': ch = 'x'; break;
            case 'Y': ch = 'y'; break;
            case 'Z': ch = 'z'; break;
            default: break;
            }
        }
        sym_raise = 0;
        if (symbol_code(ch)) {
            font = FontId::Symbol;
            sym_raise = 2;
            ch = symbol_glyph(ch);
        }
        if (ch == 0xf2) ch = ' ';
        if (ch == 0xf1) ch = '\\';
        const int yr = y - r;
        if (ch == 0xfa) {
            font = FontId::Symbol;
            text(ops, font, x, yr - 7, "\xe6");
            text(ops, font, x, yr + 6, "\xe8");
            // The code raises H to 25 and U to 12 here, but the original's lines come out without
            // it, as without the bracket (render.md, `\bigl(`).
        } else if (ch == 0xc1) {
            font = FontId::Symbol;
            text(ops, font, x + 3, yr - 7, "\xf3");
            text(ops, font, x - 2, yr + 6, "\xf5");
            height = std::max(height, 35);
            up = std::max(up, 18);
        } else if (ch == 0xfb) {
            font = FontId::Symbol;
            text(ops, font, x, yr - 7, "\xf6");
            text(ops, font, x, yr + 6, "\xf8");
            x += 2;  // no change to H or U either, as `\bigl(`
        } else if (ch == 0xe3) {
            line(ops, {x + 3, yr, x + 3, yr + 18});
        } else if ((ch == 0xb7 || ch == '*') && n == '|') {
            rect(ops, x, yr + 7, x + 2, yr + 9);
        } else if (editor_ && ops && (ch == 'T' || ch == 'N')) {
            bitmap(ops, x, yr, ch == 'T' ? "YES_B" : "NO_B");
            x += 35;
        } else {
            if (ch == 0x96) ch = '|';
            text(ops, font, x, yr - sym_raise, std::string(1, static_cast<char>(ch)));
        }
        if (editor_ && ops && (ch != ' ' || slot))
            editor_->stops.push_back({x + 3, yr + m_.height(font) - 2});
        x += m_.width(font, ch);
        ++i;
    }
    return {x - x0, height, up};
}

}  // namespace

int FixedMetrics::height(FontId f) const
{
    switch (f) {
    case FontId::Base: return 16;
    case FontId::Small: return 14;
    case FontId::Symbol: return 19;
    }
    return 16;
}

int FixedMetrics::width(FontId f, unsigned char) const
{
    switch (f) {
    case FontId::Base: return 6;
    case FontId::Small: return 5;
    case FontId::Symbol: return 7;
    }
    return 6;
}

std::string math_prepare(const std::string& segment, bool with_table)
{
    std::string s = segment;
    // 1. spaces inside \text{...}
    for (std::size_t p = 0; (p = s.find("xt{", p)) != std::string::npos; ++p) {
        std::size_t j = p + 3;
        do {
            if (j < s.size() && s[j] == ' ') s[j] = '\xf2';
            ++j;
        } while (j < s.size() && s[j] != '}');
    }
    // 2. subscripts
    for (std::size_t i = 0; i < s.size(); ++i)
        if (s[i] == '_' && !(i >= 2 && s[i - 2] == 'r' && s[i - 1] == 't')) s[i] = '\xc7';
    // 3.-4. spacers, then spaces and bars go
    for (std::size_t p; (p = s.find("\\ ")) != std::string::npos;) s[p] = '\xde';
    erase_all(s, ' ');
    erase_all(s, '|');
    // 5. substitution table
    if (with_table)
        for (const Sub& e : table()) replace_all(s, e.name, e.with);
    // 6. bar before '\' and '}' after some characters
    for (std::size_t i = 1; i < s.size(); ++i)
        if ((s[i] == '\\' || s[i] == '}') && spaced_before(at(s, i - 1))) s.insert(i, 1, '|');
    // 7.-8.
    s = "|" + s + "|";
    split_pairs(s, "{}");
    split_pairs(s, "}}");
    // 9. operators
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (operator_char(at(s, i))) {
            s.insert(i, 1, '|');
            s.insert(i + 2, 1, '|');
            i += 2;
        }
    }
    // 10.
    split_pairs(s, "{\\");
    split_pairs(s, "}\\");
    return s;
}

MathBox layout_math(const std::string& segment, int x, int y, const FontMetrics& m, Rgb color,
                    std::vector<DrawOp>* ops, bool small_scripts, MathEditor* editor)
{
    const std::string s = math_prepare(segment);
    const FontId script = small_scripts ? FontId::Small : FontId::Base;
    if (editor && ops) editor->stops.clear();
    MathBox b = Layout(m, color, editor).box(s, {FontId::Base, script}, x, y, ops);
    if (s.find("\\\x91") != std::string::npos) {
        b.height += 25;
        b.up += 25;
    }
    return b;
}

namespace {

bool word_char(u8 c)
{
    return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '}';
}

// Walks a text line: plain characters and $...$ segments. After a segment the next character is
// always plain, as in the original. An unterminated '$' is drawn as text (the original stops).
template <class Plain, class Math>
void walk(const std::string& s, Plain plain, Math math)
{
    std::size_t i = 0;
    while (i < s.size()) {
        if (s[i] == '$') {
            const std::size_t j = s.find('$', i + 1);
            if (j != std::string::npos) {
                math(s.substr(i + 1, j - i - 1));
                i = j + 1;
                if (i < s.size()) plain(at(s, i++));
                continue;
            }
        }
        plain(at(s, i++));
    }
}

}  // namespace

int layout_text_line(const std::string& line, int x, int y, const FontMetrics& m, Rgb color,
                     std::vector<DrawOp>* ops)
{
    std::string s = line;
    for (std::size_t i = 0; i < s.size(); ++i)
        if (s[i] == '_' && (i == 0 || !word_char(at(s, i - 1)))) s[i] = ' ';

    int up = 3, height = m.height(FontId::Base) + 4;
    walk(s, [](u8) {}, [&](const std::string& seg) {
        const MathBox b = layout_math(seg, 0, 0, m, color, nullptr);
        up = std::max(up, b.up);
        height = std::max(height, b.height);
    });
    if (!ops) return height;
    if (s.find("\\cr") != std::string::npos) s = " ";

    const int yd = y + up;
    int cx = x;
    walk(s,
         [&](u8 c) {
             DrawOp op;
             op.kind = DrawOp::Kind::Text;
             op.font = FontId::Base;
             op.text = std::string(1, static_cast<char>(c));
             op.points = {cx, yd};
             op.color = color;
             ops->push_back(std::move(op));
             cx += m.width(FontId::Base, c);
         },
         [&](const std::string& seg) { cx += layout_math(seg, cx, yd, m, color, ops).width; });
    return height;
}

std::string describe(const DrawOp& op)
{
    std::string out;
    const auto num = [&](int v) {
        if (!out.empty() && out.back() != ' ') out += ',';
        out += std::to_string(v);
    };
    switch (op.kind) {
    case DrawOp::Kind::Text: {
        out = op.font == FontId::Base ? "text base " : op.font == FontId::Small ? "text small "
                                                                                 : "text symbol ";
        for (const int v : op.points) num(v);
        const auto* p = reinterpret_cast<const std::uint8_t*>(op.text.data());
        out += ' ' + dump_quote(ByteView(p, op.text.size()));
        break;
    }
    case DrawOp::Kind::Polyline:
        out = "line ";
        for (const int v : op.points) num(v);
        break;
    case DrawOp::Kind::Rect:
        out = "rect ";
        for (const int v : op.points) num(v);
        break;
    case DrawOp::Kind::Ellipse:
        out = op.filled ? "ellipse filled " : "ellipse ";
        for (const int v : op.points) num(v);
        break;
    case DrawOp::Kind::Hatch:
        out = "hatch ";
        for (const int v : op.points) num(v);
        break;
    case DrawOp::Kind::Pixel:
        out = "pixel ";
        for (const int v : op.points) num(v);
        break;
    case DrawOp::Kind::Clip:
        out = op.points.empty() ? "clip none" : "clip ";
        for (const int v : op.points) num(v);
        break;
    case DrawOp::Kind::Bitmap:
        out = "bitmap ";
        for (const int v : op.points) num(v);
        out += " " + op.text;
        break;
    }
    if (op.dotted) out.replace(0, 4, "dots");
    if (op.kind != DrawOp::Kind::Clip && op.kind != DrawOp::Kind::Text &&
        op.kind != DrawOp::Kind::Bitmap &&
        !(op.color == Rgb{})) {
        out += " #" + std::to_string(op.color.r) + "," + std::to_string(op.color.g) + "," +
               std::to_string(op.color.b);
    }
    return out;
}

}  // namespace pit
