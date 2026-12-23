#pragma once

// What the student can choose from (docs/catalog.md): the topic trees of the banks, the scope set
// in "Zakres" with the levels it switches on, and the exercise files the chooser ("Lista zadań")
// lists for a topic. The Python twin is tools/pitmarkup.py (catalog); both print the same dump.

#include "pit/bytes.hpp"
#include "pit/markup.hpp"

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace pit {

// One line of MTREE.DAT or MPODR.DAT: box characters, then `*NAME[ids]` (a section) or
// `%Name[id]` (a topic).
struct TreeNode {
    Line raw;               // the line as stored
    std::size_t marker{};   // index of '*' or '%'; raw.size() when the line has neither
    bool section{};         // '*'
    Line label;             // after the marker, up to '[' (or the end)
    Line ids;               // between '[' and the next ']' (empty without brackets)
};

// Records up to "/E/" (or the end).
std::vector<TreeNode> parse_tree(const Lines& records);

// The Zadania tree as Tematy shows it (docs/catalog.md#the-zadania-tree-of-a-scope): the topics for
// which has_files is false removed (sections stay), then, for each line i from the second on, the
// first ├ of line i − 1 made └ when line i is a section and line i − 1 has a ├, and the last line's
// first ├ made └ [code 1000:0365, 1000:3d85].
std::vector<TreeNode> shown_tree(const std::vector<TreeNode>& nodes,
                                 const std::function<bool(const TreeNode&)>& has_files);

// The ids of a node, split at ','.
Lines split_ids(const Line& ids);

// The "Zakres" settings (ZK.DAT): the scope (1 basic, 2 advanced) and ten check boxes, five per
// scope. Missing bytes leave the defaults (scope 1, boxes off).
struct Scope {
    std::uint8_t scope = 1;
    std::array<bool, 10> checked{};
};
Scope parse_zk(ByteView data);

// The bank of a scope ("pit-p.bnk", "pit-l.bnk") and the level archives it switches on: the
// MOD.DAT entries of its five check boxes that are ticked, in order.
Line scope_bank(const Scope& s);
Lines scope_levels(const Scope& s, const Lines& mod);

// PIT.LST: the archives after each "E" record, at most 8, up to "/E/".
Lines pit_lst_levels(const Lines& records);

// BANK.CFG: the bank archive's name (the file's bytes up to the first control byte).
Line bank_name(ByteView data);

// PIT.WRD `KEY = "value"` lines: the value of key, empty when missing.
Line wrd_value(const Lines& wrd, const std::string& key);

// One exercise file the chooser lists.
struct ChooserEntry {
    Line archive;  // level archive, as named in the level list
    Line member;   // as written in LIST.DAT
    Line level;    // the level's NAME.DAT first record ("klasa 7")
};

// The archives of a data folder, opened on demand, with member lookup ignoring case.
class DataFolder {
public:
    explicit DataFolder(std::string root);
    // nullptr when the archive or member is missing or damaged.
    const ByteView* member(const Line& archive, const Line& name);
    Lines records(const Line& archive, const Line& name);  // empty when missing; EXF decoded
    // The member's 1-based entry in the archive's directory, names compared without case; 0 when
    // missing (10c0:01f4).
    int member_index(const Line& archive, const Line& name);
    const std::string& root() const { return root_; }

private:
    struct Arc {
        Bytes data;
        std::map<Line, ByteView> members;  // upper-cased name
        std::vector<Line> order;           // upper-cased names in directory order
        bool ok{};
    };
    Arc& open(const Line& archive);
    std::string root_;
    std::vector<std::string> files_;
    std::map<Line, Arc> archives_;  // upper-cased name
};

// The chooser's files for a topic's ids (docs/catalog.md#the-chooser): every LIST.DAT entry of the
// levels, in level order, whose key contains one of the ids, once per id it contains; kept when its
// first line has "\ex" in its first 20 bytes exactly when `examples` is set.
std::vector<ChooserEntry> chooser_entries(DataFolder& folder, const Lines& levels, const Line& ids, bool examples);

// The canonical catalog dump of a folder: both scopes with all boxes ticked, their trees and every
// topic's chooser lists.
std::string catalog_dump(const std::string& folder);

} // namespace pit
