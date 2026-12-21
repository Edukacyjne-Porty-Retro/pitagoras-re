#include "pit/bmp.hpp"

#include <cstdlib>
#include <string>

namespace pit {

Bmp parse_bmp_headers(ByteView d)
{
    if (d.size() < 2 || d[0] != 'B' || d[1] != 'M')
        throw FormatError("not a BMP");
    Bmp b;
    b.file_size = read_u32(d, 2);
    b.reserved1 = read_u16(d, 6);
    b.reserved2 = read_u16(d, 8);
    b.off_bits = read_u32(d, 10);
    b.info_size = read_u32(d, 14);
    if (b.info_size != 40)
        throw FormatError("unsupported info header size " + std::to_string(b.info_size));
    b.width = read_i32(d, 18);
    b.height = read_i32(d, 22);
    b.planes = read_u16(d, 26);
    b.bpp = read_u16(d, 28);
    b.compression = read_u32(d, 30);
    b.image_size = read_u32(d, 34);
    b.x_ppm = read_i32(d, 38);
    b.y_ppm = read_i32(d, 42);
    b.clr_used = read_u32(d, 46);
    b.clr_important = read_u32(d, 50);
    return b;
}

Bmp parse_bmp(ByteView d)
{
    Bmp b = parse_bmp_headers(d);
    if (b.bpp == 0 || b.bpp > 32)
        throw FormatError("unsupported bit depth " + std::to_string(b.bpp));
    if (b.compression != 0)
        throw FormatError("unsupported compression " + std::to_string(b.compression));
    b.palette_count = b.bpp == 24 ? 0 : std::size_t{1} << b.bpp;
    b.pixels_offset = 54 + 4 * b.palette_count;
    if (b.pixels_offset > d.size())
        throw FormatError("palette beyond end");
    b.palette = d.subspan(54, 4 * b.palette_count);
    const auto w = static_cast<std::size_t>(std::llabs(static_cast<long long>(b.width)));
    const auto h = static_cast<std::size_t>(std::llabs(static_cast<long long>(b.height)));
    b.stride = (w * b.bpp + 31) / 32 * 4;
    const std::size_t size = b.stride * h;
    if (b.pixels_offset > d.size() || size > d.size() - b.pixels_offset)
        throw FormatError("pixels beyond end");
    b.pixels = d.subspan(b.pixels_offset, size);
    return b;
}

} // namespace pit
