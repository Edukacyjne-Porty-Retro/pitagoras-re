#include "pit/bytes.hpp"

#include <cstdio>
#include <fstream>
#include <iterator>

namespace pit {

namespace {

void need(ByteView d, std::size_t pos, std::size_t len, const char* what)
{
    if (pos > d.size() || len > d.size() - pos)
        throw FormatError(std::string(what) + " at " + std::to_string(pos) + " beyond end " + std::to_string(d.size()));
}

} // namespace

std::uint16_t read_u16(ByteView d, std::size_t pos)
{
    need(d, pos, 2, "u16");
    return static_cast<std::uint16_t>(d[pos] | (d[pos + 1] << 8));
}

std::uint32_t read_u32(ByteView d, std::size_t pos)
{
    need(d, pos, 4, "u32");
    return static_cast<std::uint32_t>(d[pos]) | (static_cast<std::uint32_t>(d[pos + 1]) << 8)
         | (static_cast<std::uint32_t>(d[pos + 2]) << 16) | (static_cast<std::uint32_t>(d[pos + 3]) << 24);
}

std::int32_t read_i32(ByteView d, std::size_t pos)
{
    need(d, pos, 4, "i32");
    return static_cast<std::int32_t>(read_u32(d, pos));
}

std::int16_t read_i16(ByteView d, std::size_t pos)
{
    need(d, pos, 2, "i16");
    return static_cast<std::int16_t>(read_u16(d, pos));
}

ByteView slice(ByteView d, std::size_t pos, std::size_t len)
{
    need(d, pos, len, "range");
    return d.subspan(pos, len);
}

std::uint64_t fnv1a64(ByteView d)
{
    std::uint64_t h = 0xCBF29CE484222325ULL;
    for (std::uint8_t b : d) {
        h ^= b;
        h *= 0x100000001B3ULL;
    }
    return h;
}

std::string fnv1a64_hex(ByteView d)
{
    char buf[17];
    std::snprintf(buf, sizeof buf, "%016llx", static_cast<unsigned long long>(fnv1a64(d)));
    return buf;
}

Bytes read_file(const std::string& path)
{
    std::ifstream f(path, std::ios::binary);
    if (!f)
        throw std::runtime_error("cannot open " + path);
    return Bytes(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
}

} // namespace pit
