#pragma once

// The Pitagoras 2000 markup (docs/markup.md): exercise files (.EXF), the textbook (PODR.DAT) and
// the glossary (DICT.DAT). The parsers follow the original program's loading rules, which search
// for each field instead of reading a fixed grammar. Lines stay raw CP1250 bytes.
// The Python twin is tools/pitmarkup.py; both print identical dumps.

#include "pit/bytes.hpp"

#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace pit {

using Line = std::string;  // raw bytes of one record
using Lines = std::vector<Line>;

// --- line classes -------------------------------------------------------------------------------

enum class LineClass { ExLink, Bitmap, Sound, Color, Page, Lose, Cr, Cls, Inside, FirstFree, Picture,
                       CrText, Text };

struct Classified {
    LineClass cls{};
    Line detail;  // ExLink: set code; Sound: file name; Lose: amount; Picture/Text/...: the line
};

Classified classify(const Line& line);
const char* class_name(LineClass c);

// EXE picture keywords contained in a picture line, in the interpreter's order ("\window", ...).
std::vector<std::string> picture_matches(const Line& line);

// Commands used inside $...$ segments, and whether the math renderer knows them.
std::vector<Line> math_commands(const Line& line);
bool math_known(const Line& cmd);

// Turbo Pascal Val into an integer, as the loader reads numbers.
std::optional<long long> pascal_val(const Line& s);

// --- exercise files -----------------------------------------------------------------------------

struct Question {
    std::optional<Line> title;
    Line points, length;
    std::optional<Line> weight;
    bool evaluate{};
    Lines answers;
    std::optional<Lines> text, help, pictures;
};

struct Exercise {
    bool globalexit{}, disabled{};
    std::optional<Line> title;
    std::optional<Lines> text;
    std::vector<Question> questions;
};

struct ExerciseFile {
    bool ex{};
    Line header, code;
    std::vector<std::optional<Exercise>> exercises;  // nullopt: the exercise did not load
    std::vector<std::string> errors;
    std::size_t discarded{};  // lines read after the last exercise, before ":E"
};

// Throws FormatError when the file has no header.
ExerciseFile parse_exf(const Lines& records);

// The records of one member of an archive in the data folder, names compared case-insensitively
// ("PIT-L1.RES", "1PLA1.EXF"). .EXF members are decoded with their XOR key. Throws FormatError.
Lines member_records(const std::string& folder, const std::string& archive, const std::string& member);

// --- textbook and glossary ----------------------------------------------------------------------

using Topic = std::pair<Line, Lines>;  // name, lines
std::vector<Topic> parse_textbook(const Lines& records);

struct GlossaryEntry {
    Line term;
    Lines lines;
    std::optional<Line> pict;
};
std::vector<GlossaryEntry> parse_dict(const Lines& records);

// --- whole folder -------------------------------------------------------------------------------

std::string markup_dump(const std::string& folder);

// Self-test: unknown commands and unresolved references. Writes a report; returns 0 when there
// are no problems beyond the known defects of the original.
int markup_selftest(const std::string& folder, std::string& report);

} // namespace pit
