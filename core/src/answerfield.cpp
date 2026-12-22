// The answer field (formula editor), written from the rules in docs/answers.md#the-answer-field.

#include "pit/answerfield.hpp"

#include <algorithm>
#include <cstdlib>

namespace pit {

namespace {

using u8 = unsigned char;

u8 at(const std::string& s, std::ptrdiff_t i)
{
    return i >= 0 && static_cast<std::size_t>(i) < s.size() ? static_cast<u8>(s[static_cast<std::size_t>(i)]) : 0;
}

// Characters that are cursor positions in the stored text [set 1070:487b].
bool glyph(u8 c)
{
    if (c >= '(' && c <= '9') return true;
    switch (c) {
    case ' ': case '<': case '=': case '>': case 'A': case 'B': case 'C': case 'M': case 'N':
    case 'T': case 'X': case 'Y': case 'Z': case 'm': case '|':
    case 0xa4: case 0xa5: case 0xb5: case 0xc6: case 0xc8: case 0xeb:
        return true;
    default:
        return false;
    }
}

// Keys the field takes [set 1070:489d].
bool accepted(u8 c)
{
    if (c >= '(' && c <= '9') return true;
    switch (c) {
    case '<': case '=': case '>': case '^': case 0xa4: case 0xb5:
        return true;
    default:
        break;
    }
    const u8 u = (c >= 'a' && c <= 'z') ? static_cast<u8>(c - 32) : c;
    switch (u) {
    case 'A': case 'B': case 'C': case 'D': case 'G': case 'I': case 'M': case 'N': case 'O':
    case 'P': case 'T': case 'U': case 'X': case 'Y': case 'Z':
        return true;
    default:
        return false;
    }
}

// ')' digits and letters: what can carry an exponent.
bool operand(u8 c)
{
    return c == ')' || (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

// * + - / < = > and the codes for <= and >=.
bool op(u8 c)
{
    switch (c) {
    case '*': case '+': case '-': case '/': case '<': case '=': case '>': case 0xa4: case 0xb5:
        return true;
    default:
        return false;
    }
}

bool brace_or_slot(u8 c) { return c >= '{' && c <= '}'; }

// What a key stores [code 1070:48bf-48cb].
u8 stored(u8 c)
{
    const u8 u = (c >= 'a' && c <= 'z') ? static_cast<u8>(c - 32) : c;
    switch (u) {
    case 'M': return 'm';
    case 'I': return 0xa5;  // infinity
    case 'U': return 0xc8;  // union
    case 'P': return 0xeb;  // pi
    case 'G': return 0xb5;  // >=
    case 'D': return 0xa4;  // <=
    case 'O': return 0xc6;  // empty set
    default: return u;
    }
}

// Keys after which the cursor moves two more stops: the operators that get a slot on each side.
bool spaced_key(u8 c)
{
    switch (c) {
    case '*': case '+': case '-': case '<': case '=': case '>': case 'D': case 'G': case 'd':
    case 'g':
        return true;
    default:
        return false;
    }
}

// A T or N anywhere makes the text |T| or |N|. The original scans from the end over a buffer that
// still holds the old bytes past the new, shorter text; this keeps that.
std::string yes_no(const std::string& old)
{
    std::string cur = old;
    const auto byte = [&](std::size_t idx) { return idx <= cur.size() ? cur[idx - 1] : old[idx - 1]; };
    for (std::size_t idx = old.size(); idx >= 1; --idx) {
        if (byte(idx) == 'T') cur = "|T|";
        if (byte(idx) == 'N') cur = "|N|";
    }
    return cur;
}

int count_glyphs(const std::string& s, std::ptrdiff_t first, std::ptrdiff_t last)
{
    int n = 0;
    for (std::ptrdiff_t k = first; k <= last; ++k)
        if (glyph(at(s, k))) ++n;
    return n;
}

void erase(std::string& s, std::ptrdiff_t pos, std::ptrdiff_t count)
{
    if (pos < 0 || count <= 0 || static_cast<std::size_t>(pos) >= s.size()) return;
    s.erase(static_cast<std::size_t>(pos), static_cast<std::size_t>(count));
}

void insert(std::string& s, std::ptrdiff_t pos, const std::string& what)
{
    pos = std::clamp<std::ptrdiff_t>(pos, 0, static_cast<std::ptrdiff_t>(s.size()));
    s.insert(static_cast<std::size_t>(pos), what);
}

std::size_t count_of(const std::string& s, const std::string& what)
{
    std::size_t n = 0;
    for (std::size_t p = 0; (p = s.find(what, p)) != std::string::npos; p += what.size()) ++n;
    return n;
}

}  // namespace

std::string answer_field_normalize(const std::string& text) { return yes_no(math_prepare(text, false)); }

AnswerField::AnswerField(const FontMetrics& metrics, int width, int height)
    : m_(metrics), width_(width), height_(height)
{
    repaint();
}

void AnswerField::set(std::string text, int cursor)
{
    text_ = std::move(text);
    cursor_ = cursor;
    repaint();
}

std::size_t AnswerField::cursorGlyph() const
{
    int n = 0;
    for (std::size_t k = 0; k < text_.size(); ++k) {
        if (!glyph(static_cast<u8>(text_[k]))) continue;
        if (n == cursor_) return k;
        ++n;
    }
    return std::string::npos;  // past the stored text [unconfirmed: the original reads on]
}

bool AnswerField::fits(const std::string& s) const
{
    // The size test after a key [code 1070:5f8c-6010]: U above the cell top at 100, H, W.
    const MathBox b = layout_math(s, kLeft, kTop, m_, {}, nullptr);
    return !(b.up > 50 || b.width > width_ - 20 || b.height > height_ - 50 ||
             kTop - b.up + b.height > height_);
}

void AnswerField::repaint()
{
    text_ = answer_field_normalize(text_);
    std::vector<DrawOp> ops;
    MathEditor editor;
    layout_math(text_, kLeft, kTop, m_, {}, &ops, true, &editor);
    stops_ = std::move(editor.stops);
    if (cursor_ >= static_cast<int>(stops_.size())) cursor_ = static_cast<int>(stops_.size()) - 1;
}

std::vector<DrawOp> AnswerField::draw() const
{
    std::vector<DrawOp> ops;
    MathEditor editor;
    layout_math(text_, kLeft, kTop, m_, {}, &ops, true, &editor);
    return ops;
}

const CursorStop* AnswerField::cursorStop() const
{
    if (cursor_ < 0 || cursor_ >= static_cast<int>(stops_.size())) return nullptr;
    return &stops_[static_cast<std::size_t>(cursor_)];
}

bool AnswerField::key(unsigned char c)
{
    if (!accepted(c)) return true;
    const std::size_t g = cursorGlyph();
    if (g == std::string::npos) return true;
    const auto i = static_cast<std::ptrdiff_t>(g);
    const std::string before = text_;
    const u8 here = at(text_, i), prev = at(text_, i - 1), prev2 = at(text_, i - 2);

    if (c == '^') {
        // An exponent takes the operand the cursor stands on, if an operand comes before it.
        if (!operand(here) || !operand(prev) || prev2 == '^') return true;
        insert(text_, i, "^");
        insert(text_, i + 3, "|");
    } else {
        insert(text_, i + 1, std::string(1, static_cast<char>(stored(c))));
        if (c == '/') ++cursor_;
        ++cursor_;
    }
    if (spaced_key(c)) cursor_ += 2;
    text_ = yes_no(text_);
    bool ok = true;
    if (!fits(text_)) {
        text_ = before;  // the cursor is not put back [code 1070:6010]
        ok = false;
    }
    repaint();
    return ok;
}

void AnswerField::del()
{
    const std::size_t g = cursorGlyph();
    if (g == std::string::npos) return;
    const auto i = static_cast<std::ptrdiff_t>(g);
    if (at(text_, i + 1) == '/') erase(text_, i + 1, 1);
    const u8 here = at(text_, i), prev = at(text_, i - 1);
    if (operand(here) && prev == '^') {
        erase(text_, i - 1, 2);
    } else if (op(here)) {
        erase(text_, i, 1);
        --cursor_;
        insert(text_, i, "|");
    } else if (here == '|' && op(prev)) {
        erase(text_, i - 1, 2);
        cursor_ -= 2;
    } else if (!brace_or_slot(here)) {
        erase(text_, i, 1);
    }
    repaint();
}

void AnswerField::backspace()
{
    if (cursor_ == 0) return;
    const std::size_t g = cursorGlyph();
    if (g == std::string::npos) return;
    const auto i = static_cast<std::ptrdiff_t>(g);
    const u8 p1 = at(text_, i - 1), p2 = at(text_, i - 2), p3 = at(text_, i - 3);

    // The opening brace matching the '}' at `close`, looking back from close - 1.
    const auto opening = [&](std::ptrdiff_t close) {
        int depth = 0;
        std::ptrdiff_t k = close - 1;
        for (;;) {
            const u8 c = at(text_, k);
            if (c == '}') ++depth;
            if (c == '{' && depth != 0) --depth;
            --k;
            if ((at(text_, k) == '{' && depth == 0) || k <= 0) break;
        }
        return k;
    };

    if (p1 == '}') {  // right after a fraction: the whole fraction goes
        const std::ptrdiff_t o1 = opening(i - 1);
        if (at(text_, o1 - 1) == '}') {
            const std::ptrdiff_t o2 = opening(o1 - 1);
            if (at(text_, o2 - 1) == 'c' && at(text_, o2 - 2) == 'a') {
                cursor_ = count_glyphs(text_, 0, o2 - 6) - 1;
                erase(text_, o2 - 5, i - (o2 - 5));
                repaint();
                return;
            }
        }
    }
    if (p1 == '{' && p2 == 't' && p3 == 'r') {  // first in a root: the whole root goes
        std::ptrdiff_t k = i;
        int depth = 0;
        do {
            if (at(text_, k) == '{') ++depth;
            if (at(text_, k) == '}' && depth != 0) --depth;
            ++k;
        } while ((at(text_, k) != '}' || depth != 0) && k < static_cast<std::ptrdiff_t>(text_.size()) - 1);
        cursor_ = count_glyphs(text_, 0, i - 7) - 1;
        erase(text_, i - 6, k - (i - 6) + 1);
    } else if (operand(p1) && p2 == '^') {
        erase(text_, i - 2, 2);
    } else if (op(p1)) {
        erase(text_, i - 1, 1);
        cursor_ -= 2;
        insert(text_, i - 1, "|");
    } else if (p1 == '|' && op(p2)) {
        erase(text_, i - 2, 2);
        cursor_ -= 3;
    } else if (!brace_or_slot(p1)) {
        erase(text_, i - 1, 1);
        --cursor_;
    }
    repaint();
}

void AnswerField::left()
{
    if (cursor_ <= 0 || cursor_ >= static_cast<int>(stops_.size())) return;
    const CursorStop c = stops_[static_cast<std::size_t>(cursor_)];
    int best = 1000, pick = -1;
    for (std::size_t k = 0; k < stops_.size(); ++k) {
        const CursorStop s = stops_[k];
        if (s.x < c.x && c.y - 7 < s.y && s.y < c.y + 7 && c.x - s.x < best) {
            best = c.x - s.x;
            pick = static_cast<int>(k);
        }
    }
    if (pick >= 0) cursor_ = pick;
}

void AnswerField::right()
{
    if (cursor_ < 0 || cursor_ >= static_cast<int>(stops_.size()) - 1) return;
    const CursorStop c = stops_[static_cast<std::size_t>(cursor_)];
    int best = 1000, pick = -1;
    for (std::size_t k = 0; k < stops_.size(); ++k) {
        const CursorStop s = stops_[k];
        if (s.x > c.x && c.y - 7 < s.y && s.y < c.y + 7 && s.x - c.x < best) {
            best = s.x - c.x;
            pick = static_cast<int>(k);
        }
    }
    if (pick >= 0) cursor_ = pick;
}

namespace {

// Up and down [code 1070:4f3c-5530]: the nearest stop in that direction within 10 pixels
// sideways, else the stop in that direction closest sideways.
int vertical(const std::vector<CursorStop>& stops, int cursor, int dir)
{
    if (cursor < 0 || cursor >= static_cast<int>(stops.size())) return -1;
    const CursorStop c = stops[static_cast<std::size_t>(cursor)];
    int best = 1000, pick = -1;
    for (std::size_t k = 0; k < stops.size(); ++k) {
        const CursorStop s = stops[k];
        const int d = (s.y - c.y) * dir;
        if (d > 0 && c.x - 10 < s.x && s.x < c.x + 10 && d < best) {
            best = d;
            pick = static_cast<int>(k);
        }
    }
    if (pick >= 0) return pick;
    best = 1000;
    for (std::size_t k = 0; k < stops.size(); ++k) {
        const CursorStop s = stops[k];
        const int side = std::abs(c.x - s.x);
        if ((s.y - c.y) * dir > 0 && side < best) {
            best = side;
            pick = static_cast<int>(k);
        }
    }
    return pick;
}

}  // namespace

void AnswerField::up()
{
    if (const int k = vertical(stops_, cursor_, -1); k >= 0) cursor_ = k;
}

void AnswerField::down()
{
    if (const int k = vertical(stops_, cursor_, 1); k >= 0) cursor_ = k;
}

void AnswerField::click(int x, int y)
{
    for (std::size_t k = 0; k < stops_.size(); ++k) {
        const CursorStop s = stops_[k];
        if (s.x - 2 <= x && x <= s.x + 5 && s.y - 8 <= y && y <= s.y + 2) {
            cursor_ = static_cast<int>(k);
            return;
        }
    }
}

namespace {

bool insert_structure(AnswerField& f, std::string& text, int& cursor, std::size_t glyph_at,
                      const std::string& name, const std::string& what)
{
    (void)f;
    if (count_of(text, name) >= 6) return false;  // beep [code 1070:41f0, 4529]
    if (glyph_at == std::string::npos) return true;
    insert(text, static_cast<std::ptrdiff_t>(glyph_at) + 1, what);
    ++cursor;
    return true;
}

}  // namespace

bool AnswerField::fraction()
{
    const std::string before = text_;
    const int was = cursor_;
    if (!insert_structure(*this, text_, cursor_, cursorGlyph(), "\\frac", "\\frac{|}{|}")) return false;
    text_ = yes_no(text_);
    const bool ok = fits(text_);
    if (!ok) {
        text_ = before;
        cursor_ = was;
    }
    repaint();
    return ok;
}

bool AnswerField::root()
{
    const std::string before = text_;
    const int was = cursor_;
    if (!insert_structure(*this, text_, cursor_, cursorGlyph(), "\\sqrt", "\\sqrt{|}")) return false;
    text_ = yes_no(text_);
    const bool ok = fits(text_);
    if (!ok) {
        text_ = before;
        cursor_ = was;
    }
    repaint();
    return ok;
}

void AnswerField::clear()
{
    text_ = "||";
    repaint();
}

}  // namespace pit
