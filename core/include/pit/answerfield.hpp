#pragma once

// The answer window's formula editor, following docs/answers.md#the-answer-field. The text is the
// markup the answer check reads (pit/answer.hpp); the cursor is the index of the cursor stop it
// stands on. Every operation ends with what the original's repaint does: the text is rewritten
// with its slots, laid out, and the cursor kept within the stops.

#include "pit/mathlayout.hpp"

#include <string>
#include <vector>

namespace pit {

class AnswerField {
public:
    // The formula's place in the field [code 1070:6427]: left 20, cell top 100.
    static constexpr int kLeft = 20, kTop = 100;

    // width, height: the answer window's client area, which limits the formula's size.
    AnswerField(const FontMetrics& metrics, int width, int height);

    const std::string& text() const { return text_; }  // CP1250 bytes, slots included
    int cursor() const { return cursor_; }
    const std::vector<CursorStop>& stops() const { return stops_; }

    // Keys sent as characters (WM_CHAR): digits, operators, letters and the symbol buttons.
    // Returns false when the key was refused with a beep (the formula would not fit).
    bool key(unsigned char c);
    void backspace();
    void del();
    void left();
    void right();
    void up();
    void down();
    void click(int x, int y);
    bool fraction();  // the a/b button: \frac{|}{|}, at most six
    bool root();      // the root button: \sqrt{|}, at most six
    void clear();     // the C button and the next question: "||", the cursor kept

    // Draws the formula as the repaint does (DrawOps at kLeft, kTop; the cursor is drawn by the
    // caller from cursorStop()).
    std::vector<DrawOp> draw() const;
    const CursorStop* cursorStop() const;

    // Test hooks: the stored text and cursor, as if left by earlier keys.
    void set(std::string text, int cursor);

private:
    std::size_t cursorGlyph() const;  // 0-based index of the glyph the cursor stands on
    bool fits(const std::string& s) const;
    void repaint();

    const FontMetrics& m_;
    int width_, height_;
    std::string text_ = "||";
    int cursor_ = 0;
    std::vector<CursorStop> stops_;
};

// The rewrite the answer field applies on every repaint [code 1070:6427]: math_prepare without
// the substitution table, then a T or N anywhere makes the text |T| or |N|.
std::string answer_field_normalize(const std::string& text);

}  // namespace pit
