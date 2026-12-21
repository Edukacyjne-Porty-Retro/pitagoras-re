#pragma once

// Windows BMP files with a 40-byte BITMAPINFOHEADER (docs/formats.md#bmp). The pixel data is located
// the way the EXE's loader does it (Bmp_LoadFromFile, 1088:0169): no colour table for 24 bpp, else
// 2^bpp entries, and the pixels right after the table. bfOffBits and biClrUsed are not used (the
// 24-bit backgrounds set biClrUsed = 2^24).

#include "pit/bytes.hpp"

namespace pit {

struct Bmp {
    // BITMAPFILEHEADER
    std::uint32_t file_size{};
    std::uint16_t reserved1{}, reserved2{};
    std::uint32_t off_bits{};
    // BITMAPINFOHEADER
    std::uint32_t info_size{};
    std::int32_t width{}, height{};  // height > 0: rows stored bottom-up
    std::uint16_t planes{}, bpp{};
    std::uint32_t compression{}, image_size{};
    std::int32_t x_ppm{}, y_ppm{};
    std::uint32_t clr_used{}, clr_important{};
    // Located like the EXE does
    std::size_t palette_count{};
    ByteView palette;   // palette_count × 4 bytes (B, G, R, 0)
    std::size_t stride{};
    ByteView pixels;    // stride × |height| bytes
    std::size_t pixels_offset{};
};

// Header fields only; throws FormatError if the headers are cut short or not a BMP.
Bmp parse_bmp_headers(ByteView d);

// Headers plus palette and pixel ranges; throws FormatError for compressed BMPs or short data.
Bmp parse_bmp(ByteView d);

} // namespace pit
