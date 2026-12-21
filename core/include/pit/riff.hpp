#pragma once

// RIFF containers: WAV sounds and the uncompressed AVI animations (docs/formats.md#riff).
// The walker reports the structure as it is, including the damage found on the disc: a RIFF size
// beyond the end of the file, a missing pad byte after an odd-sized chunk, padding after the RIFF.

#include "pit/bytes.hpp"

#include <array>
#include <vector>

namespace pit {

struct RiffEvent {
    enum class Kind {
        List,          // RIFF or LIST header: id, at, size, list_type
        Chunk,         // leaf chunk: id, at, size, body
        Short,         // fewer than 8 bytes left in the parent: at, size = bytes left
        Overrun,       // the chunk's size runs past its parent: id, at, size = stored size, available
        PadMissing,    // odd-sized chunk at the very end of its parent, no pad byte
    };
    Kind kind{};
    int depth{};
    std::array<std::uint8_t, 4> id{};
    std::array<std::uint8_t, 4> list_type{};
    std::size_t at{};
    std::size_t size{};
    std::size_t available{};
    ByteView body;
};

struct Riff {
    std::array<std::uint8_t, 4> form{};     // "WAVE" or "AVI "
    std::uint32_t riff_size{};              // as stored
    std::size_t size_beyond_file{};         // bytes the stored size claims past the end of the file
    std::vector<RiffEvent> events;          // depth-first, children after their LIST
    ByteView trailing;                      // bytes after the RIFF chunk
};

Riff parse_riff(ByteView d);

} // namespace pit
