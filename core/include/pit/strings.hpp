#pragma once

// Short-string streams (docs/formats.md#short-string-streams): a sequence of Pascal strings, each a
// length byte followed by that many bytes. Plain in all .DAT/.WRD/.LST files and ending with "/E/";
// XOR 0x04 on every text byte in .EXF exercises and ending with ":E" (10c0:018e and 10c0:00ea).

#include "pit/bytes.hpp"

#include <vector>

namespace pit {

inline constexpr std::uint8_t exf_xor_key = 0x04;

// Every record, decoded with key (0 = plain). Throws FormatError if the last record is cut short.
std::vector<Bytes> parse_strings(ByteView d, std::uint8_t key = 0);

} // namespace pit
