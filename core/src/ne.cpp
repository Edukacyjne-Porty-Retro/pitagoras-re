// Win16 (NE) resources (docs/formats.md#executables).

#include "pit/ne.hpp"

#include <cctype>

namespace pit {

namespace {

std::uint8_t read_u8(ByteView d, std::size_t pos)
{
    if (pos >= d.size())
        throw FormatError("u8 at " + std::to_string(pos) + " beyond end " + std::to_string(d.size()));
    return d[pos];
}

// A NUL-terminated string at pos; pos moves past the NUL.
Bytes cstr(ByteView d, std::size_t& pos)
{
    std::size_t end = pos;
    while (end < d.size() && d[end] != 0)
        ++end;
    if (end >= d.size())
        throw FormatError("string at " + std::to_string(pos) + " not terminated");
    Bytes s(d.begin() + static_cast<std::ptrdiff_t>(pos), d.begin() + static_cast<std::ptrdiff_t>(end));
    pos = end + 1;
    return s;
}

Bytes pascal_name(ByteView d, std::size_t pos)
{
    const std::uint8_t n = read_u8(d, pos);
    const ByteView s = slice(d, pos + 1, n);
    return Bytes(s.begin(), s.end());
}

void parse_menu_level(ByteView d, std::size_t& pos, int depth, std::vector<MenuItem>& out)
{
    if (depth > 16)
        throw FormatError("menu nested deeper than 16");
    for (;;) {
        MenuItem item;
        item.flags = read_u16(d, pos);
        pos += 2;
        if (!(item.flags & 0x10)) {
            item.id = read_u16(d, pos);
            pos += 2;
        }
        item.text = cstr(d, pos);
        if (item.flags & 0x10)
            parse_menu_level(d, pos, depth + 1, item.children);
        const bool end = item.flags & 0x80;
        out.push_back(std::move(item));
        if (end)
            return;
    }
}

NameOrId name_or_id(ByteView d, std::size_t& pos)
{
    NameOrId v;
    const std::uint8_t b = read_u8(d, pos);
    if (b == 0xFF) {
        v.id = read_u16(d, pos + 1);
        pos += 3;
    } else {
        v.text = cstr(d, pos);
    }
    return v;
}

}  // namespace

MzHeader parse_mz(ByteView d)
{
    if (d.size() < 2 || d[0] != 'M' || d[1] != 'Z')
        throw FormatError("no MZ signature");
    MzHeader h;
    h.lfanew = read_u32(d, 0x3c);
    const ByteView sig = slice(d, h.lfanew, 2);
    h.signature.assign(sig.begin(), sig.end());
    return h;
}

NeModule parse_ne(ByteView d)
{
    const MzHeader mz = parse_mz(d);
    if (mz.signature != Bytes{'N', 'E'})
        throw FormatError("not an NE executable");
    NeModule m;
    m.lfanew = mz.lfanew;
    const std::uint16_t rsrc = read_u16(d, m.lfanew + 0x24), resident = read_u16(d, m.lfanew + 0x26);
    m.resource_table = m.lfanew + rsrc;
    if (rsrc == resident)
        return m;  // no resource table
    m.align_shift = read_u16(d, m.resource_table);
    if (m.align_shift > 15)
        throw FormatError("align shift " + std::to_string(m.align_shift) + " above 15");
    std::size_t pos = m.resource_table + 2;
    for (;;) {
        const std::uint16_t type = read_u16(d, pos);
        if (type == 0)
            break;
        const std::uint16_t count = read_u16(d, pos + 2);
        pos += 8;
        Bytes type_name;
        if (!(type & 0x8000))
            type_name = pascal_name(d, m.resource_table + type);
        for (std::uint16_t i = 0; i < count; ++i, pos += 12) {
            NeResource r;
            r.type_id = type;
            r.type_name = type_name;
            r.offset = std::uint32_t{read_u16(d, pos)} << m.align_shift;
            r.length = std::uint32_t{read_u16(d, pos + 2)} << m.align_shift;
            r.flags = read_u16(d, pos + 4);
            r.name_id = read_u16(d, pos + 6);
            if (!(r.name_id & 0x8000))
                r.name = pascal_name(d, m.resource_table + r.name_id);
            m.resources.push_back(std::move(r));
        }
    }
    return m;
}

ByteView ne_resource_data(ByteView d, const NeResource& r)
{
    if (std::size_t{r.offset} + r.length > d.size())
        throw FormatError("resource data at " + std::to_string(r.offset) + " length " + std::to_string(r.length)
                          + " beyond end " + std::to_string(d.size()));
    return d.subspan(r.offset, r.length);
}

const char* ne_type_name(std::uint16_t type_id)
{
    switch (type_id & 0x7FFF) {
    case 1: return "CURSOR";
    case 2: return "BITMAP";
    case 3: return "ICON";
    case 4: return "MENU";
    case 5: return "DIALOG";
    case 6: return "STRING";
    case 7: return "FONTDIR";
    case 8: return "FONT";
    case 9: return "ACCELERATOR";
    case 10: return "RCDATA";
    case 12: return "GROUP_CURSOR";
    case 14: return "GROUP_ICON";
    case 16: return "VERSION";
    default: return "";
    }
}

const NeResource* ne_find(const NeModule& m, std::uint16_t type, const std::string& name)
{
    for (const auto& r : m.resources) {
        if (r.type_id != (type | 0x8000))
            continue;
        if (!name.empty() && name[0] == '#') {
            if ((r.name_id & 0x8000) && std::to_string(r.name_id & 0x7FFF) == name.substr(1))
                return &r;
            continue;
        }
        if ((r.name_id & 0x8000) || r.name.size() != name.size())
            continue;
        bool same = true;
        for (std::size_t i = 0; i < name.size() && same; ++i)
            same = std::toupper(r.name[i]) == std::toupper(static_cast<unsigned char>(name[i]));
        if (same)
            return &r;
    }
    return nullptr;
}

Menu parse_menu(ByteView d)
{
    Menu m;
    m.version = read_u16(d, 0);
    m.header_offset = read_u16(d, 2);
    std::size_t pos = 4 + std::size_t{m.header_offset};
    parse_menu_level(d, pos, 0, m.items);
    m.end = pos;
    return m;
}

Dialog parse_dialog(ByteView d)
{
    Dialog g;
    g.style = read_u32(d, 0);
    const std::uint8_t count = read_u8(d, 4);
    g.x = read_i16(d, 5);
    g.y = read_i16(d, 7);
    g.cx = read_i16(d, 9);
    g.cy = read_i16(d, 11);
    std::size_t pos = 13;
    g.menu = name_or_id(d, pos);
    g.class_name = cstr(d, pos);
    g.caption = cstr(d, pos);
    if (g.style & 0x40) {
        g.point_size = read_u16(d, pos);
        pos += 2;
        g.face = cstr(d, pos);
    }
    for (std::uint8_t i = 0; i < count; ++i) {
        DialogItem it;
        it.x = read_i16(d, pos);
        it.y = read_i16(d, pos + 2);
        it.cx = read_i16(d, pos + 4);
        it.cy = read_i16(d, pos + 6);
        it.id = read_u16(d, pos + 8);
        it.style = read_u32(d, pos + 10);
        pos += 14;
        const std::uint8_t c = read_u8(d, pos);
        if (c & 0x80) {
            it.class_code = c;
            ++pos;
        } else {
            it.class_name = cstr(d, pos);
        }
        it.text = name_or_id(d, pos);
        const std::uint8_t n = read_u8(d, pos);
        const ByteView extra = slice(d, pos + 1, n);
        it.extra.assign(extra.begin(), extra.end());
        pos += 1 + std::size_t{n};
        g.items.push_back(std::move(it));
    }
    g.end = pos;
    return g;
}

std::vector<TableString> parse_string_block(ByteView d, std::uint16_t block)
{
    std::vector<TableString> out;
    if (block == 0)
        throw FormatError("string block 0");
    std::size_t pos = 0;
    for (std::uint32_t i = 0; i < 16; ++i) {
        const std::uint8_t n = read_u8(d, pos);
        const ByteView s = slice(d, pos + 1, n);
        if (n)
            out.push_back({(std::uint32_t{block} - 1) * 16 + i, Bytes(s.begin(), s.end())});
        pos += 1 + std::size_t{n};
    }
    return out;
}

}  // namespace pit
