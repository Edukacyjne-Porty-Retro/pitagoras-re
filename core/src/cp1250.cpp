#include "pit/cp1250.hpp"

#include <array>

namespace pit {

namespace {

const char* const high_half[128] = {
#include "cp1250_table.inc"
};

} // namespace

bool cp1250_defined(std::uint8_t b)
{
    return b < 0x80 || high_half[b - 0x80][0] != '\0';
}

std::string_view cp1250_char(std::uint8_t b)
{
    static constexpr auto ascii = [] {
        std::array<char, 128> a{};
        for (std::size_t i = 0; i < a.size(); ++i)
            a[i] = static_cast<char>(i);
        return a;
    }();
    if (b < 0x80)
        return std::string_view(&ascii[b], 1);
    return high_half[b - 0x80];
}

std::string cp1250_to_utf8(ByteView text)
{
    std::string out;
    out.reserve(text.size());
    for (std::uint8_t b : text) {
        if (b < 0x80)
            out.push_back(static_cast<char>(b));
        else if (cp1250_defined(b))
            out += high_half[b - 0x80];
        else
            out += "\xEF\xBF\xBD";
    }
    return out;
}

} // namespace pit
