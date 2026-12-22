#pragma once

// A student's results (docs/formats.md#student-files, docs/results.md): the file usrNNNN.DTn with a
// record per exercise file tried and a point per day for "Postępy w nauce", the student list
// userlist.pit, and the rules that turn records into the percentages the original shows. The
// Python twin of the reader is tools/pitfmt.py (kind "results"); both print the same dump.

#include "pit/bytes.hpp"
#include "pit/markup.hpp"

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace pit {

class DataFolder;

inline constexpr std::uint8_t result_not_done = 200;  // an exercise of the file not yet finished
inline constexpr std::size_t result_record_size = 29;
inline constexpr std::size_t result_exercises = 15;

// One exercise file tried: the latest attempt (10b0:0895).
struct ResultRecord {
    std::uint16_t file{};                  // 1-based entry of the file in its archive's directory
    std::array<std::uint8_t, 4> topics{};  // topic ids of the file's tree codes (TREE_ID.DAT), 0 = none
    std::uint8_t percent{};                // the latest attempt's score
    std::array<std::uint8_t, result_exercises> exercises{};  // latest score per exercise, 200 = not done
    std::uint8_t day{}, month{};
    std::uint16_t year{};
    std::uint8_t hour{}, minute{};
    std::uint8_t level{};                  // the level archive's code (its LIST.DAT first record)
};

// One day of "Postępy w nauce".
struct ProgressPoint {
    std::uint8_t percent{}, day{}, month{};
    std::uint16_t year{};
};

struct StudentResults {
    std::vector<ResultRecord> records;
    std::vector<ProgressPoint> progress;
};

// The file: u16 count, the records, u16 count, the points. Throws FormatError when it is cut
// short; parse_results_partial keeps what was read before (the dump and the port's loader use it).
StudentResults parse_results(ByteView d);
StudentResults parse_results_partial(ByteView d, std::string* error = nullptr);
Bytes write_results(const StudentResults& r);

// userlist.pit: one "name|stem" line per student, CR LF, in CP1250.
struct StudentEntry {
    Line name;  // as typed
    Line stem;  // "usr0001"
};
std::vector<StudentEntry> parse_userlist(ByteView d);
Bytes write_userlist(const std::vector<StudentEntry>& students);

// The stem for a new student (1028:0ef1): "usr" and a counter from 1 in four digits, the first for
// which `taken` is false.
Line new_student_stem(const std::function<bool(const Line& stem)>& taken);

// Store a finished attempt (10b0:07bd): exercise is 1-based. The record keeps the per-exercise
// scores of the previous record with the same file and level, which is removed; the new record goes
// to the end.
void record_result(std::vector<ResultRecord>& records, ResultRecord rec, int exercise);

// The three percentages of a group of topics (1090:0ad5).
struct Totals {
    int solved{};    // "Rozwiązane": files tried of the files in the topics
    int score{};     // "Wynik": mean of the files' latest scores, truncated
    int progress{};  // "Postępy w nauce": solved × score / 100, rounded
};

// What the computation needs from the levels switched on.
struct LevelInfo {
    std::vector<Line> codes;     // each level's code (LIST.DAT first record), in level order
    std::array<int, 256> count{};  // files per topic id, from the levels' COUNT.DAT (byte sums)
};
LevelInfo level_info(DataFolder& folder, const Lines& levels);

// `group` is a record of SESSION.DAT or BARS.DAT, or a topic's "[ids]": the text between the first
// '[' and the first ']' is the id list.
Totals totals(const std::vector<ResultRecord>& records, const Line& group, const LevelInfo& levels);

// The ids part of a group record: "[10,11]" or "\"Algebra\"  [10,11]" gives "10,11".
Line group_ids(const Line& group);
// The name part of a group record (between the first two '"'), empty when there is none.
Line group_name(const Line& group);

// The session chart's values (1090:43db): the score of each record, in order, with a topic in the
// group and a level switched on.
std::vector<int> session_scores(const std::vector<ResultRecord>& records, const Line& group, const LevelInfo& levels);
// Round(500 / (points − 1)): the chart's step between points, ties to even.
int session_step(int points);

// The exercise shown when a file is opened (1030:697e), 1-based. `random(n)` returns 0 … n−1.
int choose_exercise(const std::vector<ResultRecord>& records, int file, const Line& level_code, int exercises,
                    const std::function<int(int)>& random);

// The chooser's "Poprzedni wynik" (1020:0fe5): the newest record with the file's directory entry
// whose level is switched on (the level itself is not compared).
const ResultRecord* previous_result(const std::vector<ResultRecord>& records, int file, const std::vector<Line>& active);

// "20.12.2026, 10:05": numbers without padding except the minutes (1090:4103).
std::string result_date_time(const ResultRecord& r);
std::string result_date(std::uint8_t day, std::uint8_t month, std::uint16_t year);

// Add today's point (one per date; an existing point of the same date stays).
void add_progress(std::vector<ProgressPoint>& points, ProgressPoint p);

// The topic ids of a file's tree codes (10a0:0b89): codes split at ',', spaces removed, compared
// without case with the codes of TREE_ID.DAT ("1fwl = 11"); at most four.
std::array<std::uint8_t, 4> topic_ids(const Line& codes, const Lines& tree_id);

} // namespace pit
