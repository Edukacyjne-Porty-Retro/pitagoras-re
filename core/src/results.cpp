#include "pit/results.hpp"

#include "pit/catalog.hpp"
#include "pit/cp1250.hpp"
#include "pit/scoring.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>

namespace pit {

namespace {

ResultRecord read_record(ByteView d, std::size_t p)
{
    const ByteView r = slice(d, p, result_record_size);
    ResultRecord x;
    x.file = read_u16(r, 0);
    for (std::size_t i = 0; i < 4; ++i)
        x.topics[i] = r[2 + i];
    x.percent = r[6];
    for (std::size_t i = 0; i < result_exercises; ++i)
        x.exercises[i] = r[7 + i];
    x.day = r[22];
    x.month = r[23];
    x.year = read_u16(r, 24);
    x.hour = r[26];
    x.minute = r[27];
    x.level = r[28];
    return x;
}

void put_u16(Bytes& out, std::uint16_t v)
{
    out.push_back(static_cast<std::uint8_t>(v & 0xFF));
    out.push_back(static_cast<std::uint8_t>(v >> 8));
}

Line upper_ascii(Line s)
{
    for (auto& c : s)
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

Line without_spaces(Line s)
{
    s.erase(std::remove(s.begin(), s.end(), ' '), s.end());
    return s;
}

}  // namespace

StudentResults parse_results_partial(ByteView d, std::string* error)
{
    StudentResults r;
    try {
        const std::uint16_t n = read_u16(d, 0);
        std::size_t p = 2;
        for (std::uint16_t i = 0; i < n; ++i, p += result_record_size)
            r.records.push_back(read_record(d, p));
        const std::uint16_t m = read_u16(d, p);
        p += 2;
        for (std::uint16_t i = 0; i < m; ++i, p += 5) {
            const ByteView q = slice(d, p, 5);
            r.progress.push_back({q[0], q[1], q[2], read_u16(q, 3)});
        }
    } catch (const FormatError& e) {
        if (error)
            *error = e.what();
    }
    return r;
}

StudentResults parse_results(ByteView d)
{
    std::string error;
    StudentResults r = parse_results_partial(d, &error);
    if (!error.empty())
        throw FormatError(error);
    return r;
}

Bytes write_results(const StudentResults& r)
{
    Bytes out;
    put_u16(out, static_cast<std::uint16_t>(r.records.size()));
    for (const auto& x : r.records) {
        put_u16(out, x.file);
        out.insert(out.end(), x.topics.begin(), x.topics.end());
        out.push_back(x.percent);
        out.insert(out.end(), x.exercises.begin(), x.exercises.end());
        out.push_back(x.day);
        out.push_back(x.month);
        put_u16(out, x.year);
        out.push_back(x.hour);
        out.push_back(x.minute);
        out.push_back(x.level);
    }
    put_u16(out, static_cast<std::uint16_t>(r.progress.size()));
    for (const auto& p : r.progress) {
        out.push_back(p.percent);
        out.push_back(p.day);
        out.push_back(p.month);
        put_u16(out, p.year);
    }
    return out;
}

std::vector<StudentEntry> parse_userlist(ByteView d)
{
    std::vector<StudentEntry> out;
    Line cur;
    auto flush = [&] {
        if (!cur.empty() && cur.back() == '\r')
            cur.pop_back();
        if (!cur.empty()) {
            const std::size_t bar = cur.find('|');
            if (bar == Line::npos)
                out.push_back({cur, {}});
            else
                out.push_back({cur.substr(0, bar), cur.substr(bar + 1)});
        }
        cur.clear();
    };
    for (const std::uint8_t b : d) {
        if (b == '\n')
            flush();
        else
            cur.push_back(static_cast<char>(b));
    }
    flush();
    return out;
}

Bytes write_userlist(const std::vector<StudentEntry>& students)
{
    Bytes out;
    for (const auto& s : students) {
        out.insert(out.end(), s.name.begin(), s.name.end());
        out.push_back('|');
        out.insert(out.end(), s.stem.begin(), s.stem.end());
        out.push_back('\r');
        out.push_back('\n');
    }
    return out;
}

Line new_student_stem(const std::function<bool(const Line& stem)>& taken)
{
    for (int i = 1; i <= 9999; ++i) {
        char buf[16];
        std::snprintf(buf, sizeof buf, "usr%04d", i);
        if (!taken(buf))
            return buf;
    }
    return {};
}

void record_result(std::vector<ResultRecord>& records, ResultRecord rec, int exercise)
{
    rec.exercises.fill(result_not_done);
    for (std::size_t i = records.size(); i-- > 0;) {
        if (records[i].file == rec.file && records[i].level == rec.level) {
            rec.exercises = records[i].exercises;
            records.erase(records.begin() + static_cast<std::ptrdiff_t>(i));
            break;
        }
    }
    if (exercise >= 1 && exercise <= static_cast<int>(result_exercises))
        rec.exercises[static_cast<std::size_t>(exercise - 1)] = rec.percent;
    records.push_back(rec);
}

Line group_ids(const Line& group)
{
    // Delete(s, 1, Pos('[')), then Delete(s, Pos(']'), 1) (1090:0ad5)
    Line s = group;
    const std::size_t a = s.find('[');
    if (a != Line::npos)
        s.erase(0, a + 1);
    const std::size_t b = s.find(']');
    if (b != Line::npos)
        s.erase(b, 1);
    return s;
}

Line group_name(const Line& group)
{
    const std::size_t a = group.find('"');
    if (a == Line::npos)
        return {};
    const std::size_t b = group.find('"', a + 1);
    return b == Line::npos ? group.substr(a + 1) : group.substr(a + 1, b - a - 1);
}

LevelInfo level_info(DataFolder& folder, const Lines& levels)
{
    LevelInfo info;
    std::array<std::uint8_t, 256> bytes{};
    for (std::size_t li = 0; li < levels.size() && li < 8; ++li) {
        const Lines list = folder.records(levels[li], "list.dat");
        info.codes.push_back(list.empty() ? Line() : list.front());
        // COUNT.DAT: record k (from 1) adds to topic k + 9, after its first three characters
        // (LoadLevels 10a0:0441; 1090:0ad5 reads the table at id − 9).
        const Lines count = folder.records(levels[li], "count.dat");
        std::size_t k = 1;
        for (const auto& r : count) {
            if (r == "/E/")
                break;
            const Line rest = r.size() > 3 ? r.substr(3) : Line();
            const auto v = pascal_val(rest);
            const std::size_t id = k + 9;
            if (id < bytes.size())
                bytes[id] = static_cast<std::uint8_t>(bytes[id] + static_cast<std::uint8_t>(v ? *v : 0));
            if (++k > 255)
                break;
        }
    }
    for (std::size_t i = 0; i < bytes.size(); ++i)
        info.count[i] = bytes[i];
    return info;
}

Totals totals(const std::vector<ResultRecord>& records, const Line& group, const LevelInfo& levels)
{
    const Line ids = group_ids(group);
    auto active = [&](std::uint8_t level) {
        const Line code = std::to_string(level);
        return std::find(levels.codes.begin(), levels.codes.end(), code) != levels.codes.end();
    };
    std::vector<std::pair<int, int>> seen;  // (file, level)
    long long sum = 0;
    int found = 0;
    for (std::size_t i = records.size(); i-- > 0;) {
        const ResultRecord& r = records[i];
        for (const std::uint8_t t : r.topics) {
            const Line s = std::to_string(t);
            if (s == "0" || ids.find(s) == Line::npos)
                continue;
            const std::pair<int, int> key{r.file, r.level};
            if (std::find(seen.begin(), seen.end(), key) != seen.end() || !active(r.level))
                continue;
            seen.push_back(key);
            ++found;
            sum += r.percent;
        }
    }
    // The files of the group: two characters, then skip three ("10,11,…") (1090:0ad5).
    int files = 0;
    for (std::size_t p = 0; p < ids.size(); p += 3) {
        const auto v = pascal_val(ids.substr(p, 2));
        const long long id = v ? *v : 0;
        if (id >= 0 && id < 256)
            files += levels.count[static_cast<std::size_t>(id)];
    }
    Totals t;
    t.score = found > 0 ? static_cast<int>(sum / found) : 0;
    t.solved = files > 0 ? x87_percent(found, files) : 0;
    t.progress = x87_progress(t.solved, t.score);
    return t;
}

std::vector<int> session_scores(const std::vector<ResultRecord>& records, const Line& group, const LevelInfo& levels)
{
    const Line ids = group_ids(group);
    std::vector<int> out;
    for (const auto& r : records) {
        const Line code = std::to_string(r.level);
        if (std::find(levels.codes.begin(), levels.codes.end(), code) == levels.codes.end())
            continue;
        for (const std::uint8_t t : r.topics) {
            const Line s = std::to_string(t);
            if (s != "0" && ids.find(s) != Line::npos) {
                out.push_back(r.percent);
                break;
            }
        }
    }
    return out;
}

int session_step(int points)
{
    if (points < 2)
        return 0;
    const int den = points - 1, ip = 500 / den, rem = 500 % den;
    return ip + ((2 * rem > den || (2 * rem == den && (ip & 1))) ? 1 : 0);
}

int choose_exercise(const std::vector<ResultRecord>& records, int file, const Line& level_code, int exercises,
                    const std::function<int(int)>& random)
{
    const int n = std::clamp(exercises, 1, static_cast<int>(result_exercises));
    const auto code = pascal_val(level_code);
    bool matched = false, all_equal = true;
    std::vector<int> open;
    int lowest = 150, lowest_at = 0;
    for (const auto& r : records) {
        if (!code || r.level != static_cast<std::uint8_t>(*code) || file < 0 || r.file != file)
            continue;
        matched = true;
        open.clear();
        for (int i = 0; i < n; ++i) {
            const std::uint8_t d = r.exercises[static_cast<std::size_t>(i)];
            if (d == result_not_done)
                open.push_back(i + 1);
            if (d < lowest) {
                lowest = d;
                lowest_at = i + 1;
            }
        }
        all_equal = true;
        for (int i = 0; i < n; ++i)
            if (r.exercises[static_cast<std::size_t>(i)] != r.exercises[0])
                all_equal = false;
    }
    if (!matched)
        return random(n) + 1;
    if (!open.empty())
        return open[static_cast<std::size_t>(random(static_cast<int>(open.size())))];
    if (all_equal || lowest_at == 0)
        return random(n) + 1;
    return lowest_at;
}

const ResultRecord* previous_result(const std::vector<ResultRecord>& records, int file, const std::vector<Line>& active)
{
    if (file < 0)
        return nullptr;
    for (std::size_t i = records.size(); i-- > 0;) {
        const Line code = std::to_string(records[i].level);
        if (records[i].file == file && std::find(active.begin(), active.end(), code) != active.end())
            return &records[i];
    }
    return nullptr;
}

std::string result_date(std::uint8_t day, std::uint8_t month, std::uint16_t year)
{
    return std::to_string(day) + "." + std::to_string(month) + "." + std::to_string(year);
}

std::string result_date_time(const ResultRecord& r)
{
    std::string m = std::to_string(r.minute);
    if (m.size() == 1)
        m = "0" + m;
    return result_date(r.day, r.month, r.year) + ", " + std::to_string(r.hour) + ":" + m;
}

void add_progress(std::vector<ProgressPoint>& points, ProgressPoint p)
{
    for (const auto& q : points)
        if (q.day == p.day && q.month == p.month && q.year == p.year)
            return;
    points.push_back(p);
}

std::array<std::uint8_t, 4> topic_ids(const Line& codes, const Lines& tree_id)
{
    std::array<std::uint8_t, 4> out{};
    std::size_t k = 0;
    const Line c = without_spaces(upper_ascii(codes));
    // Tokens as 10a0:0b89 builds them: the first up to ','; each later one starts at the ','.
    Lines tokens;
    for (std::size_t j = 0; j < c.size();) {
        std::size_t e = c.find(',', j + 1);
        if (e == Line::npos)
            e = c.size();
        tokens.push_back(c.substr(j, e - j));
        j = e;
    }
    for (const auto& entry : tree_id) {
        if (entry == "/E/")
            break;
        const std::size_t eq = entry.find('=');
        const Line code = without_spaces(upper_ascii(entry.substr(0, eq)));
        for (const auto& t : tokens) {
            if (t != code || eq == Line::npos)
                continue;
            // Delete(s, 1, Pos('=') + 1): the '=' and the character after it
            const Line rest = without_spaces(entry.size() > eq + 2 ? entry.substr(eq + 2) : Line());
            const auto v = pascal_val(rest);
            if (k < out.size())
                out[k] = static_cast<std::uint8_t>(v ? *v : 0);
            ++k;
        }
    }
    return out;
}

} // namespace pit
