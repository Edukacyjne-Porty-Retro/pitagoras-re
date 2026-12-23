#pragma once

// WinHelp files (PIT.HLP): the container, |SYSTEM, the context and title indexes, fonts, Hall
// phrases, the topic text with its formatting commands, and the pictures (docs/help.md#pithlp).
// The layout follows M. Winterhoff's helpfile.txt (helpdeco). Parsing stops at the first damage
// and keeps what was read before it, in reading order, so that the dump can show it.

#include "pit/bytes.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace pit {

struct HelpInternalFile {
    Bytes name;
    std::uint32_t offset{}, reserved{}, used{};
    std::uint8_t flags{};
    Bytes data;
};

struct HelpSystemRecord {
    std::uint16_t type{};
    Bytes data;
};

struct HelpFontDescriptor {
    std::uint8_t attributes{}, half_points{}, family{};
    std::uint16_t face{};
    std::array<std::uint8_t, 3> fg{}, bg{};
};

// The settings that open a paragraph of a text record.
struct HelpParagraph {
    std::optional<int> column;  // table records only
    std::uint8_t unknown1{}, unknown2{};
    std::uint16_t id{}, bits{};
    long long extra{};
    int above{}, below{}, lines{}, left{}, right{}, first{};
    std::uint8_t border{};
    std::int16_t border_width{};
    std::vector<std::pair<int, int>> tabs;  // position, type (-1: none given)
};

struct HelpHotspot {
    std::array<std::uint8_t, 3> kind{};
    std::uint16_t x{}, y{}, w{}, h{};
    std::uint32_t value{};
    Bytes name, target;
};

// One element of a text record, in order: a paragraph's settings, a string, or a command.
struct HelpItem {
    enum class Kind {
        Paragraph, Text, Vfld, Dtype, Font, LineBreak, ParEnd, Tab, HotspotEnd, NbSpace, NbHyphen,
        Picture, Macro, Jump, External,
    };
    Kind kind{};
    HelpParagraph paragraph;  // Paragraph
    Bytes text;               // Text, Macro, Picture (object text)
    long long value{};        // Vfld, Dtype, Font, Picture (reference)
    std::uint8_t code{};      // Macro, Jump, External: the command byte
    // Picture
    char align{};             // 'c', 'l' or 'r'
    std::uint8_t picture_type{};
    int hotspots{};
    enum class Body { Reference, Embedded, Object, Other } body{};
    Bytes data;               // Embedded and Other: the bytes
    std::array<std::int16_t, 3> object{};
    // Jump, External
    std::uint32_t topic{};
    std::uint8_t external_type{};
    std::optional<int> window;
    std::optional<Bytes> file, window_name;
};

struct HelpLink {
    long long pos{};
    std::int32_t block_size{}, text_len{}, prev{}, next{}, data1{};
    std::uint8_t type{};
    // type 2, the topic header
    bool hc31{};
    std::int32_t topic_block_size{}, number{}, hc30_prev{}, hc30_next{};
    std::uint32_t back{}, forward{}, nonscroll{}, scroll{}, next_topic{};
    Bytes title;
    std::vector<Bytes> macros;
    // types 0x20 and 0x23, text and tables
    long long topic_size{};
    int topic_length{};
    bool table{};
    std::uint8_t columns{}, table_type{};
    std::int16_t min_width{};
    std::vector<std::pair<std::int16_t, std::int16_t>> widths;  // gap, width
    std::vector<HelpItem> items;
    // other types
    Bytes data1_bytes, data2_bytes;
};

struct HelpTopicBlock {
    std::int32_t last_link{}, first_link{}, last_header{};
    std::size_t stored{}, expanded{};
};

struct HelpPicture {
    std::uint8_t type{}, packing{};
    // bitmaps (types 5 and 6)
    long long xdpi{}, ydpi{}, planes{}, bits{}, width{}, height{}, colors_used{}, important{};
    Bytes palette;  // 4 bytes per colour (blue, green, red, 0)
    // metafiles (type 8)
    long long mode{}, decompressed{};
    std::uint16_t meta_width{}, meta_height{};
    long long data_size{};
    Bytes pixels;   // unpacked: bitmap rows bottom-up, or the metafile
    std::vector<HelpHotspot> hotspots;
};

struct HelpPictureFile {
    Bytes name;
    std::uint16_t magic{}, count{};
    std::vector<HelpPicture> pictures;
};

struct HelpFile {
    bool has_header{};
    std::uint32_t directory{}, size{};
    std::int32_t free{};
    std::vector<HelpInternalFile> files;

    bool has_system{};
    std::uint16_t minor{21}, major{}, flags{};
    std::uint32_t date{};
    std::optional<Bytes> title;  // help compiler 3.0
    std::vector<HelpSystemRecord> records;
    std::size_t system_trailing{};

    std::vector<std::pair<std::int32_t, std::uint32_t>> contexts;  // hash, topic offset
    std::vector<std::pair<std::uint32_t, Bytes>> titles;           // topic offset, title
    std::vector<std::pair<std::int32_t, std::uint32_t>> ctxomap;

    bool has_font{}, font_new{};
    std::uint16_t font_faces{}, font_descriptors{}, face_offset{}, descriptor_offset{};
    std::vector<Bytes> faces;
    std::vector<HelpFontDescriptor> fonts;

    bool has_phrases{}, phrases_old{};
    std::int32_t phrase_count{}, phrase_compressed{}, phrase_image_size{}, phrase_image_compressed{};
    int phrase_bits{};
    std::vector<Bytes> phrases;

    std::vector<HelpTopicBlock> blocks;
    std::vector<HelpLink> links;
    std::vector<HelpPictureFile> pictures;

    std::string error;  // empty when the whole file was read

    const HelpInternalFile* file(std::string_view name) const;
    const HelpPicture* picture(int number) const;  // |bmN's first picture
};

inline constexpr std::array<std::uint8_t, 4> help_magic{0x3F, 0x5F, 0x03, 0x00};

HelpFile parse_help(ByteView d);

// The hash of a context string as |CONTEXT stores it (case-insensitive).
std::int32_t help_hash(std::string_view context);

// WinHelp's LZ77; limit < 0 for none.
Bytes help_lz77(ByteView src, long long limit = -1);

} // namespace pit
