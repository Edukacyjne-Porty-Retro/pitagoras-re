#pragma once

// The Windows System font, which Win16 draws in push buttons and in a DC that has no font selected.
// Linux and macOS have none, so the port bundles Wine's free System font for code page 1250
// (third_party/wine-fonts/vgasyse.fon, LGPL-2.1-or-later) and draws its glyph bitmaps itself:
// Qt cannot load a .fon on every platform. Written from the published NE and FNT 2.0/3.0 layouts.

#include <QColor>
#include <QString>

#include <array>
#include <cstdint>
#include <vector>

class QPainter;

class SystemFont {
public:
    // The bundled font; an empty font (every width 0) when it cannot be read.
    static const SystemFont& instance();

    int height() const { return height_; }
    int ascent() const { return ascent_; }
    int width(const QString& text) const;
    // The first inked row of 'H' (a capital's top), and the first inked column of c's glyph.
    int capitalTop() const;
    int inkLeft(QChar c) const;
    // Draws text with its cell's top-left corner at x, top; transparent background.
    void draw(QPainter& p, int x, int top, const QString& text, const QColor& color) const;

    // Reads an FNT resource (version 2.0 or 3.0); false when it is damaged.
    bool load(const std::uint8_t* data, std::size_t size);

private:
    struct Glyph {
        int width = 0;
        std::vector<std::uint8_t> rows;  // height × ceil(width / 8) bytes, rows top to bottom
    };
    const Glyph* glyph(std::uint8_t c) const;
    int height_ = 0, ascent_ = 0;
    int first_ = 0, last_ = -1, default_ = 0;
    std::vector<Glyph> glyphs_;
};

// CP1250 bytes for a string; characters outside the code page become '?'.
std::vector<std::uint8_t> toCodePage1250(const QString& text);
