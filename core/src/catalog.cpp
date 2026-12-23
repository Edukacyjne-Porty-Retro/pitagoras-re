#include "pit/catalog.hpp"

#include "pit/archive.hpp"
#include "pit/dump.hpp"
#include "pit/strings.hpp"

#include <algorithm>

namespace pit {

namespace {

Line upper(Line s)
{
    for (char& c : s)
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    return s;
}

Lines to_lines(const std::vector<Bytes>& recs)
{
    Lines out;
    out.reserve(recs.size());
    for (const auto& r : recs) out.emplace_back(r.begin(), r.end());
    return out;
}

bool ends_with_exf(const Line& name)
{
    const Line u = upper(name);
    return u.size() >= 4 && u.compare(u.size() - 4, 4, ".EXF") == 0;
}

Line q(const Line& s)
{
    return dump_quote(ByteView(reinterpret_cast<const std::uint8_t*>(s.data()), s.size()));
}

} // namespace

std::vector<TreeNode> parse_tree(const Lines& records)
{
    std::vector<TreeNode> out;
    for (const auto& r : records) {
        if (r == "/E/") break;
        TreeNode n;
        n.raw = r;
        n.marker = r.find_first_of("*%");
        if (n.marker == Line::npos) {
            n.marker = r.size();
        } else {
            n.section = r[n.marker] == '*';
            const std::size_t open = r.find('[', n.marker);
            n.label = r.substr(n.marker + 1, open == Line::npos ? Line::npos : open - n.marker - 1);
            if (open != Line::npos) {
                const std::size_t close = r.find(']', open);
                n.ids = r.substr(open + 1, close == Line::npos ? Line::npos : close - open - 1);
            }
        }
        out.push_back(std::move(n));
    }
    return out;
}

std::vector<TreeNode> shown_tree(const std::vector<TreeNode>& nodes,
                                 const std::function<bool(const TreeNode&)>& has_files)
{
    std::vector<TreeNode> out;
    for (const TreeNode& n : nodes)
        if (n.section || n.marker == n.raw.size() || has_files(n))
            out.push_back(n);
    constexpr char tee = '\xC3', corner = '\xC0';
    auto has = [](const Line& l, char c) { return l.find(c) != Line::npos; };
    for (std::size_t i = 1; i < out.size(); ++i) {
        const bool last = has(out[i].raw, tee) && i + 1 == out.size();
        const bool beforeSection = has(out[i - 1].raw, tee) && has(out[i].raw, '*');
        if (last || beforeSection) {
            Line& l = out[last ? i : i - 1].raw;
            l[l.find(tee)] = corner;
        }
    }
    return out;
}

Lines split_ids(const Line& ids)
{
    Lines out;
    std::size_t p = 0;
    while (true) {
        const std::size_t c = ids.find(',', p);
        out.push_back(ids.substr(p, c == Line::npos ? Line::npos : c - p));
        if (c == Line::npos) break;
        p = c + 1;
    }
    return out;
}

Scope parse_zk(ByteView data)
{
    Scope s;
    if (!data.empty()) s.scope = data[0];
    for (std::size_t i = 0; i < 10 && i + 1 < data.size(); ++i) s.checked[i] = data[i + 1] == 1;
    return s;
}

Line scope_bank(const Scope& s)
{
    return s.scope == 2 ? "pit-l.bnk" : "pit-p.bnk";
}

Lines scope_levels(const Scope& s, const Lines& mod)
{
    Lines out;
    const std::size_t first = s.scope == 2 ? 5 : 0;
    for (std::size_t k = 0; k < 5; ++k)
        if (s.checked[first + k] && first + k < mod.size() && mod[first + k] != "/E/") out.push_back(mod[first + k]);
    return out;
}

Lines pit_lst_levels(const Lines& records)
{
    Lines out;
    for (std::size_t i = 0; i < records.size() && records[i] != "/E/"; ++i) {
        if (records[i] == "E" && i + 1 < records.size()) {
            out.push_back(records[++i]);
            if (out.size() == 8) break;
        }
    }
    return out;
}

Line bank_name(ByteView data)
{
    Line s;
    for (std::uint8_t b : data) {
        if (b < 0x20) break;
        s.push_back(static_cast<char>(b));
    }
    return s;
}

Line wrd_value(const Lines& wrd, const std::string& key)
{
    for (const auto& r : wrd) {
        const std::size_t eq = r.find('=');
        if (eq == Line::npos) continue;
        Line k = r.substr(0, eq);
        while (!k.empty() && k.back() == ' ') k.pop_back();
        if (k != key) continue;
        const std::size_t a = r.find('"', eq), b = r.rfind('"');
        if (a == Line::npos || b <= a) return {};
        return r.substr(a + 1, b - a - 1);
    }
    return {};
}

DataFolder::DataFolder(std::string root) : root_(std::move(root)), files_(list_folder(root_)) {}

DataFolder::Arc& DataFolder::open(const Line& archive)
{
    const Line key = upper(archive);
    if (auto it = archives_.find(key); it != archives_.end()) return it->second;
    Arc& a = archives_[key];
    for (const auto& f : files_) {
        if (upper(f) != key) continue;
        try {
            a.data = read_file(root_ + "/" + f);
            const Archive parsed = parse_archive(ByteView(a.data.data(), a.data.size()));
            for (const auto& e : parsed.entries) {
                a.order.push_back(upper(Line(e.name.begin(), e.name.end())));
                a.members.emplace(a.order.back(), e.data);
            }
            a.ok = true;
        } catch (const std::exception&) {
            a.members.clear();
            a.order.clear();
        }
        break;
    }
    return a;
}

const ByteView* DataFolder::member(const Line& archive, const Line& name)
{
    Arc& a = open(archive);
    const auto it = a.members.find(upper(name));
    return it == a.members.end() ? nullptr : &it->second;
}

int DataFolder::member_index(const Line& archive, const Line& name)
{
    const Arc& a = open(archive);
    const Line key = upper(name);
    for (std::size_t i = 0; i < a.order.size(); ++i)
        if (a.order[i] == key)
            return static_cast<int>(i + 1);
    return 0;
}

Lines DataFolder::records(const Line& archive, const Line& name)
{
    const ByteView* m = member(archive, name);
    if (!m) return {};
    try {
        return to_lines(parse_strings(*m, ends_with_exf(name) ? exf_xor_key : 0));
    } catch (const FormatError&) {
        return {};
    }
}

std::vector<ChooserEntry> chooser_entries(DataFolder& folder, const Lines& levels, const Line& ids, bool examples)
{
    std::vector<ChooserEntry> out;
    const Lines keys = split_ids(ids);
    for (const auto& level : levels) {
        const Lines list = folder.records(level, "list.dat");
        const Lines name = folder.records(level, "name.dat");
        const Line levelName = name.empty() ? Line() : name.front();
        // The first record is the archive number; entries run to "/E/".
        for (std::size_t i = 1; i < list.size() && list[i] != "/E/"; ++i) {
            const Line& r = list[i];
            const std::size_t hash = r.find('#');
            const Line key = r.substr(0, hash);
            const Line member = hash == Line::npos ? Line() : r.substr(hash + 1);
            for (const auto& id : keys) {
                if (id.empty() || key.find(id) == Line::npos) continue;
                const Lines recs = folder.records(level, member);
                if (recs.empty()) continue;  // a file that cannot be read is left out [unconfirmed]
                const bool ex = recs.front().substr(0, 20).find("\\ex") != Line::npos;
                if (ex == examples) out.push_back({level, member, levelName});
            }
        }
    }
    return out;
}

std::string catalog_dump(const std::string& root)
{
    DataFolder folder(root);
    std::string out = "pitagoras-catalog 1\n";
    const Lines mod = folder.records("CONTROL.DAT", "MOD.DAT");
    for (std::uint8_t scope = 1; scope <= 2; ++scope) {
        Scope s;
        s.scope = scope;
        s.checked.fill(true);
        const Line bank = scope_bank(s);
        const Lines levels = scope_levels(s, mod);
        out += "scope " + std::to_string(scope) + " bank=" + q(bank) + "\n";
        for (const auto& l : levels) {
            const Lines name = folder.records(l, "name.dat");
            out += "  level " + q(l) + " name=" + q(name.empty() ? Line() : name.front()) + "\n";
        }
        for (const char* tree : {"MTREE.DAT", "MPODR.DAT"}) {
            const std::vector<TreeNode> nodes = parse_tree(folder.records(bank, tree));
            out += "  tree " + std::string(tree) + " nodes=" + std::to_string(nodes.size()) + "\n";
            for (std::size_t i = 0; i < nodes.size(); ++i) {
                const TreeNode& n = nodes[i];
                out += "    node " + std::to_string(i) + " marker=" + std::to_string(n.marker)
                       + " section=" + (n.section ? "1" : "0") + " label=" + q(n.label) + " ids=" + q(n.ids) + "\n";
                if (std::string(tree) != "MTREE.DAT" || n.marker == n.raw.size() || n.section) continue;
                for (bool ex : {false, true}) {
                    const auto entries = chooser_entries(folder, levels, n.ids, ex);
                    out += std::string("      ") + (ex ? "examples" : "exercises") + "=" + std::to_string(entries.size())
                           + "\n";
                    for (const auto& e : entries)
                        out += "        " + q(e.archive) + " " + q(e.member) + " " + q(e.level) + "\n";
                }
            }
        }
    }
    return out;
}

} // namespace pit
