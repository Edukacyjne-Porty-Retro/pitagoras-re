#pragma once

// Layout of text lines and their $...$ maths, following docs/render.md. The result is a list of
// drawing operations in the original's pixel coordinates; painting them is the front end's job.
// Font metrics come from the caller, so the core needs no font engine.

#include <cstdint>
#include <string>
#include <vector>

namespace pit {

// The three fonts of a text page (docs/render.md#fonts).
enum class FontId : std::uint8_t { Base, Small, Symbol };

struct FontMetrics {
    virtual ~FontMetrics() = default;
    virtual int height(FontId f) const = 0;                  // cell height, as GetTextExtent reports
    virtual int width(FontId f, unsigned char c) const = 0;  // advance of one byte
};

// Fixed metrics for dumps and tests: every byte has the same width per font.
struct FixedMetrics final : FontMetrics {
    int height(FontId f) const override;
    int width(FontId f, unsigned char c) const override;
};

struct Rgb {
    std::uint8_t r{}, g{}, b{};
    bool operator==(const Rgb&) const = default;
};

struct DrawOp {
    // Text, Polyline and Rect come from text lines; the others from pictures (render.md#pictures).
    enum class Kind : std::uint8_t {
        Text,      // points: x,y of the cell's top-left corner
        Polyline,  // points: x0,y0,x1,y1,...; the last point is not drawn (GDI LineTo)
        Rect,      // points: left,top,right,bottom; filled with color, no outline
        Ellipse,   // points: bounding box (right, bottom exclusive); 1-pixel black outline,
                   // filled with fill when filled is set
        Hatch,     // points: left,top,right,bottom; black outline, black HS_BDIAGONAL hatch
        Pixel,     // points: x,y
        Clip,      // points: left,top,right,bottom (exclusive); empty: no clipping
    };
    Kind kind{};
    FontId font{};            // Text
    std::string text;         // Text: CP1250 bytes, or symbol-font bytes
    std::vector<int> points;
    Rgb color;
    bool dotted{};            // Polyline: PS_DOT pen
    bool filled{};            // Ellipse
    Rgb fill;                 // Ellipse
};

struct MathBox {
    int width{}, height{}, up{};  // W, H, U of docs/render.md#boxes
};

// The preparation pass of a $...$ segment (without the dollars).
std::string math_prepare(const std::string& segment);

// Lays out a $...$ segment at (x, y). Appends drawing operations when ops is not null.
// small_scripts false uses the base font for scripts too, as pictures do.
MathBox layout_math(const std::string& segment, int x, int y, const FontMetrics& m, Rgb color,
                    std::vector<DrawOp>* ops, bool small_scripts = true);

// Lays out one text line with its top at y and left margin x, as TextPage_Paint does.
// Returns the line's height (the distance to the next line's top).
int layout_text_line(const std::string& line, int x, int y, const FontMetrics& m, Rgb color,
                     std::vector<DrawOp>* ops);

// One operation per line, for dumps and tests.
std::string describe(const DrawOp& op);

}  // namespace pit
