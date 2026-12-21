#include "pit/strings.hpp"

#include <string>

namespace pit {

std::vector<Bytes> parse_strings(ByteView d, std::uint8_t key)
{
    std::vector<Bytes> recs;
    std::size_t p = 0;
    while (p < d.size()) {
        const std::size_t n = d[p];
        if (p + 1 + n > d.size())
            throw FormatError("string at " + std::to_string(p) + " (length " + std::to_string(n) + ") beyond end "
                              + std::to_string(d.size()));
        Bytes s(d.begin() + static_cast<std::ptrdiff_t>(p + 1), d.begin() + static_cast<std::ptrdiff_t>(p + 1 + n));
        if (key != 0)
            for (auto& b : s)
                b ^= key;
        recs.push_back(std::move(s));
        p += 1 + n;
    }
    return recs;
}

} // namespace pit
