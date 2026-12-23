#pragma once

// Text pages: a block of markup lines laid out into drawing operations (docs/render.md), shared by
// the viewer, the chooser's preview and the exercise windows.

#include "pit/markup.hpp"
#include "pit/mathlayout.hpp"
#include "pit/picture.hpp"

#include <optional>
#include <string>
#include <vector>

// The colour of a `textcolor r,g,b` line.
std::optional<pit::Rgb> parseColor(const std::string& line);

// y += 10, a 1 px rule across the page, y += 10 (render.md#text-lines); returns the new y.
int pageRule(int y, std::vector<pit::DrawOp>& ops, int width = 640);

// Lays out a block of text lines and pictures (docs/render.md); returns the y after it. Text lines
// start at x = left (10 on every page of the original, render.md#text-lines). With `collect`, picture
// lines are not drawn but appended to it and take no height: a hint page without `\inside` hands
// them to the hint pictures window (render.md#hint-pictures).
int layoutBlock(const pit::Lines& lines, int y, const pit::FontMetrics& m, std::vector<pit::DrawOp>& ops,
                pit::Rgb& color, pit::PictureAdvance advance = pit::PictureAdvance::Window, int left = 10,
                int width = 640, std::vector<std::string>* collect = nullptr);

// The rightmost pixel x reached by the text and line operations (for windows sized to their text).
int opsRight(const std::vector<pit::DrawOp>& ops, const pit::FontMetrics& m);
