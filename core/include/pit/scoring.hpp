#pragma once

// Points of an exercise while it is being solved, and its score at the end
// (docs/answers.md#points-and-score).

#include <optional>
#include <string>
#include <vector>

namespace pit {

struct Question;
struct Exercise;

// Why the exercise ended: the value the exercise window passes to its end handler (1030:8dc6).
enum class ExerciseEnd {
    AllCorrectLast = 100,  // every question done, the last one answered right (1030:71ea)
    AllWrongLast = 0x58,   // every question done, the last one closed by a wrong answer (1030:7f0a)
    Failed = 0x32,         // "Ocena za zadanie - niedostateczny" (1030:7030): nothing counts
    Other = 0,             // any other end
};

enum class WrongOutcome {
    TryAgain,  // "źle!": points lowered by the question's /W/, the question stays open
    Closed,    // "Bardzo źle!": no points left, the question is done
};

class ExerciseScore {
public:
    // points: each question's \points; wrong: each question's /W/ (0 when absent); globalexit:
    // the exercise's \globalexit flag.
    ExerciseScore(std::vector<int> points, std::vector<int> wrong, bool globalexit);
    explicit ExerciseScore(const Exercise& exercise);

    int questions() const { return static_cast<int>(points_.size()); }
    int points(int q) const { return points_.at(q); }       // "Zadanie za N pkt."
    int obtainable(int q) const { return left_.at(q); }     // "Do uzyskania N pkt"
    bool done(int q) const { return done_.at(q) != 0; }

    void hint_shown(int q, int lose);  // a hint page with \lose N was revealed
    void correct(int q);
    WrongOutcome wrong(int q);

    // Whether a hint was revealed or an answer given (the window's flag at +0x96).
    bool touched() const { return touched_; }

    // The end when the student closes the window before every question is done (1030:6ce5,
    // 1030:7030): none when nothing was touched (no result is stored); Failed, shown as the box
    // "Ocena za zadanie - niedostateczny", for one question or \globalexit; Other otherwise.
    std::optional<ExerciseEnd> leave() const;

    // The question shown after one is done: the first open one from the start, or -1 when all are
    // done (the exercise then ends with AllCorrectLast or AllWrongLast).
    int next_open() const;

    int total() const;                 // sum of \points
    int earned(ExerciseEnd end) const;
    int percent(ExerciseEnd end) const;  // Round(earned / total * 100), ties to even

private:
    std::vector<int> points_, wrong_, left_;
    std::vector<char> done_;
    bool globalexit_;
    bool touched_ = false;
};

// How a question's help block is paged in the hints window (docs/answers.md#hint-pages): whether
// the first page is shown at once and free (\firstfree), and the points each click on
// "Wskazówka" costs, one entry per page it reveals, in order.
struct HintPaging {
    bool first_free = false;
    std::vector<int> costs;
    // The help lines the window pages: the block less a first line with [NX].
    std::vector<std::string> lines;
    // How many of those lines are shown once the free page (if any) and then each paid page are
    // revealed: shown[0] for the free page (0 without \firstfree), shown[k] after k clicks.
    std::vector<std::size_t> shown;
};
HintPaging hint_paging(const std::vector<std::string>& help);

// Round(earned / total * 100) as the 8087 computes it: quotient and product rounded to a 64-bit
// significand, the result to the nearest integer, ties to even. 0 when either is 0 or below.
int x87_percent(int earned, int total);

// Round(solved / 100 * score / 100 * 100), each step as the 8087 computes it (1090:0ad5).
int x87_progress(int solved, int score);

// A markup number as the loader stores it in a byte: Val, low 8 bits, 0 when Val fails.
int markup_byte(const std::string& line);

}  // namespace pit
