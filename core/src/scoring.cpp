// Points and score of an exercise (docs/answers.md#points-and-score).

#include "pit/scoring.hpp"

#include "pit/markup.hpp"

#include <cstdint>
#include <stdexcept>

namespace pit {

int markup_byte(const std::string& line)
{
    const auto v = pascal_val(line);
    return v ? static_cast<int>(static_cast<unsigned long long>(*v) & 0xFF) : 0;
}

namespace {

bool contains(const std::string& line, const char* what)
{
    return line.find(what) != std::string::npos;
}

// The \lose amount of a line: what follows its first 5 bytes, spaces taken out, read with Val
// and kept in a byte.
int lose_amount(const std::string& line)
{
    std::string rest = line.size() > 5 ? line.substr(5) : std::string();
    std::string digits;
    for (char c : rest)
        if (c != ' ')
            digits += c;
    return markup_byte(digits);
}

}  // namespace

HintPaging hint_paging(const std::vector<std::string>& help_lines)
{
    std::vector<std::string> help = help_lines;
    HintPaging paging;
    if (!help.empty() && contains(help.front(), "[NX]"))
        help.erase(help.begin());
    const std::size_t n = help.size();
    // The end of the page that starts at `from`: the first line from there with [NX], or the last.
    auto page_end = [&](std::size_t from) {
        std::size_t i = from;
        while (i + 1 < n && !contains(help[i], "[NX]"))
            ++i;
        return i;
    };
    std::size_t start = 0;
    for (const auto& line : help)
        if (contains(line, "\\firstfree")) {
            paging.first_free = true;
            break;
        }
    if (paging.first_free && n > 0)
        start = page_end(0) + 1;
    paging.shown.push_back(start);
    while (start < n) {
        const std::size_t end = page_end(start);
        int cost = 0;
        for (std::size_t i = start; i <= end; ++i)
            if (contains(help[i], "\\lose"))
                cost = (cost + lose_amount(help[i])) & 0xFF;
        paging.costs.push_back(cost);
        start = end + 1;
        paging.shown.push_back(start);
    }
    paging.lines = std::move(help);
    return paging;
}

ExerciseScore::ExerciseScore(std::vector<int> points, std::vector<int> wrong, bool globalexit)
    : points_(std::move(points)), wrong_(std::move(wrong)), globalexit_(globalexit)
{
    if (wrong_.size() != points_.size())
        throw std::invalid_argument("ExerciseScore: points and wrong differ in length");
    left_ = points_;
    done_.assign(points_.size(), 0);
}

namespace {

std::vector<int> question_points(const Exercise& e)
{
    std::vector<int> v;
    for (const auto& q : e.questions)
        v.push_back(markup_byte(q.points));
    return v;
}

std::vector<int> question_wrong(const Exercise& e)
{
    std::vector<int> v;
    for (const auto& q : e.questions)
        v.push_back(q.weight ? markup_byte(*q.weight) : 0);
    return v;
}

}  // namespace

ExerciseScore::ExerciseScore(const Exercise& exercise)
    : ExerciseScore(question_points(exercise), question_wrong(exercise), exercise.globalexit)
{
}

void ExerciseScore::hint_shown(int q, int lose)
{
    touched_ = true;
    int& left = left_.at(q);
    left = left < lose ? 0 : left - lose;
}

void ExerciseScore::correct(int q)
{
    touched_ = true;
    done_.at(q) = 1;
}

WrongOutcome ExerciseScore::wrong(int q)
{
    touched_ = true;
    int& left = left_.at(q);
    if (left - wrong_.at(q) < 1) {
        left = 0;
        done_.at(q) = 1;
        return WrongOutcome::Closed;
    }
    left -= wrong_.at(q);
    return WrongOutcome::TryAgain;
}

std::optional<ExerciseEnd> ExerciseScore::leave() const
{
    if (!touched_)
        return std::nullopt;
    return questions() == 1 || globalexit_ ? ExerciseEnd::Failed : ExerciseEnd::Other;
}

int ExerciseScore::next_open() const
{
    for (int q = 0; q < questions(); ++q)
        if (!done_[q])
            return q;
    return -1;
}

int ExerciseScore::total() const
{
    int t = 0;
    for (int p : points_)
        t += p;
    return t;
}

int ExerciseScore::earned(ExerciseEnd end) const
{
    const bool counts = end == ExerciseEnd::AllCorrectLast || end == ExerciseEnd::AllWrongLast
                        || (!globalexit_ && end != ExerciseEnd::Failed);
    if (!counts)
        return 0;
    int e = 0;
    for (int q = 0; q < questions(); ++q)
        if (done_[q])
            e += left_[q];
    return e;
}

namespace {

// Round x = m * 2^exp (m below 2^66) to a 64-bit significand, nearest, ties to even, as the 8087
// does with precision control at 64 bits. Returns the significand (top bit set) and adjusts exp.
std::uint64_t round64(std::uint64_t hi, std::uint64_t lo, int bits, int& exp)
{
    // (hi:lo) holds a value of exactly `bits` bits (64 < bits <= 128); drop bits - 64 of them.
    const int s = bits - 64;
    const std::uint64_t m = s >= 64 ? hi >> (s - 64) : (hi << (64 - s)) | (lo >> s);
    const std::uint64_t dropped_lo = s >= 64 ? lo : lo & ((std::uint64_t{1} << s) - 1);
    const std::uint64_t dropped_hi = s > 64 ? hi & ((std::uint64_t{1} << (s - 64)) - 1) : 0;
    // compare the dropped part with half of 2^s
    bool above, half;
    if (s <= 64) {
        const std::uint64_t h = std::uint64_t{1} << (s - 1);
        above = dropped_lo > h;
        half = dropped_lo == h;
    } else {
        const std::uint64_t h = std::uint64_t{1} << (s - 65);
        above = dropped_hi > h || (dropped_hi == h && dropped_lo != 0);
        half = dropped_hi == h && dropped_lo == 0;
    }
    exp += s;
    std::uint64_t r = m;
    if (above || (half && (r & 1))) {
        ++r;
        if (r == 0) {
            r = std::uint64_t{1} << 63;
            ++exp;
        }
    }
    return r;
}

// Round m * 2^exp to the nearest integer, ties to even (FISTP in the default mode).
long long round_int(std::uint64_t m, int exp)
{
    if (exp >= 0)
        return static_cast<long long>(m << exp);
    if (exp <= -66)
        return 0;
    const int s = -exp;
    const std::uint64_t ip = s >= 64 ? 0 : m >> s;
    // fraction compared with one half
    bool above, half;
    if (s > 64) {
        above = half = false;
    } else if (s == 64) {
        above = m > (std::uint64_t{1} << 63);
        half = m == (std::uint64_t{1} << 63);
    } else {
        const std::uint64_t f = m & ((std::uint64_t{1} << s) - 1), h = std::uint64_t{1} << (s - 1);
        above = f > h;
        half = f == h;
    }
    return static_cast<long long>(ip + ((above || (half && (ip & 1))) ? 1 : 0));
}

}  // namespace

int x87_percent(int earned, int total)
{
    if (earned <= 0 || total <= 0)
        return 0;
    // quotient earned / total, 66 bits by long division, then rounded to 64 bits
    std::uint64_t num = static_cast<std::uint64_t>(earned), den = static_cast<std::uint64_t>(total);
    int exp = 0;
    while (num < den) {
        num <<= 1;
        --exp;
    }
    while (num >= 2 * den) {
        den <<= 1;
        ++exp;
    }
    std::uint64_t q = 0;  // 64 quotient bits, then guard bits below
    for (int i = 0; i < 64; ++i) {
        q <<= 1;
        if (num >= den) {
            q |= 1;
            num -= den;
        }
        num <<= 1;
    }
    exp -= 63;
    // two more bits plus sticky, as the low word of a 66-bit value
    std::uint64_t extra = 0;
    for (int i = 0; i < 2; ++i) {
        extra <<= 1;
        if (num >= den) {
            extra |= 1;
            num -= den;
        }
        num <<= 1;
    }
    if (num != 0 && (extra & 1) == 0)
        extra |= 1;  // sticky into the last bit; with 2 extra bits this keeps ties exact
    // value = (q:extra) * 2^(exp - 2), 66 bits
    int e1 = exp - 2;
    const std::uint64_t m1 = round64(q >> 62, (q << 2) | extra, 66, e1);
    // times 100 (the single 100.0 is exact): 71 bits at most
    const std::uint64_t a = (m1 & 0xFFFFFFFFu) * 100, b = (m1 >> 32) * 100;
    const std::uint64_t mid = b + (a >> 32);
    const std::uint64_t hi = mid >> 32, lo = (mid << 32) | (a & 0xFFFFFFFFu);
    int bits = 64;
    while (bits < 128 && (hi >> (bits - 64)) != 0)
        ++bits;
    int e2 = e1;
    const std::uint64_t m2 = round64(hi, lo, bits, e2);
    return static_cast<int>(round_int(m2, e2));
}

namespace {

// An 8087 value m * 2^e with a 64-bit significand (top bit set), or zero when m is 0.
struct Ext {
    std::uint64_t m{};
    int e{};
};

Ext ext_int(long long v)
{
    if (v <= 0)
        return {};
    Ext x{static_cast<std::uint64_t>(v), 0};
    while (!(x.m >> 63)) {
        x.m <<= 1;
        --x.e;
    }
    return x;
}

// FDIV: the quotient to 66 bits plus sticky, rounded to 64 bits, nearest even.
Ext ext_div(Ext a, Ext b)
{
    if (a.m == 0 || b.m == 0)
        return {};
    const std::uint64_t den = b.m;
    std::uint64_t r = a.m;
    bool c = false;
    int e = a.e - b.e;
    if (r < den) {
        c = (r >> 63) != 0;
        r <<= 1;
        --e;
    }
    auto step = [&] {
        bool bit = false;
        if (c || r >= den) {
            r -= den;
            bit = true;
        }
        c = (r >> 63) != 0;
        r <<= 1;
        return bit;
    };
    std::uint64_t q = 0;
    for (int i = 0; i < 64; ++i)
        q = (q << 1) | (step() ? 1u : 0u);
    std::uint64_t extra = 0;
    for (int i = 0; i < 2; ++i)
        extra = (extra << 1) | (step() ? 1u : 0u);
    if ((c || r != 0) && (extra & 1) == 0)
        extra |= 1;
    int e1 = e - 63 - 2;
    const std::uint64_t m = round64(q >> 62, (q << 2) | extra, 66, e1);
    return {m, e1};
}

// FMUL: the 128-bit product rounded to 64 bits, nearest even.
Ext ext_mul(Ext a, Ext b)
{
    if (a.m == 0 || b.m == 0)
        return {};
    const std::uint64_t al = a.m & 0xFFFFFFFFu, ah = a.m >> 32, bl = b.m & 0xFFFFFFFFu, bh = b.m >> 32;
    const std::uint64_t ll = al * bl, lh = al * bh, hl = ah * bl, hh = ah * bh;
    const std::uint64_t mid = (ll >> 32) + (lh & 0xFFFFFFFFu) + (hl & 0xFFFFFFFFu);
    const std::uint64_t lo = (mid << 32) | (ll & 0xFFFFFFFFu);
    const std::uint64_t hi = hh + (lh >> 32) + (hl >> 32) + (mid >> 32);
    const int bits = (hi >> 63) ? 128 : 127;
    int e = a.e + b.e;
    const std::uint64_t m = round64(hi, lo, bits, e);
    return {m, e};
}

}  // namespace

int x87_progress(int solved, int score)
{
    // FILD solved, FDIV 100.0, FILD score, FDIV 100.0, FMULP, FMUL 100.0, FISTP (1090:0ad5)
    const Ext hundred = ext_int(100);
    const Ext p = ext_mul(ext_mul(ext_div(ext_int(solved), hundred), ext_div(ext_int(score), hundred)), hundred);
    return p.m == 0 ? 0 : static_cast<int>(round_int(p.m, p.e));
}

int ExerciseScore::percent(ExerciseEnd end) const
{
    // FILD, FILD, FDIVP, FMUL by the single 100.0, FISTP: 8087 precision 64 bits, nearest even.
    // A total of 0 divides 0 by 0, an 8087 error in the original [unconfirmed what it shows].
    return x87_percent(earned(end), total());
}

}  // namespace pit
