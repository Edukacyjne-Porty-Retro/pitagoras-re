#pragma once

// Canonical dump (docs/formats.md#canonical-dump): a deterministic text form of every file, used to
// prove that this reader and the Python reference reader (tools/pitfmt.py) agree byte for byte.

#include "pit/bytes.hpp"

#include <string>
#include <vector>

namespace pit {

inline constexpr int dump_version = 1;

// Dump one file (and, for archives, every member after it). Appends lines ending in '\n'.
void dump_file(const std::string& path, ByteView data, bool in_archive, std::string& out);

// Dump a folder (recursively, sorted case-insensitively) or a single file, with the header line.
std::string dump_path(const std::string& path);

// Regular files under a folder, as '/'-separated relative paths in dump order: case-insensitive,
// then by exact bytes.
std::vector<std::string> list_folder(const std::string& folder);

// The quoting used in dumps: CP1250 text as UTF-8, '\\' and '"' escaped, control and undefined
// bytes as \xHH.
std::string dump_quote(ByteView text);

} // namespace pit
