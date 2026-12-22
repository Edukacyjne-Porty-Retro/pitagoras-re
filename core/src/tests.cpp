#include "pit/tests.hpp"

#include "pit/catalog.hpp"
#include "pit/scoring.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>

namespace pit {

namespace {

// Test codes are compared through the same transformation on both sides (1060:0002); taken here
// as ignoring case and surrounding spaces [unconfirmed].
Line fold(const Line& s)
{
    std::size_t a = 0, b = s.size();
    while (a < b && s[a] == ' ') ++a;
    while (b > a && s[b - 1] == ' ') --b;
    Line out = s.substr(a, b - a);
    for (auto& c : out)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return out;
}

// Round(num / den) with ties to even, as the x87's default rounding does (den > 0).
int round_even(long num, long den)
{
    long q = num / den, r = num % den;
    if (2 * r > den || (2 * r == den && (q & 1))) ++q;
    return static_cast<int>(q);
}

// "*k*code^ time" → k, code and time; false when the item is not a result.
bool parse_result(const Line& text, int& number, Line& code, Line& time)
{
    if (text.empty() || text[0] != '*') return false;
    const Line rest = text.substr(1);
    const std::size_t star = rest.find('*');
    std::size_t i = 0;
    while (i < rest.size() && rest[i] == ' ') ++i;
    int n = 0;
    std::size_t digits = 0;
    for (; i < rest.size() && i < star && std::isdigit(static_cast<unsigned char>(rest[i])); ++i, ++digits)
        n = n * 10 + (rest[i] - '0');
    number = digits ? n : 0;
    const Line after = star == Line::npos ? Line() : rest.substr(star + 1);
    const std::size_t caret = after.find('^');
    code = after.substr(0, caret);
    time = caret == Line::npos ? Line() : after.substr(caret + 1);
    while (!time.empty() && time.back() == ' ') time.pop_back();
    return true;
}

} // namespace

std::vector<TestItem> parse_tests_partial(ByteView d, std::string* error)
{
    std::vector<TestItem> out;
    auto fail = [&](const std::string& e) {
        if (error) *error = e;
        return out;
    };
    if (d.size() < 2) return fail("record count beyond end");
    const std::size_t n = read_u16(d, 0);
    std::size_t p = 2;
    for (std::size_t i = 0; i < n; ++i) {
        if (p >= d.size() || p + 1 + d[p] + 1 > d.size()) return fail("record " + std::to_string(i) + " beyond end");
        const std::size_t len = d[p];
        out.push_back({Line(reinterpret_cast<const char*>(d.data() + p + 1), len), d[p + 1 + len]});
        p += len + 2;
    }
    return out;
}

std::vector<TestItem> parse_tests(ByteView d)
{
    std::string error;
    auto out = parse_tests_partial(d, &error);
    if (!error.empty()) throw FormatError(error);
    return out;
}

Bytes write_tests(const std::vector<TestItem>& items)
{
    Bytes out;
    out.push_back(static_cast<std::uint8_t>(items.size() & 0xff));
    out.push_back(static_cast<std::uint8_t>(items.size() >> 8));
    for (const auto& it : items) {
        const std::size_t len = std::min<std::size_t>(it.text.size(), 255);
        out.push_back(static_cast<std::uint8_t>(len));
        out.insert(out.end(), it.text.begin(), it.text.begin() + static_cast<std::ptrdiff_t>(len));
        out.push_back(it.value);
    }
    return out;
}

std::vector<TestRow> test_rows(DataFolder& folder, const Lines& levels, const Lines& mtree, const Lines& tests_dat,
                               const std::vector<TestItem>& results,
                               const std::function<int(const Line& archive, const Line& member)>& exercises)
{
    // The levels' LIST.DAT entries: key before the first '#', file after it.
    struct Entry {
        Line archive, key, member;
    };
    std::vector<Entry> entries;
    for (const auto& level : levels) {
        const Lines list = folder.records(level, "list.dat");
        for (std::size_t i = 1; i < list.size() && list[i] != "/E/"; ++i) {
            const std::size_t hash = list[i].find('#');
            if (hash == Line::npos) continue;
            entries.push_back({level, list[i].substr(0, hash), list[i].substr(hash + 1)});
        }
    }

    std::vector<TestRow> rows;
    bool last = false;  // once a section with └ is listed, test rows have no "|" (1060:1712 +0x4c)
    int group = -1;
    std::size_t n = 0;
    while (n < mtree.size() && mtree[n] != "/E/") ++n;
    for (std::size_t i = 0; i < n; ++i) {
        if (mtree[i].empty()) continue;
        const Line number = std::to_string(i + 1);
        for (const auto& t : tests_dat) {
            const std::size_t eq = t.find('=');
            if (eq == Line::npos || t.substr(0, eq) != number) continue;
            Line code = t.substr(eq + 1);
            const bool listed = std::any_of(entries.begin(), entries.end(),
                                            [&](const Entry& e) { return fold(e.key) == fold(code); });
            if (!listed) continue;
            code.erase(std::remove(code.begin(), code.end(), ' '), code.end());
            TestRow section;
            section.line = mtree[i];
            section.group = ++group;
            section.code = code;
            rows.push_back(section);
            if (mtree[i].find('\xc0') != Line::npos) last = true;

            for (const auto& e : entries) {
                if (fold(e.key) != fold(code)) continue;
                const int count = exercises(e.archive, e.member);
                std::vector<bool> open(static_cast<std::size_t>(std::max(count, 0)) + 1, true);
                for (const auto& r : results)
                    if (r.text.size() > 2 && r.text.compare(0, 2, "&&") == 0 && fold(r.text.substr(2)) == fold(code)
                        && r.value >= 1 && r.value <= count)
                        open[r.value] = false;
                const Line prefix = last ? Line() : Line("|");
                for (int k = 1; k <= count; ++k) {
                    TestRow row;
                    row.group = group;
                    row.code = code;
                    row.number = k;
                    row.archive = e.archive;
                    row.member = e.member;
                    if (open[static_cast<std::size_t>(k)]) {
                        row.line = prefix + "         %Test " + std::to_string(k) + "[10]";
                        rows.push_back(row);
                        continue;
                    }
                    // Started: one red row per result of this test; none when it never ended.
                    for (const auto& r : results) {
                        int num = 0;
                        Line rcode, time;
                        if (!parse_result(r.text, num, rcode, time) || num != k || fold(rcode) != fold(code))
                            continue;
                        TestRow done = row;
                        done.line = prefix + "         %Test " + std::to_string(k) + "^[10]";
                        done.done = true;
                        done.score = r.value;
                        done.time = time;
                        rows.push_back(done);
                    }
                }
            }
        }
    }
    return rows;
}

void test_started(std::vector<TestItem>& items, const Line& code, int number)
{
    items.push_back({"&&" + code, static_cast<std::uint8_t>(number)});
}

void test_ended(std::vector<TestItem>& items, const Line& code, int number, int percent, int seconds)
{
    const auto p = static_cast<std::uint8_t>(std::clamp(percent, 0, 255));
    items.push_back({"*" + std::to_string(number) + "*" + code + "^ " + clock_text(seconds) + "   ", p});
    items.erase(std::remove_if(items.begin(), items.end(), [&](const TestItem& it) { return it.text == code; }),
                items.end());
    items.push_back({code, p});
}

std::string clock_text(int seconds)
{
    seconds = std::max(seconds, 0);
    const int h = seconds / 3600 % 100, m = seconds / 60 % 60, s = seconds % 60;
    char buf[16];
    std::snprintf(buf, sizeof buf, "%02d:%02d:%02d", h, m, s);
    return buf;
}

std::string duration_text(const Line& stored)
{
    std::size_t a = 0;
    while (a < stored.size() && stored[a] == ' ') ++a;
    const Line t = stored.substr(a);
    auto part = [&](std::size_t at) {
        int v = 0;
        for (std::size_t i = at; i < at + 2 && i < t.size(); ++i) {
            if (!std::isdigit(static_cast<unsigned char>(t[i]))) return 0;
            v = v * 10 + (t[i] - '0');
        }
        return v;
    };
    const int h = part(0), m = part(3), s = part(6);
    std::string out;
    if (h) out += std::to_string(h) + " godz. ";
    if (m) out += std::to_string(m) + " min. ";
    if (s) out += std::to_string(s) + " sek.";
    return out;
}

TestFigures test_figures(const std::vector<TestRow>& rows, int group)
{
    int all = 0, done = 0, best = 0;
    long sum = 0;
    for (const auto& r : rows) {
        if (r.group != group || r.number == 0) continue;
        ++all;
        if (!r.done) continue;
        ++done;
        sum += r.score;
        best = std::max(best, r.score);
    }
    TestFigures f;
    f.done = all ? x87_percent(done, all) : 0;
    f.mean = done ? round_even(sum, done) : 0;
    f.best = best;
    return f;
}

} // namespace pit
