#pragma once

// Paints the core's layout operations (pit/mathlayout.hpp) with Qt, using fonts sized to the
// original's GDI cells (docs/render.md#fonts).

#include "pit/mathlayout.hpp"

#include <QFont>
#include <QImage>
#include <QFontMetrics>
#include <QString>

#include <array>
#include <functional>
#include <vector>

class QPainter;

class PageFonts final : public pit::FontMetrics {
public:
    // dataFolder: the original's folder, for PIT-SMB.TTF (PitagorasSymbol).
    explicit PageFonts(const QString& dataFolder);

    int height(pit::FontId f) const override;
    int width(pit::FontId f, unsigned char c) const override;

    const QFont& font(pit::FontId f) const { return fonts_[index(f)]; }
    int ascent(pit::FontId f) const { return ascent_[index(f)]; }  // baseline below the cell top
    bool symbolLoaded() const { return symbolLoaded_; }

    // The Unicode text of bytes drawn in font f.
    static QString decode(pit::FontId f, const std::string& bytes);

private:
    static std::size_t index(pit::FontId f) { return static_cast<std::size_t>(f); }
    std::array<QFont, 3> fonts_;
    std::array<int, 3> cell_{16, 14, 19};
    std::array<int, 3> ascent_{};
    std::array<std::array<int, 256>, 3> widths_{};
    bool symbolLoaded_ = false;
};

// bitmaps: draws Bitmap operations (the answer field's yes/no pictures); none skips them.
void paintOps(QPainter& p, const PageFonts& fonts, const std::vector<pit::DrawOp>& ops,
              const std::function<QImage(const QString&)>& bitmaps = {});
