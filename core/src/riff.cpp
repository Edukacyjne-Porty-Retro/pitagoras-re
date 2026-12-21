#include "pit/riff.hpp"

#include <algorithm>
#include <cstring>

namespace pit {

namespace {

std::array<std::uint8_t, 4> four(ByteView d, std::size_t pos)
{
    const ByteView s = slice(d, pos, 4);
    return {s[0], s[1], s[2], s[3]};
}

bool is_list(const std::array<std::uint8_t, 4>& id)
{
    return std::memcmp(id.data(), "RIFF", 4) == 0 || std::memcmp(id.data(), "LIST", 4) == 0;
}

void walk(ByteView d, std::size_t p, std::size_t end, int depth, std::vector<RiffEvent>& out)
{
    while (p < end) {
        if (end - p < 8) {
            RiffEvent e;
            e.kind = RiffEvent::Kind::Short;
            e.depth = depth;
            e.at = p;
            e.size = end - p;
            out.push_back(e);
            return;
        }
        RiffEvent e;
        e.depth = depth;
        e.id = four(d, p);
        e.at = p;
        std::size_t size = read_u32(d, p + 4);
        const std::size_t body = p + 8;
        if (size > end - body) {
            RiffEvent o = e;
            o.kind = RiffEvent::Kind::Overrun;
            o.size = size;
            o.available = end - body;
            out.push_back(o);
            size = end - body;
        }
        e.size = size;
        if (is_list(e.id)) {
            e.kind = RiffEvent::Kind::List;
            e.list_type = four(d, body);
            out.push_back(e);
            walk(d, body + 4, body + size, depth + 1, out);
        } else {
            e.kind = RiffEvent::Kind::Chunk;
            e.body = d.subspan(body, size);
            out.push_back(e);
        }
        p = body + size;
        if (size & 1) {
            if (p < end) {
                ++p;
            } else {
                RiffEvent m;
                m.kind = RiffEvent::Kind::PadMissing;
                m.depth = depth;
                out.push_back(m);
            }
        }
    }
}

} // namespace

Riff parse_riff(ByteView d)
{
    if (d.size() < 4 || std::memcmp(d.data(), "RIFF", 4) != 0)
        throw FormatError("not RIFF");
    Riff r;
    r.riff_size = read_u32(d, 4);
    r.form = four(d, 8);
    std::size_t end = 8 + std::size_t{r.riff_size};
    if (end > d.size()) {
        r.size_beyond_file = end - d.size();
        end = d.size();
    }
    walk(d, 12, end, 1, r.events);
    r.trailing = d.subspan(end);
    return r;
}

} // namespace pit
