#pragma once

// Resources of a Win16 (NE) executable: the resource table, and the menu, dialog, string-table and
// bitmap templates (docs/formats.md#executables). Written from the published NE and Win16 resource
// layouts. The Python twin is tools/pitfmt.py; both print identical dumps.

#include "pit/bytes.hpp"

#include <optional>
#include <string>
#include <vector>

namespace pit {

struct NeResource {
    std::uint16_t type_id{};  // high bit set: an integer type; else the type is type_name
    Bytes type_name;
    std::uint16_t name_id{};  // high bit set: an integer name; else the name is name
    Bytes name;
    std::uint32_t offset{}, length{};  // in bytes, from the start of the file
    std::uint16_t flags{};
};

struct NeModule {
    std::uint32_t lfanew{};          // offset of the NE header
    std::uint32_t resource_table{};  // offset of the resource table, from the start of the file
    std::uint16_t align_shift{};
    std::vector<NeResource> resources;
};

// The "MZ" signature and the offset at 0x3c; the signature found there ("NE", "PE", ...).
struct MzHeader {
    std::uint32_t lfanew{};
    Bytes signature;  // two bytes
};
MzHeader parse_mz(ByteView d);

// Throws FormatError when the file is no NE executable or its resource table is damaged.
NeModule parse_ne(ByteView d);

// The resource's bytes; FormatError when they reach past the end of the file.
ByteView ne_resource_data(ByteView d, const NeResource& r);

// RT_* integer types by name ("BITMAP", "MENU", ...), or "" when unknown.
const char* ne_type_name(std::uint16_t type_id);

// Find a resource by integer type (RT_BITMAP = 2, ...) and name (case-insensitive) or "#id".
const NeResource* ne_find(const NeModule& m, std::uint16_t type, const std::string& name);

// --- templates ----------------------------------------------------------------------------------

struct MenuItem {
    std::uint16_t flags{};  // MF_POPUP 0x10, MF_END 0x80, ...
    std::uint16_t id{};     // not for popups
    Bytes text;
    std::vector<MenuItem> children;
};
struct Menu {
    std::uint16_t version{}, header_offset{};
    std::vector<MenuItem> items;
    std::size_t end{};  // first byte after the template
};
Menu parse_menu(ByteView d);

// A string or an ordinal, as dialog templates store menu names, classes and texts.
struct NameOrId {
    std::optional<std::uint16_t> id;
    Bytes text;
};

struct DialogItem {
    std::int16_t x{}, y{}, cx{}, cy{};
    std::uint16_t id{};
    std::uint32_t style{};
    std::optional<std::uint8_t> class_code;  // 0x80 button ... 0x85 combo box
    Bytes class_name;                        // when class_code is empty
    NameOrId text;
    Bytes extra;
};
struct Dialog {
    std::uint32_t style{};
    std::int16_t x{}, y{}, cx{}, cy{};
    NameOrId menu;
    Bytes class_name, caption;
    std::optional<std::uint16_t> point_size;  // with DS_SETFONT (0x40)
    Bytes face;
    std::vector<DialogItem> items;
    std::size_t end{};
};
Dialog parse_dialog(ByteView d);

// One string-table block: the strings of ids (block - 1) * 16 ... + 15 that are not empty.
struct TableString {
    std::uint32_t id{};
    Bytes text;
};
std::vector<TableString> parse_string_block(ByteView d, std::uint16_t block);

}  // namespace pit
