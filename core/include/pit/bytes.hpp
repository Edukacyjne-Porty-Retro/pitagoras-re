#pragma once

// Bounds-checked little-endian reads. All input is untrusted (decades-old data, possibly damaged):
// every read checks its range and throws FormatError instead of reading out of bounds.

#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

namespace pit {

using Bytes = std::vector<std::uint8_t>;
using ByteView = std::span<const std::uint8_t>;

struct FormatError : std::runtime_error {
    using std::runtime_error::runtime_error;
};

std::uint16_t read_u16(ByteView d, std::size_t pos);
std::uint32_t read_u32(ByteView d, std::size_t pos);
std::int32_t read_i32(ByteView d, std::size_t pos);
std::int16_t read_i16(ByteView d, std::size_t pos);

// The sub-range [pos, pos + len), or FormatError if it is not inside d.
ByteView slice(ByteView d, std::size_t pos, std::size_t len);

// FNV-1a, 64 bit: the content hash used in dumps.
std::uint64_t fnv1a64(ByteView d);
std::string fnv1a64_hex(ByteView d);

// Read a whole file; throws std::runtime_error on I/O failure.
Bytes read_file(const std::string& path);

} // namespace pit
