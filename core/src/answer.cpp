// Answer checking, written from the rules in docs/answers.md#checking-an-answer.

#include "pit/answer.hpp"

#include "pit/evaluate.hpp"

#include <algorithm>
#include <string_view>

namespace pit {

namespace {

// --- Pascal strings, 1-based; bytes outside the string read as 0 (docs/answers.md) -------------

using Str = std::string;

int len(const Str& s) { return static_cast<int>(s.size()); }
unsigned char at(const Str& s, int i) { return i >= 1 && i <= len(s) ? static_cast<unsigned char>(s[static_cast<std::size_t>(i - 1)]) : 0; }
void set(Str& s, int i, char c) { s[static_cast<std::size_t>(i - 1)] = c; }
int pos(std::string_view sub, const Str& s)
{
    const std::size_t p = s.find(sub);
    return p == Str::npos ? 0 : static_cast<int>(p) + 1;
}
void ins(Str& s, int i, std::string_view text)
{
    if (i < 1) i = 1;
    if (i > len(s) + 1) i = len(s) + 1;
    s.insert(static_cast<std::size_t>(i - 1), text);
    if (s.size() > 255) s.resize(255);
}
void del(Str& s, int i, int n)
{
    if (i < 1 || i > len(s) || n <= 0) return;
    s.erase(static_cast<std::size_t>(i - 1), static_cast<std::size_t>(n));
}
void delete_all(Str& s, char c)
{
    for (int p; (p = pos(std::string_view(&c, 1), s)) != 0;) del(s, p, 1);
}
// While s contains from: insert text at the found position + offset.
void insert_after_all(Str& s, std::string_view from, int offset, std::string_view text)
{
    for (int p; (p = pos(from, s)) != 0;) {
        ins(s, p + offset, text);
        if (s.size() >= 255) break;  // the original would loop on a full string
    }
}
// While s contains from: delete n characters at it and insert to there.
void replace_all(Str& s, std::string_view from, int n, std::string_view to)
{
    for (int p; (p = pos(from, s)) != 0;) {
        del(s, p, n);
        ins(s, p, to);
        if (s.size() >= 255) break;
    }
}

bool digit(unsigned char c) { return c >= '0' && c <= '9'; }
bool letter(unsigned char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'); }
bool alnum(unsigned char c) { return digit(c) || letter(c); }
Str upper(Str s)
{
    for (char& c : s)
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    return s;
}

// Step 5's pairs [table DS:201c].
void symbols(Str& u)
{
    static const std::pair<std::string_view, std::string_view> table[] = {
        {"\xb5", "\\geq"},   {"\xa4", "\\leq"},   {"\xeb", "pi"},      {"\xc8", "U"},       {"\xa5", "I"},
        {"\xc6", "O"},       {"\\Alpha", "\xdd"}, {"\\Delta", "\xd2"}, {"\\delta", "\xd2"}, {"\\alpha", "\xdd"},
    };
    for (const auto& [from, to] : table) {
        const Str f = upper(Str(from));
        for (int p; (p = pos(f, upper(u))) != 0;) {
            del(u, p, len(Str(from)));
            ins(u, p, to);
            if (u.size() >= 255) break;
        }
    }
}

// Steps 7-10 (the p rules); q_exception: the typed answer (step 7 skips "q" too, and step 8's
// byte past the end reads as alnum).
void p_rules(Str& u, bool q_exception)
{
    if ((at(u, 1) == 'p' || at(u, 1) == 's') && alnum(at(u, 2)) && at(u, 2) != 'i' &&
        (!q_exception || at(u, 2) != 'q'))
        ins(u, 2, "i*");
    // Step 8 reads the byte after "pi" even when the string ends there. In the typed answer's work
    // buffer that byte is left over from earlier calls; the original treats a lone typed pi as
    // "pi*" (value 0), so the port reads it as alnum there [obs, docs/answers.md].
    const bool third = len(u) < 3 ? q_exception : alnum(at(u, 3));
    if (at(u, 1) == 'p' && at(u, 2) == 'i' && third) ins(u, 3, "*");
    if (at(u, 1) == 'p' && at(u, 2) == '*') ins(u, 2, "i");
    insert_after_all(u, "p/", 1, "i");
    insert_after_all(u, "p)", 1, "i");
    insert_after_all(u, "p(", 1, "i");
    insert_after_all(u, ")S", 1, "*");
    insert_after_all(u, ")s", 1, "*");
}
// Step 10: ends in p after one of * + - /.
void p_end(Str& u)
{
    const unsigned char c = at(u, len(u) - 1);
    if (at(u, len(u)) == 'p' && (c == '*' || c == '+' || c == '-' || c == '/')) u += 'i';
}
// Step 11: a digit followed by ( gets * between.
void digit_bracket(Str& u)
{
    for (int i = 1; i < len(u); ++i)
        if (digit(at(u, i)) && at(u, i + 1) == '(') ins(u, i + 1, "*");
}
// Step 12: ends in P or p after *.
void p_star_end(Str& u)
{
    if ((at(u, len(u)) == 'P' || at(u, len(u)) == 'p') && at(u, len(u) - 1) == '*') u += 'i';
}

// The further rewrites of the \evaluate case, after the ',' rule.
void evaluate_rewrites(Str& u, bool correct)
{
    replace_all(u, "*p*", 2, "*pi*");
    if (correct) p_star_end(u);
    replace_all(u, "s(", 2, "sqrt(");
    for (int p; (p = pos("**", u)) != 0;) del(u, p, 1);
    replace_all(u, "pi", 2, "3.1415926");
    for (int i = 2; i < len(u) + 1; ++i)
        if (u[static_cast<std::size_t>(i - 1)] == '(' && digit(at(u, i - 1))) ins(u, i, "*");
    for (int i = 1; i < len(u); ++i)
        if (at(u, i) == ')' && digit(at(u, i + 1))) ins(u, i + 1, "*");
    insert_after_all(u, ")(", 1, "*");
}

// --- Without \evaluate -------------------------------------------------------------------------

// Step 2: brackets around a plain term.
void drop_plain_brackets(Str& u)
{
    for (int i = 1; i < len(u); ++i) {
        if (at(u, i) != '(') continue;
        int depth = 0, last = i + 1, close = i + 1;
        for (int k = i + 1;; ++k) {
            last = k;
            if (at(u, k) == '(') ++depth;
            if (depth != 0 && at(u, k) == ')') --depth;
            close = k + 1;
            if (!((depth != 0 || at(u, close) != ')') && close != len(u))) break;
        }
        bool keep = letter(at(u, i - 1));
        for (int k = i + 2; k <= last; ++k)
            if (!alnum(at(u, k))) keep = true;
        if (!keep) {
            del(u, i, 1);
            del(u, close - 1, 1);
        }
    }
}

// Step 4: ((x)^2) -> (x)^2, at the first (( only, six times.
void outer_power_brackets(Str& u)
{
    for (int round = 0; round < 6; ++round) {
        const int p = pos("((", u);
        if (p == 0) continue;
        int depth = 0, k = p + 2, last = k;
        do {
            last = k;
            if (at(u, k) == '(') ++depth;
            if (at(u, k) == ')' && depth != 0) --depth;
            ++k;
        } while ((depth != 0 || at(u, k) != ')') && k <= len(u) + 1);
        const int b = last + 2;
        if (at(u, b) == '^' && at(u, b + 2) == ')') {
            del(u, p, 1);
            del(u, b + 2 - 1, 1);
        }
    }
}

void digit_letter(Str& s)
{
    for (int i = 1; i <= len(s); ++i)
        if (digit(at(s, i)) && letter(at(s, i + 1))) ins(s, i + 1, "*");
}

// u is rewritten in place and keeps the changes for the next correct answer, as in the original.
bool text_match(Str& u, Str c)
{
    u = upper(u);
    c = upper(c);
    symbols(u);
    u = upper(u);
    drop_plain_brackets(u);
    replace_all(c, "S(", 1, "SQRT");
    outer_power_brackets(u);
    for (int i = 1; i <= len(c); ++i)
        if ((at(c, i) == 'P' || at(c, i) == 'p') && (at(c, i + 1) != 'I' || i == len(c))) ins(c, i + 1, "I");
    for (int i = 2; i <= len(c); ++i)
        if (at(c, i) == 'S' && digit(at(c, i - 1))) ins(c, i, "*");
    replace_all(u, "S(", 1, "SQRT");
    digit_letter(u);
    digit_letter(c);
    for (int i = 1; i <= std::min(len(u), len(c)); ++i) {
        if (at(c, i) == '{') set(c, i, '(');
        if (at(c, i) == '}') set(c, i, ')');
    }
    delete_all(c, '\\');
    for (int p; (p = pos("PI", u)) != 0;) del(u, p + 1, 1);
    for (int p; (p = pos("PI", c)) != 0;) del(c, p + 1, 1);
    if (at(c, len(c)) == '*') del(c, len(c), 1);
    if (at(u, len(u)) == '*') del(u, len(u), 1);
    return u == c || equal_as_functions(c, u);
}

bool variable(unsigned char c)
{
    return (c >= 'A' && c <= 'C') || c == 'M' || (c >= 'X' && c <= 'Z') || (c >= 'a' && c <= 'c') || c == 'm' ||
           (c >= 'x' && c <= 'z');
}

void star_rules(Str& s)
{
    auto operand = [](unsigned char c) { return digit(c) || variable(c); };
    for (int i = 2; i <= len(s); ++i)
        if (at(s, i - 1) == ')' && operand(at(s, i))) ins(s, i, "*");
    for (int i = 1; i < len(s); ++i)
        if (at(s, i + 1) == '(' && operand(at(s, i))) ins(s, i + 1, "*");
    insert_after_all(s, ")(", 1, "*");
}

}  // namespace

bool equal_as_functions(const std::string& correct, const std::string& typed)
{
    bool any = false;
    for (const char c : correct)
        if (variable(static_cast<unsigned char>(c))) any = true;
    if (!any) return false;
    static const char vars[] = "AaBbCcXxYyZzMm";
    double v = r48(0.1);
    bool same = true;
    for (;;) {
        const std::string value = pascal_fixed(v, 2);
        Str x = typed, y = correct;
        if (variable(at(x, 1)) && at(x, 1) == at(y, 1) && pos("=", y) != 0 && pos("=", x) != 0) {
            del(x, 1, pos("=", x));
            del(y, 1, pos("=", y));
        }
        star_rules(x);
        star_rules(y);
        for (const char* p = vars; *p; ++p) {
            for (int i = 1; i <= len(x); ++i)
                if (at(x, i) == static_cast<unsigned char>(*p)) {
                    del(x, i, 1);
                    ins(x, i, value);
                }
            for (int i = 1; i <= len(y); ++i)
                if (at(y, i) == static_cast<unsigned char>(*p)) {
                    del(y, i, 1);
                    ins(y, i, value);
                }
        }
        const double vx = real_val(pascal_fixed(evaluate(x).value, 4));
        const double vy = real_val(pascal_fixed(evaluate(y).value, 4));
        if (vx != vy) same = false;
        const double next = v + 0.09221;
        v = r48(next);
        if (!(next <= 1.3)) break;
    }
    return same;
}

std::string prepare_typed(const std::string& typed)
{
    Str t = typed;
    for (int i = 1; i < len(t); ++i)
        if (at(t, i) == '\\' && (at(t, i + 1) == 'S' || at(t, i + 1) == 's') && (alnum(at(t, i - 1)) || at(t, i - 1) == '|') &&
            alnum(at(t, i - 2)))
            ins(t, i, "*");
    for (int i = 1; i < len(t); ++i)
        if (at(t, i) == '\\' && (at(t, i + 1) == 'F' || at(t, i + 1) == 'f') && (alnum(at(t, i - 1)) || at(t, i - 1) == '|') &&
            alnum(at(t, i - 2)))
            ins(t, i, "+");
    for (int p; (p = pos("\\frac", t)) != 0;) {
        del(t, p, 5);
        int j = p + 1, depth = 0;
        while (j != len(t) + 1) {
            if (at(t, j) == '}' && depth == 0) break;
            if (at(t, j) == '{') ++depth;
            if (depth != 0 && at(t, j) == '}') --depth;
            ++j;
        }
        ins(t, j + 1, "/");
    }
    for (char& c : t) {
        if (c == '{') c = '(';
        if (c == '}') c = ')';
    }
    delete_all(t, '|');
    delete_all(t, '\\');
    delete_all(t, ' ');
    return t;
}

std::string prepare_typed_evaluate(const std::string& prepared)
{
    Str u = prepared;
    symbols(u);
    if (len(u) > 1) {
        for (int i = 2; i < len(u) + 1; ++i)
            if ((at(u, i) == 'p' || at(u, i) == 's') && alnum(at(u, i - 1))) ins(u, i, "*");
        p_rules(u, true);
        p_end(u);
        digit_bracket(u);
        p_star_end(u);
    }
    return u;
}

Verdict check_answer(const std::string& typed, const std::vector<std::string>& correct, bool evaluate_flag)
{
    const Str t = prepare_typed(typed);
    if (!evaluate_flag) {
        Str u = t;
        if (pos("/", u) != 0 && (correct.empty() || pos("(", correct.front()) == 0)) {
            delete_all(u, '(');
            delete_all(u, ')');
        }
        for (const auto& c : correct)
            if (text_match(u, c)) return Verdict::Correct;
        return Verdict::Wrong;
    }
    Str u = prepare_typed_evaluate(t);
    for (char& c : u)
        if (c == ',') c = '.';
    evaluate_rewrites(u, false);
    const Evaluation typed_value = evaluate(u);
    if (typed_value.error != 0 || typed_value.fault) return Verdict::BadExpression;
    for (Str c : correct) {
        replace_all(c, "s(", 1, "SQRT");
        if (len(c) > 1) {
            for (char& ch : c)
                if (ch == ',') ch = '.';
            for (int i = 2; i < len(c) + 1; ++i) {
                const unsigned char x = at(c, i);
                if ((x == 'P' || x == 'S' || x == 'p' || x == 's') && (alnum(at(c, i - 1)) || at(c, i - 1) == '|'))
                    ins(c, i, "*");
            }
        }
        p_rules(c, false);
        p_end(c);
        digit_bracket(c);
        evaluate_rewrites(c, true);
        const Evaluation e = evaluate(c);
        if (!e.fault && e.value == typed_value.value) return Verdict::Correct;
    }
    return Verdict::Wrong;
}

}  // namespace pit
