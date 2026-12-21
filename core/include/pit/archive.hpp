#pragma once

// The two archive containers (docs/formats.md#archives): *.RES ("\x01BRF\x01") and *.BNK,
// CONTROL.DAT ("GTSYS"). Same layout: 5-byte magic, u16 count, then per entry a short-string name,
// u32 offset and u32 size. Offsets count from byte 5 (ResArchive_Open, 10c0:0588).

#include "pit/bytes.hpp"

#include <string>
#include <vector>

namespace pit {

struct ArchiveEntry {
    Bytes name;              // CP1250, as stored (case varies)
    std::uint32_t offset{};  // as stored; the data starts at offset + archive_base
    std::uint32_t size{};
    ByteView data;           // the member's bytes inside the archive
};

struct Archive {
    std::string magic;       // "BRF" or "GTSYS"
    std::uint16_t count{};
    std::size_t dir_end{};   // first byte after the directory
    std::vector<ArchiveEntry> entries;
};

inline constexpr std::size_t archive_base = 5;
inline constexpr std::uint16_t archive_max_entries = 0x3FF;

// The magic name, or an empty string if d does not start with an archive magic.
std::string archive_magic(ByteView d);

// Parses the directory. Throws FormatError if any entry lies outside d.
Archive parse_archive(ByteView d);

} // namespace pit
