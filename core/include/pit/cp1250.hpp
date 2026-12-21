#pragma once

// Windows-1250 (Central European), the codepage of all text in Pitagoras 2000.
// Qt 6's converter needs ICU for it, so the port carries its own table.

#include "pit/bytes.hpp"

#include <string>
#include <string_view>

namespace pit {

// False for the five bytes CP1250 leaves undefined (0x81, 0x83, 0x88, 0x90, 0x98).
bool cp1250_defined(std::uint8_t b);

// UTF-8 for one byte; empty for undefined bytes.
std::string_view cp1250_char(std::uint8_t b);

// UTF-8 for a whole string; undefined bytes become U+FFFD.
std::string cp1250_to_utf8(ByteView text);

} // namespace pit
