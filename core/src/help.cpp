#include "pit/help.hpp"

#include <algorithm>
#include <cstring>
#include <functional>
#include <set>

namespace pit {

namespace {

std::uint8_t read_u8(ByteView d, std::size_t pos)
{
    if (pos >= d.size())
        throw FormatError("u8 at " + std::to_string(pos) + " beyond end " + std::to_string(d.size()));
    return d[pos];
}

// A NUL-terminated string at pos and the position after its NUL.
std::pair<Bytes, std::size_t> read_cstr(ByteView d, std::size_t pos)
{
    if (pos <= d.size()) {
        for (std::size_t e = pos; e < d.size(); ++e)
            if (d[e] == 0)
                return {Bytes(d.begin() + static_cast<std::ptrdiff_t>(pos), d.begin() + static_cast<std::ptrdiff_t>(e)), e + 1};
    }
    throw FormatError("string at " + std::to_string(pos) + " not terminated");
}

ByteView view(const Bytes& b)
{
    return {b.data(), b.size()};
}

Bytes copy(ByteView v)
{
    return Bytes(v.begin(), v.end());
}

bool starts_with(const Bytes& b, std::string_view s)
{
    return b.size() >= s.size() && std::memcmp(b.data(), s.data(), s.size()) == 0;
}

// Compressed integers of the topic and picture headers (docs/help.md).
struct Reader {
    ByteView d;
    std::size_t p{};

    std::uint8_t u8() { return read_u8(d, p++); }
    std::int16_t i16()
    {
        const auto v = read_i16(d, p);
        p += 2;
        return v;
    }
    std::uint16_t u16()
    {
        const auto v = read_u16(d, p);
        p += 2;
        return v;
    }
    std::uint32_t u32()
    {
        const auto v = read_u32(d, p);
        p += 4;
        return v;
    }
    std::int32_t i32()
    {
        const auto v = read_i32(d, p);
        p += 4;
        return v;
    }
    long long cu16()
    {
        const int b = u8();
        return (b & 1) ? (b >> 1) + 128LL * u8() : b >> 1;
    }
    long long cs16()
    {
        const int b = u8();
        return (b & 1) ? (b >> 1) + 128LL * u8() - 16384 : (b >> 1) - 64;
    }
    long long cu32()
    {
        const long long w = u16();
        return (w & 1) ? (w >> 1) + 32768LL * u16() : w >> 1;
    }
    long long cs32()
    {
        const long long w = u16();
        return (w & 1) ? (w >> 1) + 32768LL * u16() - 67108864LL : (w >> 1) - 16384;
    }
    ByteView take(std::size_t n)
    {
        const ByteView v = slice(d, p, n);
        p += n;
        return v;
    }
    Bytes cstr()
    {
        auto [s, next] = read_cstr(d, p);
        p = next;
        return s;
    }
};

template <class Entry>
std::vector<Entry> btree(ByteView buf, const std::function<Entry(ByteView, std::size_t&)>& leaf, const std::string& what)
{
    const std::uint16_t magic = read_u16(buf, 0);
    if (magic != 0x293B)
        throw FormatError(what + ": bad B+ tree magic " + std::to_string(magic));
    const long long page_size = read_u16(buf, 4);
    const int root = read_i16(buf, 26), total = read_i16(buf, 30), levels = read_i16(buf, 32);
    auto page_at = [&](int page) -> std::size_t {
        if (page < 0 || page >= total)
            throw FormatError(what + ": page " + std::to_string(page) + " out of range");
        return static_cast<std::size_t>(38 + page * page_size);
    };
    int page = root;
    for (int k = 0; k < levels - 1; ++k)
        page = read_i16(buf, page_at(page) + 4);
    std::vector<Entry> entries;
    std::set<int> seen;
    while (page != -1) {
        const std::size_t p = page_at(page);
        if (!seen.insert(page).second)
            throw FormatError(what + ": page loop at " + std::to_string(page));
        const int n = read_i16(buf, p + 2), next = read_i16(buf, p + 6);
        std::size_t q = p + 8;
        for (int k = 0; k < n; ++k)
            entries.push_back(leaf(buf, q));
        page = next;
    }
    return entries;
}

Bytes runlen(ByteView src)
{
    Bytes out;
    std::size_t i = 0;
    while (i < src.size()) {
        const std::uint8_t n = src[i++];
        if (n & 0x80) {
            const ByteView lit = slice(src, i, n & 0x7F);
            out.insert(out.end(), lit.begin(), lit.end());
            i += n & 0x7F;
        } else {
            out.insert(out.end(), n, read_u8(src, i));
            ++i;
        }
    }
    return out;
}

Bytes unpack(ByteView data, int packing)
{
    switch (packing) {
    case 0: return copy(data);
    case 1: return runlen(data);
    case 2: return help_lz77(data);
    case 3: {
        const Bytes lz = help_lz77(data);
        return runlen(view(lz));
    }
    default: throw FormatError("packing " + std::to_string(packing));
    }
}

Bytes hall(ByteView src, const std::vector<Bytes>& phrases)
{
    Bytes out;
    std::size_t i = 0;
    while (i < src.size()) {
        const std::uint8_t ch = src[i++];
        std::size_t k;
        if ((ch & 1) == 0) {
            k = ch >> 1;
        } else if ((ch & 3) == 1) {
            k = (ch >> 2) * 256u + 128u + read_u8(src, i);
            ++i;
        } else if ((ch & 7) == 3) {
            const ByteView lit = slice(src, i, (ch >> 3) + 1u);
            out.insert(out.end(), lit.begin(), lit.end());
            i += (ch >> 3) + 1u;
            continue;
        } else if ((ch & 15) == 7) {
            out.insert(out.end(), (ch >> 4) + 1u, std::uint8_t{' '});
            continue;
        } else {
            out.insert(out.end(), (ch >> 4) + 1u, std::uint8_t{0});
            continue;
        }
        if (k >= phrases.size())
            throw FormatError("phrase " + std::to_string(k) + " out of range");
        out.insert(out.end(), phrases[k].begin(), phrases[k].end());
    }
    return out;
}

HelpParagraph paragraph(Reader& r)
{
    HelpParagraph g;
    g.unknown1 = r.u8();
    g.unknown2 = r.u8();
    g.id = r.u16();
    g.bits = r.u16();
    if (g.bits & 0x0001) g.extra = r.cs32();
    if (g.bits & 0x0002) g.above = static_cast<int>(r.cs16());
    if (g.bits & 0x0004) g.below = static_cast<int>(r.cs16());
    if (g.bits & 0x0008) g.lines = static_cast<int>(r.cs16());
    if (g.bits & 0x0010) g.left = static_cast<int>(r.cs16());
    if (g.bits & 0x0020) g.right = static_cast<int>(r.cs16());
    if (g.bits & 0x0040) g.first = static_cast<int>(r.cs16());
    if (g.bits & 0x0100) {
        g.border = r.u8();
        g.border_width = r.i16();
    }
    if (g.bits & 0x0200) {
        const long long n = r.cs16();
        for (long long k = 0; k < n; ++k) {
            const long long stop = r.cu16();
            const int type = (stop & 0x4000) ? static_cast<int>(r.cu16()) : -1;
            g.tabs.emplace_back(static_cast<int>(stop & 0x3FFF), type);
        }
    }
    return g;
}

void commands(Reader& r, Reader& text, std::vector<HelpItem>& items)
{
    using K = HelpItem::Kind;
    for (;;) {
        Bytes s = text.cstr();
        if (!s.empty()) {
            HelpItem it;
            it.kind = K::Text;
            it.text = std::move(s);
            items.push_back(std::move(it));
        }
        const std::size_t at = r.p;
        const std::uint8_t c = r.u8();
        if (c == 0xFF)
            return;
        HelpItem it;
        it.code = c;
        switch (c) {
        case 0x20: it.kind = K::Vfld; it.value = r.i32(); break;
        case 0x21: it.kind = K::Dtype; it.value = r.i16(); break;
        case 0x80: it.kind = K::Font; it.value = r.i16(); break;
        case 0x81: it.kind = K::LineBreak; break;
        case 0x82: it.kind = K::ParEnd; break;
        case 0x83: it.kind = K::Tab; break;
        case 0x89: it.kind = K::HotspotEnd; break;
        case 0x8B: it.kind = K::NbSpace; break;
        case 0x8C: it.kind = K::NbHyphen; break;
        case 0x86:
        case 0x87:
        case 0x88: {
            it.kind = K::Picture;
            it.align = c == 0x86 ? 'c' : c == 0x87 ? 'l' : 'r';
            it.picture_type = r.u8();
            const long long size = r.cs32();
            if (size < 0)
                throw FormatError("picture size " + std::to_string(size) + " at " + std::to_string(at));
            it.hotspots = it.picture_type == 0x22 ? static_cast<int>(r.cu16()) : 0;
            const ByteView body = r.take(static_cast<std::size_t>(size));
            if (it.picture_type == 3 || it.picture_type == 0x22) {
                if (read_i16(body, 0) == 0) {
                    it.body = HelpItem::Body::Reference;
                    it.value = read_i16(body, 2);
                } else {
                    it.body = HelpItem::Body::Embedded;
                    it.data = copy(body.subspan(2));
                }
            } else if (it.picture_type == 5) {
                it.body = HelpItem::Body::Object;
                it.text = read_cstr(body, 6).first;
                it.object = {read_i16(body, 0), read_i16(body, 2), read_i16(body, 4)};
            } else {
                it.body = HelpItem::Body::Other;
                it.data = copy(body);
            }
            break;
        }
        case 0xC8:
        case 0xCC: {
            it.kind = K::Macro;
            const std::uint16_t n = r.u16();
            if (n < 3)
                throw FormatError("macro length " + std::to_string(n) + " at " + std::to_string(at));
            it.text = copy(r.take(n - 3u));
            if (!it.text.empty() && it.text.back() == 0)
                it.text.pop_back();
            break;
        }
        case 0xE0:
        case 0xE1:
        case 0xE2:
        case 0xE3:
        case 0xE6:
        case 0xE7:
            it.kind = K::Jump;
            it.topic = r.u32();
            break;
        case 0xEA:
        case 0xEB:
        case 0xEE:
        case 0xEF: {
            it.kind = K::External;
            const std::uint16_t n = r.u16();
            Reader sub{r.take(n)};
            it.external_type = sub.u8();
            it.topic = sub.u32();
            if (it.external_type == 1) it.window = sub.u8();
            if (it.external_type == 4 || it.external_type == 6) it.file = sub.cstr();
            if (it.external_type == 6) it.window_name = sub.cstr();
            break;
        }
        default: {
            static const char digits[] = "0123456789abcdef";
            throw FormatError(std::string("command 0x") + digits[c >> 4] + digits[c & 15] + " at " + std::to_string(at));
        }
        }
        items.push_back(std::move(it));
    }
}

void display(HelpLink& link, ByteView ld1, ByteView ld2)
{
    Reader r{ld1}, text{ld2};
    link.topic_size = r.cs32();
    link.topic_length = static_cast<int>(r.cu16());
    if (link.type == 0x23) {
        link.table = true;
        link.columns = r.u8();
        link.table_type = r.u8();
        link.min_width = (link.table_type == 0 || link.table_type == 2) ? r.i16() : 0;
        for (int k = 0; k < link.columns; ++k) {
            const std::int16_t gap = r.i16();
            link.widths.emplace_back(gap, r.i16());
        }
    }
    for (;;) {
        HelpItem par;
        par.kind = HelpItem::Kind::Paragraph;
        std::optional<int> column;
        if (link.type == 0x23) {
            const int col = r.i16();
            if (col == -1)
                return;
            r.i16();
            r.u8();
            column = col;
        }
        par.paragraph = paragraph(r);
        par.paragraph.column = column;
        link.items.push_back(std::move(par));
        commands(r, text, link.items);
        if (link.type != 0x23)
            return;
    }
}

void parse(HelpFile& h, ByteView d)
{
    if (d.size() < 4 || !std::equal(help_magic.begin(), help_magic.end(), d.begin()))
        throw FormatError("not a WinHelp file");
    h.directory = read_u32(d, 4);
    h.free = read_i32(d, 8);
    h.size = read_u32(d, 12);
    h.has_header = true;

    auto internal = [&](std::size_t off, HelpInternalFile& f) {
        f.offset = static_cast<std::uint32_t>(off);
        f.reserved = read_u32(d, off);
        f.used = read_u32(d, off + 4);
        f.flags = read_u8(d, off + 8);
        f.data = copy(slice(d, off + 9, f.used));
    };
    HelpInternalFile dir;
    internal(h.directory, dir);
    using DirEntry = std::pair<Bytes, std::uint32_t>;
    const auto entries = btree<DirEntry>(view(dir.data), [](ByteView b, std::size_t& q) {
        auto [name, next] = read_cstr(b, q);
        const std::uint32_t off = read_u32(b, next);
        q = next + 4;
        return DirEntry{std::move(name), off};
    }, "directory");
    for (const auto& [name, off] : entries) {
        HelpInternalFile f;
        f.name = name;
        internal(off, f);
        h.files.push_back(std::move(f));
    }

    if (const HelpInternalFile* sf = h.file("|SYSTEM")) {
        const ByteView s = view(sf->data);
        const std::uint16_t magic = read_u16(s, 0);
        const std::uint16_t minor = read_u16(s, 2), major = read_u16(s, 4);
        const std::uint32_t date = read_u32(s, 6);
        const std::uint16_t flags = read_u16(s, 10);
        if (magic != 0x036C)
            throw FormatError("bad |SYSTEM magic " + std::to_string(magic));
        h.minor = minor;
        h.major = major;
        h.date = date;
        h.flags = flags;
        h.has_system = true;
        std::size_t q = 12;
        if (h.minor <= 16) {
            auto [title, next] = read_cstr(s, q);
            h.title = std::move(title);
            q = next;
        } else {
            while (q + 4 <= s.size()) {
                HelpSystemRecord rec;
                rec.type = read_u16(s, q);
                const std::uint16_t n = read_u16(s, q + 2);
                rec.data = copy(slice(s, q + 4, n));
                h.records.push_back(std::move(rec));
                q += 4u + n;
            }
        }
        if (q < s.size())
            h.system_trailing = s.size() - q;
    }

    if (const HelpInternalFile* cf = h.file("|CONTEXT")) {
        using E = std::pair<std::int32_t, std::uint32_t>;
        const auto ctx = btree<E>(view(cf->data), [](ByteView b, std::size_t& q) {
            const E e{read_i32(b, q), read_u32(b, q + 4)};
            q += 8;
            return e;
        }, "|CONTEXT");
        h.contexts = ctx;
    }

    if (const HelpInternalFile* tf = h.file("|TTLBTREE")) {
        using E = std::pair<std::uint32_t, Bytes>;
        h.titles = btree<E>(view(tf->data), [](ByteView b, std::size_t& q) {
            const std::uint32_t topic = read_u32(b, q);
            auto [title, next] = read_cstr(b, q + 4);
            q = next;
            return E{topic, std::move(title)};
        }, "|TTLBTREE");
    }

    if (const HelpInternalFile* mf = h.file("|CTXOMAP")) {
        const ByteView m = view(mf->data);
        const int n = read_u16(m, 0);
        for (int k = 0; k < n; ++k) {
            const std::int32_t id = read_i32(m, 2 + 8u * k);
            h.ctxomap.emplace_back(id, read_u32(m, 6 + 8u * k));
        }
    }

    if (const HelpInternalFile* ff = h.file("|FONT")) {
        const ByteView f = view(ff->data);
        h.font_faces = read_u16(f, 0);
        h.font_descriptors = read_u16(f, 2);
        h.face_offset = read_u16(f, 4);
        h.descriptor_offset = read_u16(f, 6);
        h.has_font = true;
        if (h.face_offset >= 12) {
            h.font_new = true;
        } else {
            if (h.descriptor_offset < h.face_offset)
                throw FormatError("font tables at " + std::to_string(h.face_offset) + "," + std::to_string(h.descriptor_offset));
            const std::size_t slot = h.font_faces ? (h.descriptor_offset - h.face_offset) / h.font_faces : 0;
            for (std::size_t k = 0; k < h.font_faces; ++k) {
                const ByteView e = slice(f, h.face_offset + k * slot, slot);
                h.faces.emplace_back(e.begin(), std::find(e.begin(), e.end(), std::uint8_t{0}));
            }
            for (std::size_t k = 0; k < h.font_descriptors; ++k) {
                const ByteView e = slice(f, h.descriptor_offset + 11 * k, 11);
                HelpFontDescriptor fd;
                fd.attributes = e[0];
                fd.half_points = e[1];
                fd.family = e[2];
                fd.face = read_u16(e, 3);
                std::copy(e.begin() + 5, e.begin() + 8, fd.fg.begin());
                std::copy(e.begin() + 8, e.begin() + 11, fd.bg.begin());
                h.fonts.push_back(fd);
            }
        }
    }

    const HelpInternalFile* pif = h.file("|PhrIndex");
    const HelpInternalFile* pmf = h.file("|PhrImage");
    bool have_phrases = false;
    if (pif && pmf) {
        const ByteView pi = view(pif->data);
        h.phrase_count = read_i32(pi, 4);
        h.phrase_compressed = read_i32(pi, 8);
        h.phrase_image_size = read_i32(pi, 12);
        h.phrase_image_compressed = read_i32(pi, 16);
        h.phrase_bits = read_u16(pi, 24) & 15;
        h.has_phrases = true;
        if (h.phrase_count < 0 || h.phrase_image_size < 0)
            throw FormatError("phrase table " + std::to_string(h.phrase_count) + "," + std::to_string(h.phrase_image_size));
        std::size_t p = 28;
        int b = 0;
        auto bit = [&]() {
            const unsigned v = (read_u32(pi, p) >> b) & 1u;
            if (++b == 32) {
                b = 0;
                p += 4;
            }
            return v;
        };
        std::vector<std::size_t> offs{0};
        for (std::int32_t k = 0; k < h.phrase_count; ++k) {
            std::size_t length = 1;
            while (bit())
                length += std::size_t{1} << h.phrase_bits;
            for (int j = 0; j < std::min(h.phrase_bits, 5); ++j)
                if (bit())
                    length += std::size_t{1} << j;
            offs.push_back(offs.back() + length);
        }
        Bytes image = pmf->data;
        if (h.phrase_image_compressed != h.phrase_image_size)
            image = help_lz77(view(pmf->data), h.phrase_image_size);
        for (std::int32_t k = 0; k < h.phrase_count; ++k) {
            if (offs[k + 1] > image.size())
                throw FormatError("phrase " + std::to_string(k) + " beyond image");
            h.phrases.emplace_back(image.begin() + static_cast<std::ptrdiff_t>(offs[k]),
                                   image.begin() + static_cast<std::ptrdiff_t>(offs[k + 1]));
        }
        have_phrases = true;
    } else if (h.file("|Phrases")) {
        h.phrases_old = true;
    }

    if (const HelpInternalFile* tf = h.file("|TOPIC")) {
        const ByteView t = view(tf->data);
        const bool lz = h.minor > 16 && (h.flags & 0xC) != 0;
        const std::size_t block_size = (h.minor <= 16 || (h.flags & 8)) ? 2048 : 4096;
        const std::size_t expand = lz ? 16384 : block_size - 12;
        Bytes stream;
        std::vector<std::pair<std::size_t, std::size_t>> starts;
        long long first = -1;
        for (std::size_t k = 0, start = 0; start < t.size(); ++k, start += block_size) {
            const ByteView blk = t.subspan(start, std::min(block_size, t.size() - start));
            if (blk.size() < 12)
                throw FormatError("topic block " + std::to_string(k) + " short");
            HelpTopicBlock tb;
            tb.last_link = read_i32(blk, 0);
            tb.first_link = read_i32(blk, 4);
            tb.last_header = read_i32(blk, 8);
            const Bytes body = lz ? help_lz77(blk.subspan(12), static_cast<long long>(expand)) : copy(blk.subspan(12));
            tb.stored = blk.size() - 12;
            tb.expanded = body.size();
            h.blocks.push_back(tb);
            if (k == 0)
                first = tb.first_link;
            starts.emplace_back(stream.size(), body.size());
            stream.insert(stream.end(), body.begin(), body.end());
        }
        const ByteView sv = view(stream);
        auto at = [&](long long pos) -> std::size_t {
            const long long q = pos - 12;
            if (q < 0 || static_cast<unsigned long long>(q) / expand >= starts.size()
                || static_cast<unsigned long long>(q) % expand > starts[static_cast<std::size_t>(q) / expand].second)
                throw FormatError("topic position " + std::to_string(pos) + " outside the topic file");
            return starts[static_cast<std::size_t>(q) / expand].first + static_cast<std::size_t>(q) % expand;
        };
        long long pos = first;
        std::set<long long> seen;
        while (pos != 0 && pos != -1 && !starts.empty()) {
            if (!seen.insert(pos).second)
                throw FormatError("link loop at " + std::to_string(pos));
            const std::size_t i = at(pos);
            HelpLink link;
            link.pos = pos;
            link.block_size = read_i32(sv, i);
            link.text_len = read_i32(sv, i + 4);
            link.prev = read_i32(sv, i + 8);
            link.next = read_i32(sv, i + 12);
            link.data1 = read_i32(sv, i + 16);
            link.type = read_u8(sv, i + 20);
            if (link.data1 < 21 || link.block_size < link.data1)
                throw FormatError("link at " + std::to_string(pos) + ": sizes " + std::to_string(link.block_size) + ","
                                  + std::to_string(link.data1));
            const ByteView ld1 = slice(sv, i + 21, static_cast<std::size_t>(link.data1) - 21);
            const ByteView ld2raw = slice(sv, i + static_cast<std::size_t>(link.data1),
                                          static_cast<std::size_t>(link.block_size - link.data1));
            Bytes ld2 = copy(ld2raw);
            if (link.text_len > static_cast<long long>(ld2raw.size())) {
                if (!have_phrases)
                    throw FormatError("link at " + std::to_string(pos) + ": compressed text without phrases");
                ld2 = hall(ld2raw, h.phrases);
            }
            if (link.type == 2) {
                if (h.minor > 16) {
                    Reader r{ld1};
                    link.hc31 = true;
                    link.topic_block_size = r.i32();
                    link.back = r.u32();
                    link.forward = r.u32();
                    link.number = r.i32();
                    link.nonscroll = r.u32();
                    link.scroll = r.u32();
                    link.next_topic = r.u32();
                } else {
                    link.topic_block_size = read_i32(ld1, 0);
                    link.hc30_prev = read_i32(ld1, 4);
                    link.hc30_next = read_i32(ld1, 8);
                }
                std::vector<Bytes> parts{{}};
                for (std::uint8_t c : ld2) {
                    if (c == 0)
                        parts.emplace_back();
                    else
                        parts.back().push_back(c);
                }
                link.title = parts[0];
                for (std::size_t k = 1; k < parts.size(); ++k)
                    if (!parts[k].empty())
                        link.macros.push_back(parts[k]);
            } else if (link.type == 0x20 || link.type == 0x23) {
                display(link, ld1, view(ld2));
            } else {
                link.data1_bytes = copy(ld1);
                link.data2_bytes = ld2;
            }
            h.links.push_back(std::move(link));
            pos = h.minor <= 16 ? pos + h.links.back().next : h.links.back().next;
        }
    }

    for (const HelpInternalFile& f : h.files) {
        if (!starts_with(f.name, "|bm"))
            continue;
        if (h.file(std::string_view(reinterpret_cast<const char*>(f.name.data()), f.name.size())) != &f)
            continue;  // a repeated name: the first one counts
        const ByteView b = view(f.data);
        const std::uint16_t magic = read_u16(b, 0), n = read_u16(b, 2);
        if (magic != 0x506C && magic != 0x706C)
            throw FormatError("bad picture magic " + std::to_string(magic));
        h.pictures.push_back({f.name, magic, n, {}});
        for (int k = 0; k < n; ++k) {
            const std::size_t p = read_u32(b, 4 + 4u * k);
            Reader r{b, p};
            HelpPicture pic;
            pic.type = r.u8();
            pic.packing = r.u8();
            long long hsize = 0, hoff = 0;
            if (pic.type == 5 || pic.type == 6) {
                pic.xdpi = r.cu32();
                pic.ydpi = r.cu32();
                pic.planes = r.cu16();
                pic.bits = r.cu16();
                pic.width = r.cu32();
                pic.height = r.cu32();
                pic.colors_used = r.cu32();
                pic.important = r.cu32();
                pic.data_size = r.cu32();
                hsize = r.cu32();
                const long long coff = r.u32();
                hoff = r.u32();
                const unsigned long long colours = pic.colors_used ? static_cast<unsigned long long>(pic.colors_used)
                                                 : (pic.type == 6 && pic.bits <= 8 ? 1ULL << pic.bits : 0);
                if (pic.type == 6)
                    pic.palette = copy(r.take(static_cast<std::size_t>(4 * colours)));
                pic.pixels = unpack(slice(b, p + static_cast<std::size_t>(coff), static_cast<std::size_t>(pic.data_size)),
                                    pic.packing);
            } else if (pic.type == 8) {
                pic.mode = r.cu16();
                pic.meta_width = r.u16();
                pic.meta_height = r.u16();
                pic.decompressed = r.cu32();
                pic.data_size = r.cu32();
                hsize = r.cu32();
                const long long coff = r.u32();
                hoff = r.u32();
                pic.pixels = unpack(slice(b, p + static_cast<std::size_t>(coff), static_cast<std::size_t>(pic.data_size)),
                                    pic.packing);
            } else {
                throw FormatError("picture type " + std::to_string(pic.type));
            }
            h.pictures.back().pictures.push_back(std::move(pic));
            if (hsize) {
                const ByteView hb = slice(b, p + static_cast<std::size_t>(hoff), static_cast<std::size_t>(hsize));
                const std::uint16_t nh = read_u16(hb, 1);
                const std::uint32_t msize = read_u32(hb, 3);
                std::size_t q = 7 + 15u * nh + msize;
                for (int j = 0; j < nh; ++j) {
                    const std::size_t e = 7 + 15u * j;
                    HelpHotspot hs;
                    auto [name, n1] = read_cstr(hb, q);
                    auto [target, n2] = read_cstr(hb, n1);
                    q = n2;
                    hs.kind = {read_u8(hb, e), read_u8(hb, e + 1), read_u8(hb, e + 2)};
                    hs.x = read_u16(hb, e + 3);
                    hs.y = read_u16(hb, e + 5);
                    hs.w = read_u16(hb, e + 7);
                    hs.h = read_u16(hb, e + 9);
                    hs.value = read_u32(hb, e + 11);
                    hs.name = std::move(name);
                    hs.target = std::move(target);
                    h.pictures.back().pictures.back().hotspots.push_back(std::move(hs));
                }
            }
        }
    }
}

} // namespace

const HelpInternalFile* HelpFile::file(std::string_view name) const
{
    for (const auto& f : files)
        if (f.name.size() == name.size() && std::memcmp(f.name.data(), name.data(), name.size()) == 0)
            return &f;
    return nullptr;
}

const HelpPicture* HelpFile::picture(int number) const
{
    const std::string name = "|bm" + std::to_string(number);
    for (const auto& pf : pictures)
        if (pf.name.size() == name.size() && std::memcmp(pf.name.data(), name.data(), name.size()) == 0)
            return pf.pictures.empty() ? nullptr : &pf.pictures.front();
    return nullptr;
}

Bytes help_lz77(ByteView src, long long limit)
{
    Bytes out;
    std::array<std::uint8_t, 4096> ring{};
    std::size_t w = 4080, i = 0;
    auto full = [&] { return limit >= 0 && static_cast<long long>(out.size()) >= limit; };
    while (i < src.size() && !full()) {
        const std::uint8_t flags = src[i++];
        for (int bit = 0; bit < 8; ++bit) {
            if (i >= src.size() || full())
                break;
            if (flags & (1 << bit)) {
                if (i + 1 >= src.size()) {
                    i = src.size();
                    break;
                }
                const unsigned t = src[i] | (src[i + 1] << 8);
                i += 2;
                std::size_t pos = (w - (t & 0xFFF) - 1) & 0xFFF;
                for (unsigned n = (t >> 12) + 3; n > 0; --n) {
                    const std::uint8_t c = ring[pos];
                    pos = (pos + 1) & 0xFFF;
                    out.push_back(c);
                    ring[w] = c;
                    w = (w + 1) & 0xFFF;
                }
            } else {
                const std::uint8_t c = src[i++];
                out.push_back(c);
                ring[w] = c;
                w = (w + 1) & 0xFFF;
            }
        }
    }
    if (limit >= 0 && static_cast<long long>(out.size()) > limit)
        out.resize(static_cast<std::size_t>(limit));
    return out;
}

std::int32_t help_hash(std::string_view context)
{
    // Character values of the hash (docs/help.md#context-strings), for printable ASCII from 0x20;
    // the table's entries are signed. Other bytes are not in the documented table and count 0.
    static const signed char table[96] = {
        -16, 0x0B, -14, -13, -12, -11, -10, -9, -8, -7, -6, -5, -4, -3, 0x0C, -1,
        0x0A, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F,
        0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x1F,
        0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28, 0x29, 0x2A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0D,
        0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x1F,
        0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28, 0x29, 0x2A, 0x2B, 0x2C, 0x2D, 0x2E, 0x2F,
    };
    if (context.empty())
        return 1;
    std::uint32_t h = 0;
    for (const char ch : context) {
        const auto c = static_cast<unsigned char>(ch);
        const int v = (c >= 0x20 && c < 0x80) ? table[c - 0x20] : 0;
        h = h * 43u + static_cast<std::uint32_t>(v);
    }
    return static_cast<std::int32_t>(h);
}

HelpFile parse_help(ByteView d)
{
    HelpFile h;
    try {
        parse(h, d);
    } catch (const FormatError& e) {
        h.error = e.what();
    }
    return h;
}

} // namespace pit
