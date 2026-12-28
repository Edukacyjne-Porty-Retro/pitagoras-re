#include "pit/dump.hpp"

#include "pit/archive.hpp"
#include "pit/bmp.hpp"
#include "pit/cp1250.hpp"
#include "pit/help.hpp"
#include "pit/ne.hpp"
#include "pit/riff.hpp"
#include "pit/strings.hpp"

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <map>
#include <string_view>
#include <vector>

namespace fs = std::filesystem;

namespace pit {

namespace {

using namespace std::string_literals;

std::string num(long long v)
{
    return std::to_string(v);
}

std::string unum(unsigned long long v)
{
    return std::to_string(v);
}

ByteView view(const std::string& s)
{
    return {reinterpret_cast<const std::uint8_t*>(s.data()), s.size()};
}

ByteView view(const Bytes& b)
{
    return {b.data(), b.size()};
}

std::string quote4(const std::array<std::uint8_t, 4>& a)
{
    return dump_quote(ByteView(a.data(), a.size()));
}

std::string upper(std::string s)
{
    for (auto& c : s)
        if (c >= 'a' && c <= 'z')
            c = static_cast<char>(c - 'a' + 'A');
    return s;
}

bool ends_with(const std::string& s, std::string_view suffix)
{
    return s.size() >= suffix.size() && s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}

std::string hex(ByteView d)
{
    static const char digits[] = "0123456789abcdef";
    std::string s;
    for (std::uint8_t b : d) {
        s.push_back(digits[b >> 4]);
        s.push_back(digits[b & 15]);
    }
    return s;
}

void line(std::string& out, const std::string& text)
{
    out += text;
    out += '\n';
}

// --- kinds (same table as tools/pitfmt.py kind_of) ----------------------------------------------

std::string kind_of(const std::string& name, ByteView d, bool in_archive)
{
    const std::string up = upper(name);
    if (!archive_magic(d).empty())
        return "archive";
    if (d.size() >= 4 && std::memcmp(d.data(), "RIFF", 4) == 0)
        return "riff";
    if (d.size() >= 2 && d[0] == 'B' && d[1] == 'M')
        return "bmp";
    if (d.size() >= 2 && d[0] == 'M' && d[1] == 'Z')
        return "exe";
    if (d.size() >= 4 && std::equal(help_magic.begin(), help_magic.end(), d.begin()))
        return "hlp";
    if (ends_with(up, ".EXF"))
        return "exf";
    if (in_archive || up == "PIT.LST")
        return "strings";
    if (up.size() >= 7 && up.compare(0, 3, "USR") == 0 && up.compare(up.size() - 4, 3, ".DT") == 0)
        return "results";
    if (up.size() >= 7 && up.compare(0, 3, "USR") == 0 && ends_with(up, ".TST"))
        return "tests";
    if (up == "PIT.NAM" || up == "PIT.CNT" || up == "USERLIST.PIT" || ends_with(up, ".URL"))
        return "lines";
    if (up == "BANK.CFG")
        return "text";
    if (up == "PIT.CFG" || up == "PIT.WTS" || up == "ZK.DAT" || up == "WPOS.DAT" || ends_with(up, ".TST"))
        return "bytes";
    return "opaque";
}

// --- per kind -----------------------------------------------------------------------------------

// A student's results file (docs/formats.md#student-files), field by field so that a cut file
// still shows what it holds.
void dump_results(ByteView d, std::string& out)
{
    if (d.size() < 2)
        throw FormatError("record count beyond end");
    const std::size_t n = read_u16(d, 0);
    line(out, "  results records=" + unum(n));
    std::size_t p = 2;
    for (std::size_t i = 0; i < n; ++i, p += 29) {
        if (p + 29 > d.size())
            throw FormatError("record " + unum(i) + " beyond end");
        const ByteView r = d.subspan(p, 29);
        std::string ex;
        for (std::size_t k = 0; k < 15; ++k)
            ex += (k ? "," : "") + unum(r[7 + k]);
        const unsigned minute = r[27];
        line(out, "  record " + unum(i) + " file=" + unum(read_u16(r, 0)) + " topics=" + unum(r[2]) + ","
                      + unum(r[3]) + "," + unum(r[4]) + "," + unum(r[5]) + " percent=" + unum(r[6])
                      + " exercises=" + ex + " date=" + unum(r[22]) + "." + unum(r[23]) + "."
                      + unum(read_u16(r, 24)) + " time=" + unum(r[26]) + ":" + (minute < 10 ? "0" : "")
                      + unum(minute) + " level=" + unum(r[28]));
    }
    if (p + 2 > d.size())
        throw FormatError("point count beyond end");
    const std::size_t m = read_u16(d, p);
    p += 2;
    line(out, "  progress points=" + unum(m));
    for (std::size_t i = 0; i < m; ++i, p += 5) {
        if (p + 5 > d.size())
            throw FormatError("point " + unum(i) + " beyond end");
        line(out, "  point " + unum(i) + " percent=" + unum(d[p]) + " date=" + unum(d[p + 1]) + "."
                      + unum(d[p + 2]) + "." + unum(read_u16(d, p + 3)));
    }
    if (p < d.size())
        line(out, "  results trailing len=" + unum(d.size() - p) + " fnv=" + fnv1a64_hex(d.subspan(p)));
}

// A student's test results (docs/formats.md#student-files): a count, then items of a Pascal string
// and a byte.
void dump_tests(ByteView d, std::string& out)
{
    if (d.size() < 2)
        throw FormatError("record count beyond end");
    const std::size_t n = read_u16(d, 0);
    line(out, "  tests records=" + unum(n));
    std::size_t p = 2;
    for (std::size_t i = 0; i < n; ++i) {
        if (p >= d.size() || p + 1 + d[p] + 1 > d.size())
            throw FormatError("record " + unum(i) + " beyond end");
        const std::size_t len = d[p];
        line(out, "  test " + unum(i) + " value=" + unum(d[p + 1 + len]) + " text="
                      + dump_quote(d.subspan(p + 1, len)));
        p += len + 2;
    }
    if (p < d.size())
        line(out, "  tests trailing len=" + unum(d.size() - p) + " fnv=" + fnv1a64_hex(d.subspan(p)));
}

struct Member {
    std::string path;
    ByteView data;
};

std::vector<Member> dump_archive(const std::string& path, ByteView d, std::string& out)
{
    const Archive a = parse_archive(d);
    line(out, "  archive magic=" + a.magic + " count=" + unum(a.count) + " dir_end=" + unum(a.dir_end));
    std::size_t pos = a.dir_end;
    for (std::size_t i = 0; i < a.entries.size(); ++i) {
        const auto& e = a.entries[i];
        const std::size_t start = std::size_t{e.offset} + archive_base;
        line(out, "  entry " + unum(i) + " name=" + dump_quote(view(e.name)) + " offset=" + unum(e.offset)
                      + " size=" + unum(e.size));
        if (start != pos)
            line(out, "  layout "s + (start > pos ? "gap" : "overlap") + " at=" + unum(pos)
                          + " len=" + unum(start > pos ? start - pos : pos - start));
        pos = start + e.size;
    }
    if (pos != d.size())
        line(out, "  layout trailing at=" + unum(pos) + " len=" + unum(d.size() - pos)
                      + " fnv=" + fnv1a64_hex(d.subspan(std::min(pos, d.size()))));
    std::vector<Member> members;
    for (const auto& e : a.entries)
        members.push_back({path + "/" + std::string(e.name.begin(), e.name.end()), e.data});  // raw CP1250
    return members;
}

void dump_strings(ByteView d, std::string& out, std::uint8_t key, std::string_view terminator)
{
    const auto recs = parse_strings(d, key);
    const bool term = !recs.empty()
                   && std::string_view(reinterpret_cast<const char*>(recs.back().data()), recs.back().size()) == terminator;
    line(out, "  strings count=" + unum(recs.size()) + " xor=" + unum(key) + " terminator=" + (term ? "yes" : "no"));
    for (std::size_t i = 0; i < recs.size(); ++i)
        line(out, "  s " + unum(i) + " " + dump_quote(view(recs[i])));
}

void dump_lines(ByteView d, std::string& out)
{
    std::vector<ByteView> parts;
    std::size_t start = 0;
    for (std::size_t i = 0; i + 1 < d.size();) {
        if (d[i] == '\r' && d[i + 1] == '\n') {
            parts.push_back(d.subspan(start, i - start));
            i += 2;
            start = i;
        } else {
            ++i;
        }
    }
    parts.push_back(d.subspan(start));
    const bool final = parts.back().empty();
    if (final)
        parts.pop_back();
    line(out, "  lines count=" + unum(parts.size()) + " final_crlf=" + (final ? "yes" : "no"));
    for (std::size_t i = 0; i < parts.size(); ++i)
        line(out, "  l " + unum(i) + " " + dump_quote(parts[i]));
}

void dump_bmp(ByteView d, std::string& out)
{
    const Bmp h = parse_bmp_headers(d);
    line(out, "  bmp file_size=" + unum(h.file_size) + " reserved=" + unum(h.reserved1) + "," + unum(h.reserved2)
                  + " off_bits=" + unum(h.off_bits));
    line(out, "  bmp info=" + unum(h.info_size) + " width=" + num(h.width) + " height=" + num(h.height)
                  + " planes=" + unum(h.planes) + " bpp=" + unum(h.bpp) + " compression=" + unum(h.compression)
                  + " image_size=" + unum(h.image_size) + " ppm=" + num(h.x_ppm) + "," + num(h.y_ppm)
                  + " clr_used=" + unum(h.clr_used) + " clr_important=" + unum(h.clr_important));
    const Bmp b = parse_bmp(d);
    if (b.palette_count)
        line(out, "  bmp palette count=" + unum(b.palette_count) + " fnv=" + fnv1a64_hex(b.palette));
    if (b.off_bits != b.pixels_offset)
        line(out, "  bmp off_bits_differs expected=" + unum(b.pixels_offset));
    line(out, "  bmp pixels stride=" + unum(b.stride) + " size=" + unum(b.pixels.size())
                  + " fnv=" + fnv1a64_hex(b.pixels));
    const std::size_t end = b.pixels_offset + b.pixels.size();
    if (end != d.size())
        line(out, "  bmp trailing len=" + unum(d.size() - end) + " fnv=" + fnv1a64_hex(d.subspan(end)));
}

std::string hexn(std::uint32_t v, int digits)
{
    static const char hexdigits[] = "0123456789abcdef";
    std::string s = "0x";
    for (int i = digits - 1; i >= 0; --i)
        s.push_back(hexdigits[(v >> (4 * i)) & 15]);
    return s;
}

std::string name_or_id_text(const NameOrId& v)
{
    return v.id ? "#" + unum(*v.id) : dump_quote(view(v.text));
}

void dump_menu_items(const std::vector<MenuItem>& items, int level, std::string& out)
{
    for (const auto& it : items) {
        std::string s = "    item level=" + num(level) + " flags=" + hexn(it.flags, 4);
        s += (it.flags & 0x10) ? " popup"s : " id=" + unum(it.id);
        line(out, s + " text=" + dump_quote(view(it.text)));
        dump_menu_items(it.children, level + 1, out);
    }
}

void dump_resource(ByteView d, const NeResource& r, std::string& out)
{
    const char* known = ne_type_name(r.type_id);
    const std::string type = !(r.type_id & 0x8000) ? dump_quote(view(r.type_name))
                           : *known               ? std::string(known)
                                                  : "#" + unum(r.type_id & 0x7FFF);
    const std::string name = (r.name_id & 0x8000) ? "#" + unum(r.name_id & 0x7FFF) : dump_quote(view(r.name));
    std::string head = "  res type=" + type + " name=" + name + " offset=" + unum(r.offset) + " length="
                     + unum(r.length) + " flags=" + hexn(r.flags, 4);
    ByteView b;
    try {
        b = ne_resource_data(d, r);
    } catch (const FormatError& e) {
        line(out, head);
        line(out, "    error " + dump_quote(view(std::string(e.what()))));
        return;
    }
    line(out, head + " fnv=" + fnv1a64_hex(b));
    try {
        const std::uint16_t t = (r.type_id & 0x8000) ? r.type_id & 0x7FFF : 0;
        if (t == 2) {
            // read in order, so a short header fails at the same field as in tools/pitfmt.py
            const std::uint32_t info = read_u32(b, 0);
            const std::int32_t w = read_i32(b, 4), h = read_i32(b, 8);
            const std::uint16_t planes = read_u16(b, 12), bpp = read_u16(b, 14);
            const std::uint32_t comp = read_u32(b, 16), img = read_u32(b, 20), used = read_u32(b, 32),
                                important = read_u32(b, 36);
            line(out, "    bitmap info=" + unum(info) + " width=" + num(w) + " height=" + num(h) + " planes="
                          + unum(planes) + " bpp=" + unum(bpp) + " compression=" + unum(comp) + " image_size="
                          + unum(img) + " clr_used=" + unum(used) + " clr_important=" + unum(important));
        } else if (t == 4) {
            const Menu m = parse_menu(b);
            line(out, "    menu version=" + unum(m.version) + " header_offset=" + unum(m.header_offset)
                          + " end=" + unum(m.end));
            dump_menu_items(m.items, 0, out);
        } else if (t == 5) {
            const Dialog g = parse_dialog(b);
            std::string s = "    dialog style=" + hexn(g.style, 8) + " x=" + num(g.x) + " y=" + num(g.y) + " cx="
                          + num(g.cx) + " cy=" + num(g.cy) + " menu=" + name_or_id_text(g.menu)
                          + " class=" + dump_quote(view(g.class_name)) + " caption=" + dump_quote(view(g.caption));
            if (g.point_size)
                s += " font=" + unum(*g.point_size) + "," + dump_quote(view(g.face));
            line(out, s + " items=" + unum(g.items.size()) + " end=" + unum(g.end));
            for (const auto& it : g.items)
                line(out, "    control x=" + num(it.x) + " y=" + num(it.y) + " cx=" + num(it.cx) + " cy=" + num(it.cy)
                              + " id=" + unum(it.id) + " style=" + hexn(it.style, 8) + " class="
                              + (it.class_code ? hexn(*it.class_code, 2) : dump_quote(view(it.class_name)))
                              + " text=" + name_or_id_text(it.text) + " extra=" + hex(view(it.extra)));
        } else if (t == 6 && (r.name_id & 0x8000)) {
            for (const auto& str : parse_string_block(b, r.name_id & 0x7FFF))
                line(out, "    string id=" + unum(str.id) + " text=" + dump_quote(view(str.text)));
        }
    } catch (const FormatError& e) {
        line(out, "    error " + dump_quote(view(std::string(e.what()))));
    }
}

void dump_exe(ByteView d, std::string& out)
{
    const MzHeader mz = parse_mz(d);
    line(out, "  exe lfanew=" + unum(mz.lfanew) + " signature=" + dump_quote(view(mz.signature)));
    if (mz.signature != Bytes{'N', 'E'})
        return;
    const NeModule m = parse_ne(d);
    line(out, "  ne resource_table=" + unum(m.resource_table) + " align_shift=" + unum(m.align_shift)
                  + " resources=" + unum(m.resources.size()));
    for (const auto& r : m.resources)
        dump_resource(d, r, out);
}

void decode_chunk(const RiffEvent& e, std::string& out)
{
    static const std::map<std::string, std::size_t> min_sizes = {
        {"fmt ", 16}, {"avih", 56}, {"strh", 56}, {"strf", 40}};
    const std::string id(e.id.begin(), e.id.end());
    const ByteView b = e.body;
    if (const auto it = min_sizes.find(id); it != min_sizes.end() && b.size() < it->second)
        throw FormatError("chunk " + id + " shorter than " + unum(it->second));
    if (id == "fmt ") {
        line(out, "  wav format=" + unum(read_u16(b, 0)) + " channels=" + unum(read_u16(b, 2))
                      + " rate=" + unum(read_u32(b, 4)) + " avg_bytes=" + unum(read_u32(b, 8))
                      + " align=" + unum(read_u16(b, 12)) + " bits=" + unum(read_u16(b, 14))
                      + " extra=" + unum(b.size() - 16));
    } else if (id == "avih") {
        static const char* const names[] = {"us_per_frame", "max_bytes_per_sec", "padding", "flags",
                                            "total_frames", "initial_frames", "streams", "buffer",
                                            "width", "height"};
        std::string s = "  avih";
        for (std::size_t i = 0; i < 10; ++i)
            s += " "s + names[i] + "=" + unum(read_u32(b, 4 * i));
        s += " reserved=" + unum(read_u32(b, 40)) + "," + unum(read_u32(b, 44)) + "," + unum(read_u32(b, 48)) + ","
           + unum(read_u32(b, 52));
        line(out, s);
    } else if (id == "strh") {
        static const char* const names[] = {"initial_frames", "scale", "rate", "start",
                                            "length", "buffer", "quality", "sample_size"};
        std::string s = "  strh type=" + dump_quote(slice(b, 0, 4)) + " handler=" + dump_quote(slice(b, 4, 4))
                      + " flags=" + unum(read_u32(b, 8)) + " priority=" + unum(read_u16(b, 12))
                      + " language=" + unum(read_u16(b, 14));
        for (std::size_t i = 0; i < 8; ++i)
            s += " "s + names[i] + "=" + unum(read_u32(b, 16 + 4 * i));
        s += " frame=" + num(read_i16(b, 48)) + "," + num(read_i16(b, 50)) + "," + num(read_i16(b, 52)) + ","
           + num(read_i16(b, 54));
        line(out, s);
    } else if (id == "strf") {
        line(out, "  strf size=" + unum(read_u32(b, 0)) + " width=" + num(read_i32(b, 4))
                      + " height=" + num(read_i32(b, 8)) + " planes=" + unum(read_u16(b, 12))
                      + " bpp=" + unum(read_u16(b, 14)) + " compression=" + unum(read_u32(b, 16))
                      + " image_size=" + unum(read_u32(b, 20)) + " ppm=" + num(read_i32(b, 24)) + ","
                      + num(read_i32(b, 28)) + " clr_used=" + unum(read_u32(b, 32))
                      + " clr_important=" + unum(read_u32(b, 36)));
    } else if (id == "idx1") {
        for (std::size_t i = 0; i < b.size() / 16; ++i)
            line(out, "  idx1 " + unum(i) + " id=" + dump_quote(slice(b, 16 * i, 4))
                          + " flags=" + unum(read_u32(b, 16 * i + 4)) + " offset=" + unum(read_u32(b, 16 * i + 8))
                          + " size=" + unum(read_u32(b, 16 * i + 12)));
        if (b.size() % 16)
            line(out, "  idx1 trailing len=" + unum(b.size() % 16));
    }
}

// --- WinHelp (docs/help.md#pithlp); line for line as tools/pitfmt.py dump_hlp -----------------------

std::string hex2(unsigned v, int digits)
{
    static const char d[] = "0123456789abcdef";
    std::string s(static_cast<std::size_t>(digits), '0');
    for (int k = digits - 1; k >= 0; --k, v >>= 4)
        s[static_cast<std::size_t>(k)] = d[v & 15];
    return s;
}

std::string q(const Bytes& b)
{
    return dump_quote(view(b));
}

void dump_help_items(const std::vector<HelpItem>& items, std::string& out)
{
    using K = HelpItem::Kind;
    for (const HelpItem& it : items) {
        switch (it.kind) {
        case K::Paragraph: {
            const HelpParagraph& g = it.paragraph;
            std::string s = g.column ? "    column " + num(*g.column) + " para " : "    para ";
            s += "id=" + unum(g.id) + " bits=0x" + hex2(g.bits, 4) + " unknown=" + unum(g.unknown1) + "," + unum(g.unknown2);
            if (g.bits & 0x0001) s += " extra=" + num(g.extra);
            if (g.bits & 0x0002) s += " above=" + num(g.above);
            if (g.bits & 0x0004) s += " below=" + num(g.below);
            if (g.bits & 0x0008) s += " lines=" + num(g.lines);
            if (g.bits & 0x0010) s += " left=" + num(g.left);
            if (g.bits & 0x0020) s += " right=" + num(g.right);
            if (g.bits & 0x0040) s += " first=" + num(g.first);
            if (g.bits & 0x0100) s += " border=0x" + hex2(g.border, 2) + "," + num(g.border_width);
            if (g.bits & 0x0200) {
                s += " tabs=";
                for (std::size_t k = 0; k < g.tabs.size(); ++k) {
                    s += (k ? "," : "") + num(g.tabs[k].first);
                    if (g.tabs[k].second >= 0) s += ":" + num(g.tabs[k].second);
                }
            }
            line(out, s);
            break;
        }
        case K::Text: line(out, "      text " + q(it.text)); break;
        case K::Vfld: line(out, "      vfld " + num(it.value)); break;
        case K::Dtype: line(out, "      dtype " + num(it.value)); break;
        case K::Font: line(out, "      font " + num(it.value)); break;
        case K::LineBreak: line(out, "      break"); break;
        case K::ParEnd: line(out, "      par"); break;
        case K::Tab: line(out, "      tab"); break;
        case K::HotspotEnd: line(out, "      hotspot_end"); break;
        case K::NbSpace: line(out, "      nbsp"); break;
        case K::NbHyphen: line(out, "      nbhyphen"); break;
        case K::Picture: {
            std::string s = std::string("      picture align=") + it.align + " type=" + unum(it.picture_type)
                          + " hotspots=" + num(it.hotspots);
            switch (it.body) {
            case HelpItem::Body::Reference: s += " ref=" + num(it.value); break;
            case HelpItem::Body::Embedded: s += " embedded=" + unum(it.data.size()) + " fnv=" + fnv1a64_hex(view(it.data)); break;
            case HelpItem::Body::Object:
                s += " object=" + num(it.object[0]) + "," + num(it.object[1]) + "," + num(it.object[2]) + " text=" + q(it.text);
                break;
            case HelpItem::Body::Other: s += " len=" + unum(it.data.size()) + " fnv=" + fnv1a64_hex(view(it.data)); break;
            }
            line(out, s);
            break;
        }
        case K::Macro: line(out, "      macro kind=" + hex2(it.code, 2) + " text=" + q(it.text)); break;
        case K::Jump: line(out, "      jump kind=" + hex2(it.code, 2) + " topic=" + unum(it.topic)); break;
        case K::External: {
            std::string s = "      external kind=" + hex2(it.code, 2) + " type=" + unum(it.external_type) + " topic=" + unum(it.topic);
            if (it.window) s += " window=" + num(*it.window);
            if (it.file) s += " file=" + q(*it.file);
            if (it.window_name) s += " name=" + q(*it.window_name);
            line(out, s);
            break;
        }
        }
    }
}

void dump_hlp(ByteView d, std::string& out)
{
    const HelpFile h = parse_help(d);
    if (h.has_header)
        line(out, "  hlp directory=" + unum(h.directory) + " free=" + num(h.free) + " size=" + unum(h.size));
    for (const auto& f : h.files)
        line(out, "  hlp file name=" + q(f.name) + " offset=" + unum(f.offset) + " reserved=" + unum(f.reserved) + " used="
                      + unum(f.used) + " flags=" + unum(f.flags) + " fnv=" + fnv1a64_hex(view(f.data)));
    if (h.has_system) {
        line(out, "  system minor=" + unum(h.minor) + " major=" + unum(h.major) + " date=" + unum(h.date) + " flags=" + unum(h.flags));
        if (h.title)
            line(out, "  system title=" + q(*h.title));
        static const int text_types[] = {1, 2, 4, 8, 10, 13, 18};
        for (const auto& r : h.records) {
            std::string shown;
            if (std::find(std::begin(text_types), std::end(text_types), r.type) != std::end(text_types)) {
                ByteView t = view(r.data);
                if (!t.empty() && t.back() == 0)
                    t = t.first(t.size() - 1);
                shown = "text=" + dump_quote(t);
            } else {
                shown = "hex=" + hex(view(r.data));
            }
            line(out, "  system record type=" + unum(r.type) + " size=" + unum(r.data.size()) + " " + shown);
        }
        if (h.system_trailing)
            line(out, "  system trailing len=" + unum(h.system_trailing));
    }
    for (const auto& [hash, topic] : h.contexts)
        line(out, "  context hash=" + num(hash) + " topic=" + unum(topic));
    for (const auto& [topic, title] : h.titles)
        line(out, "  title topic=" + unum(topic) + " text=" + q(title));
    for (const auto& [id, topic] : h.ctxomap)
        line(out, "  ctxomap id=" + num(id) + " topic=" + unum(topic));
    if (h.has_font) {
        line(out, "  font faces=" + unum(h.font_faces) + " descriptors=" + unum(h.font_descriptors) + " face_offset="
                      + unum(h.face_offset) + " descriptor_offset=" + unum(h.descriptor_offset));
        if (h.font_new)
            line(out, "  font format=new");
        for (std::size_t k = 0; k < h.faces.size(); ++k)
            line(out, "  font face index=" + unum(k) + " name=" + q(h.faces[k]));
        for (std::size_t k = 0; k < h.fonts.size(); ++k) {
            const auto& f = h.fonts[k];
            line(out, "  font descriptor index=" + unum(k) + " attributes=0x" + hex2(f.attributes, 2) + " half_points="
                          + unum(f.half_points) + " family=" + unum(f.family) + " face=" + unum(f.face)
                          + " fg=" + hex(ByteView(f.fg.data(), 3)) + " bg=" + hex(ByteView(f.bg.data(), 3)));
        }
    }
    if (h.has_phrases) {
        line(out, "  phrases count=" + num(h.phrase_count) + " compressed=" + num(h.phrase_compressed) + " image_size="
                      + num(h.phrase_image_size) + " image_compressed=" + num(h.phrase_image_compressed) + " bits="
                      + num(h.phrase_bits));
        for (std::size_t k = 0; k < h.phrases.size(); ++k)
            line(out, "  phrase index=" + unum(k) + " text=" + q(h.phrases[k]));
    } else if (h.phrases_old) {
        line(out, "  phrases format=old");
    }
    for (std::size_t k = 0; k < h.blocks.size(); ++k) {
        const auto& b = h.blocks[k];
        line(out, "  topic block index=" + unum(k) + " last_link=" + num(b.last_link) + " first_link=" + num(b.first_link)
                      + " last_header=" + num(b.last_header) + " stored=" + unum(b.stored) + " expanded=" + unum(b.expanded));
    }
    for (const auto& l : h.links) {
        line(out, "  link pos=" + num(l.pos) + " type=" + unum(l.type) + " size=" + num(l.block_size) + " text_len="
                      + num(l.text_len) + " prev=" + num(l.prev) + " next=" + num(l.next) + " data1=" + num(l.data1));
        if (l.type == 2) {
            if (l.hc31)
                line(out, "    topic block_size=" + num(l.topic_block_size) + " back=" + unum(l.back) + " forward=" + unum(l.forward)
                              + " number=" + num(l.number) + " nonscroll=" + unum(l.nonscroll) + " scroll=" + unum(l.scroll)
                              + " next=" + unum(l.next_topic));
            else
                line(out, "    topic block_size=" + num(l.topic_block_size) + " prev=" + num(l.hc30_prev) + " next=" + num(l.hc30_next));
            line(out, "    title " + q(l.title));
            for (const auto& m : l.macros)
                line(out, "    macro " + q(m));
        } else if (l.type == 0x20 || l.type == 0x23) {
            line(out, "    display size=" + num(l.topic_size) + " length=" + num(l.topic_length));
            if (l.table) {
                std::string w;
                for (std::size_t k = 0; k < l.widths.size(); ++k)
                    w += (k ? "," : "") + num(l.widths[k].first) + ":" + num(l.widths[k].second);
                line(out, "    table columns=" + unum(l.columns) + " type=" + unum(l.table_type) + " min_width="
                              + num(l.min_width) + " widths=" + w);
            }
            dump_help_items(l.items, out);
        } else {
            line(out, "    data1 fnv=" + fnv1a64_hex(view(l.data1_bytes)) + " data2 fnv=" + fnv1a64_hex(view(l.data2_bytes)));
        }
    }
    for (const auto& pf : h.pictures) {
        line(out, "  pictures file=" + q(pf.name) + " magic=0x" + hex2(pf.magic, 4) + " count=" + unum(pf.count));
        for (std::size_t k = 0; k < pf.pictures.size(); ++k) {
            const HelpPicture& p = pf.pictures[k];
            const std::string head = "  picture file=" + q(pf.name) + " index=" + unum(k) + " type=" + unum(p.type)
                                   + " packing=" + unum(p.packing);
            if (p.type == 8)
                line(out, head + " mode=" + num(p.mode) + " size=" + unum(p.meta_width) + "x" + unum(p.meta_height)
                              + " decompressed=" + num(p.decompressed) + " data=" + num(p.data_size) + " unpacked="
                              + unum(p.pixels.size()) + " fnv=" + fnv1a64_hex(view(p.pixels)));
            else
                line(out, head + " dpi=" + num(p.xdpi) + "," + num(p.ydpi) + " planes=" + num(p.planes) + " bits=" + num(p.bits)
                              + " size=" + num(p.width) + "x" + num(p.height) + " colors=" + num(p.colors_used)
                              + " important=" + num(p.important) + " palette=" + unum(p.palette.size() / 4)
                              + " palette_fnv=" + fnv1a64_hex(view(p.palette)) + " data=" + num(p.data_size)
                              + " unpacked=" + unum(p.pixels.size()) + " fnv=" + fnv1a64_hex(view(p.pixels)));
            for (const auto& hs : p.hotspots)
                line(out, "    hotspot kind=" + hex2(hs.kind[0], 2) + ":" + hex2(hs.kind[1], 2) + ":" + hex2(hs.kind[2], 2)
                              + " rect=" + unum(hs.x) + "," + unum(hs.y) + "," + unum(hs.w) + "," + unum(hs.h)
                              + " value=" + unum(hs.value) + " name=" + q(hs.name) + " target=" + q(hs.target));
        }
    }
    if (!h.error.empty())
        throw FormatError(h.error);
}

void dump_riff(ByteView d, std::string& out)
{
    const Riff r = parse_riff(d);
    line(out, "  chunk depth=0 id=\"RIFF\" at=0 size=" + unum(r.riff_size) + " type=" + quote4(r.form));
    if (r.size_beyond_file)
        line(out, "  riff size_beyond_file by=" + unum(r.size_beyond_file));
    for (const auto& e : r.events) {
        const std::string depth = "depth=" + num(e.depth);
        switch (e.kind) {
        case RiffEvent::Kind::Short:
            line(out, "  riff short " + depth + " at=" + unum(e.at) + " len=" + unum(e.size));
            break;
        case RiffEvent::Kind::Overrun:
            line(out, "  riff overrun " + depth + " id=" + quote4(e.id) + " at=" + unum(e.at) + " size=" + unum(e.size)
                          + " available=" + unum(e.available));
            break;
        case RiffEvent::Kind::List:
            line(out, "  chunk " + depth + " id=" + quote4(e.id) + " at=" + unum(e.at) + " size=" + unum(e.size)
                          + " type=" + quote4(e.list_type));
            break;
        case RiffEvent::Kind::Chunk:
            line(out, "  chunk " + depth + " id=" + quote4(e.id) + " at=" + unum(e.at) + " size=" + unum(e.size)
                          + " fnv=" + fnv1a64_hex(e.body));
            decode_chunk(e, out);
            break;
        case RiffEvent::Kind::PadMissing:
            line(out, "  riff pad_missing " + depth);
            break;
        }
    }
    if (!r.trailing.empty()) {
        std::string s = "  riff trailing len=" + unum(r.trailing.size()) + " fnv=" + fnv1a64_hex(r.trailing);
        if (std::all_of(r.trailing.begin(), r.trailing.end(), [&](std::uint8_t c) { return c == r.trailing[0]; }))
            s += " fill=" + hex(r.trailing.first(1));
        line(out, s);
    }
}


} // namespace

std::vector<std::string> list_folder(const std::string& folder)
{
    const fs::path root(folder);
    std::vector<std::string> names;
    for (const auto& e : fs::recursive_directory_iterator(root))
        if (e.is_regular_file())
            // Not fs::relative, which follows links: a data folder may hold links to its files.
            names.push_back(e.path().lexically_relative(root).generic_string());
    std::sort(names.begin(), names.end(), [](const std::string& a, const std::string& b) {
        const std::string ua = upper(a), ub = upper(b);
        return ua != ub ? ua < ub : a < b;
    });
    return names;
}

std::string dump_quote(ByteView text)
{
    std::string s = "\"";
    for (std::uint8_t b : text) {
        if (b == '\\') {
            s += "\\\\";
        } else if (b == '"') {
            s += "\\\"";
        } else if (b < 0x20 || b == 0x7F || !cp1250_defined(b)) {
            static const char digits[] = "0123456789abcdef";
            s += "\\x";
            s.push_back(digits[b >> 4]);
            s.push_back(digits[b & 15]);
        } else {
            s += cp1250_char(b);
        }
    }
    s += '"';
    return s;
}

void dump_file(const std::string& path, ByteView d, bool in_archive, std::string& out)
{
    const std::string name = path.substr(path.rfind('/') == std::string::npos ? 0 : path.rfind('/') + 1);
    const std::string kind = kind_of(name, d, in_archive);
    line(out, "file " + dump_quote(view(path)) + " size=" + unum(d.size()) + " fnv=" + fnv1a64_hex(d) + " kind=" + kind);
    std::vector<Member> members;
    try {
        if (kind == "archive")
            members = dump_archive(path, d, out);
        else if (kind == "riff")
            dump_riff(d, out);
        else if (kind == "bmp")
            dump_bmp(d, out);
        else if (kind == "exe")
            dump_exe(d, out);
        else if (kind == "hlp")
            dump_hlp(d, out);
        else if (kind == "exf")
            dump_strings(d, out, exf_xor_key, ":E");
        else if (kind == "strings")
            dump_strings(d, out, 0, "/E/");
        else if (kind == "lines")
            dump_lines(d, out);
        else if (kind == "results")
            dump_results(d, out);
        else if (kind == "tests")
            dump_tests(d, out);
        else if (kind == "text")
            line(out, "  text " + dump_quote(d));
        else if (kind == "bytes")
            line(out, "  bytes " + hex(d));
    } catch (const FormatError& e) {
        line(out, "  error " + dump_quote(view(std::string(e.what()))));
    }
    for (const auto& m : members)
        dump_file(m.path, m.data, true, out);
}

std::string dump_path(const std::string& path)
{
    std::string out = "pitagoras-dump " + num(dump_version) + "\n";
    const fs::path p(path);
    if (fs::is_directory(p)) {
        for (const auto& rel : list_folder(path)) {
            const Bytes data = read_file((p / rel).string());
            dump_file(rel, ByteView(data.data(), data.size()), false, out);
        }
    } else {
        const Bytes data = read_file(path);
        dump_file(p.filename().string(), ByteView(data.data(), data.size()), false, out);
    }
    return out;
}

} // namespace pit
