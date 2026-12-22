#pragma once

// Tests (docs/tests.md): the student's test results file usrNNNN.tst, the rows of the Testy tab, the
// records a test adds when it starts and ends, and the figures of "Wyniki testów". The Python twin
// of the reader is tools/pitfmt.py (kind "tests"); both print the same dump.

#include "pit/bytes.hpp"
#include "pit/markup.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace pit {

class DataFolder;

// One item of the file: a Pascal string and a byte (docs/formats.md#student-files).
//   "&&alg", k                 test k of the code "alg" was started
//   "*k*alg^ 00:02:10   ", p   test k ended with p % after 2 min. 10 s
//   "alg", p                   the code's latest score (one item, moved to the end)
struct TestItem {
    Line text;
    std::uint8_t value{};
};

// u16 count, then the items. parse_tests throws FormatError when the file is cut short;
// parse_tests_partial keeps the items read before.
std::vector<TestItem> parse_tests(ByteView d);
std::vector<TestItem> parse_tests_partial(ByteView d, std::string* error = nullptr);
Bytes write_tests(const std::vector<TestItem>& items);

// One row of the Testy tab (1060:1712, 1060:0e79). A section row is an MTREE.DAT record named in
// TESTS.DAT; a test row is exercise `number` of a test file of the section's code.
struct TestRow {
    Line line;         // a record in MTREE.DAT syntax, for parse_tree; '^' before '[' marks a done test
    int group = -1;    // the section's index among the section rows
    Line code;         // the test code ("alg")
    int number = 0;    // the test (1-based exercise of the file); 0 for a section row
    Line archive;      // the test file
    Line member;
    bool done = false; // a result exists; the row is drawn red
    int score = 0;
    Line time;         // as stored after '^', trailing spaces removed (" 00:02:10")
};

// The rows for the levels switched on. `exercises` counts the exercises of a file (0 when it cannot
// be read).
std::vector<TestRow> test_rows(DataFolder& folder, const Lines& levels, const Lines& mtree, const Lines& tests_dat,
                               const std::vector<TestItem>& results,
                               const std::function<int(const Line& archive, const Line& member)>& exercises);

// Opening test `number` of `code` adds its start item; a test started and never ended is no longer
// listed.
void test_started(std::vector<TestItem>& items, const Line& code, int number);
// The end of a test: its result item, then the code's latest score moved to the end. `seconds` is
// the test window's clock.
void test_ended(std::vector<TestItem>& items, const Line& code, int number, int percent, int seconds);

// "00:02:10" for the clock of the test window.
std::string clock_text(int seconds);
// "2 min. 10 sek." from a stored time (" 00:02:10"): hours, minutes and seconds, each left out when
// it is 0 (1030:b72a, TestResult_Paint 1060:0353).
std::string duration_text(const Line& time);

// "Wyniki testów" for the test rows of one section: done rows of all rows, the mean and the best
// score of the done rows.
struct TestFigures {
    int done{};
    int mean{};
    int best{};
};
TestFigures test_figures(const std::vector<TestRow>& rows, int group);

} // namespace pit
