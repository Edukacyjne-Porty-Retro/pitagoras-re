#pragma once

// The original's number and expression reader (docs/answers.md#the-evaluator), shared by picture
// coordinates and answer checking, and Turbo Pascal's 6-byte Real.

#include <string>
#include <string_view>

namespace pit {

// The value as a 6-byte Real holds it: the mantissa cut to 40 bits, rounded half up by the 41st
// bit; tiny values become 0 (docs/answers.md#numbers-the-real-type).
double r48(double v);

struct Evaluation {
    double value = 0;  // a Real
    int error = 0;     // 1-based position where reading stopped, 0 when the whole text was read
    bool fault = false;  // a runtime error in the original (division by zero, overflow, ...)
};

// Reads an expression as 1080:0904 does. Bytes are CP1250.
Evaluation evaluate(std::string_view text);

// Pascal Str(v:0:decimals), and Val into a Real (false in ok when the text is not a number).
std::string pascal_fixed(double v, int decimals);
double real_val(std::string_view text, bool* ok = nullptr);

}  // namespace pit
