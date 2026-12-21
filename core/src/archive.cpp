#include "pit/archive.hpp"

#include <cstring>

namespace pit {

std::string archive_magic(ByteView d)
{
    if (d.size() >= 5 && std::memcmp(d.data(), "\x01" "BRF" "\x01", 5) == 0)
        return "BRF";
    if (d.size() >= 5 && std::memcmp(d.data(), "GTSYS", 5) == 0)
        return "GTSYS";
    return {};
}

Archive parse_archive(ByteView d)
{
    Archive a;
    a.magic = archive_magic(d);
    if (a.magic.empty())
        throw FormatError("not an archive");
    a.count = read_u16(d, 5);
    if (a.count > archive_max_entries)
        throw FormatError("entry count " + std::to_string(a.count) + " above " + std::to_string(archive_max_entries));
    std::size_t p = 7;
    for (unsigned i = 0; i < a.count; ++i) {
        if (p >= d.size())
            throw FormatError("directory beyond end");
        const std::size_t n = d[p];
        if (p + 1 + n > d.size())
            throw FormatError("entry name beyond end");
        ArchiveEntry e;
        e.name.assign(d.begin() + static_cast<std::ptrdiff_t>(p + 1), d.begin() + static_cast<std::ptrdiff_t>(p + 1 + n));
        p += 1 + n;
        e.offset = read_u32(d, p);
        e.size = read_u32(d, p + 4);
        p += 8;
        const std::size_t start = std::size_t{e.offset} + archive_base;
        if (start > d.size() || e.size > d.size() - start)
            throw FormatError("entry " + std::to_string(i) + " beyond end");
        e.data = d.subspan(start, e.size);
        a.entries.push_back(std::move(e));
    }
    a.dir_end = p;
    return a;
}

} // namespace pit
