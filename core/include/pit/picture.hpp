#pragma once

// Pictures on text pages, following docs/render.md#pictures: the \window ... \ellipse lines of a
// block, laid out as drawing operations in the original's pixel coordinates.

#include "pit/mathlayout.hpp"

#include <string>
#include <vector>

namespace pit {

// How the page moves on after a picture (render.md#the-block): by the largest window height - 6
// (hints and solutions), or by the lowest mapped y + 17 (the textbook, page byte +0x8d set).
enum class PictureAdvance { Window, Lowest };

// Lays out one picture block whose first line is at the page's current line top y, as
// TextPage_Paint does: the measuring pass, the drawing pass at y - d, and the clip reset.
// Appends operations when ops is not null. Returns the distance the page moves down afterwards.
// Blocks of one or two lines draw nothing and return 0.
int layout_picture(const std::vector<std::string>& lines, int y, const FontMetrics& m,
                   std::vector<DrawOp>* ops, PictureAdvance advance = PictureAdvance::Window);

// The picture pane ("Obrazki", render.md#the-picture-pane): a question's pictures block drawn in
// the pane's client area from y = kPaneTop, without the text page's window rule. The pane's outer
// window is sized to the largest mapped x + 50 by the largest mapped y + 60.
constexpr int kPaneTop = 30;
struct PaneSize {
    int width = 0, height = 0;
};
PaneSize layout_pane(const std::vector<std::string>& lines, const FontMetrics& m, std::vector<DrawOp>* ops);

// Argument n (1-based) of a picture line, as text and as a number (render.md, "Arguments").
std::string picture_field(const std::string& line, int n);
double picture_number(const std::string& field);

}  // namespace pit
