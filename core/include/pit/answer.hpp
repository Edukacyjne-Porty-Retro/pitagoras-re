#pragma once

// Checking a typed answer against a question's correct answers (docs/answers.md#checking-an-answer).

#include <string>
#include <vector>

namespace pit {

enum class Verdict {
    Correct,        // message 0x6c6 to the exercise window
    Wrong,          // message 0x6c7
    BadExpression,  // "Błąd w wyrażeniu!": the typed \evaluate answer cannot be read; no verdict
};

// typed and the correct answers are CP1250 bytes; correct are the /C/ lines as the loader keeps
// them (markup.md: minus 4 characters, spaces removed); evaluate is the question's \evaluate flag.
Verdict check_answer(const std::string& typed, const std::vector<std::string>& correct, bool evaluate);

// The steps, exposed for tests: the typed answer after "Preparing the typed answer" steps 1-4,
// and after steps 5-12.
std::string prepare_typed(const std::string& typed);
std::string prepare_typed_evaluate(const std::string& prepared);

// "Equal as functions" (docs/answers.md): correct and typed already upper-cased and rewritten.
bool equal_as_functions(const std::string& correct, const std::string& typed);

}  // namespace pit
