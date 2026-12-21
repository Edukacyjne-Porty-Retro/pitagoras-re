// Core unit tests on synthetic data only (the original's files are never needed in CI).
// The whole-folder check against the Python reference reader is tools/check.sh.

#include "pit/archive.hpp"
#include "pit/bmp.hpp"
#include "pit/cp1250.hpp"
#include "pit/dump.hpp"
#include "pit/markup.hpp"
#include "pit/riff.hpp"
#include "pit/strings.hpp"
#include "pit/version.hpp"

#include <cstdio>
#include <functional>
#include <string>

namespace {

int failures = 0;

void check(bool ok, const char* what)
{
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

bool throws(const std::function<void()>& f)
{
    try {
        f();
    } catch (const pit::FormatError&) {
        return true;
    }
    return false;
}

pit::ByteView v(const pit::Bytes& b)
{
    return {b.data(), b.size()};
}

void put16(pit::Bytes& b, unsigned v)
{
    b.push_back(static_cast<std::uint8_t>(v));
    b.push_back(static_cast<std::uint8_t>(v >> 8));
}

void put32(pit::Bytes& b, unsigned long v)
{
    put16(b, static_cast<unsigned>(v & 0xFFFF));
    put16(b, static_cast<unsigned>(v >> 16));
}

void puts_(pit::Bytes& b, const std::string& s)
{
    b.insert(b.end(), s.begin(), s.end());
}

void test_cp1250()
{
    check(pit::cp1250_to_utf8(pit::Bytes{'Z', 0xB9, 0xBF, 0xF3, 0xB3, 0xE6}) == "Zążółć", "cp1250 Polish letters");
    check(!pit::cp1250_defined(0x81) && !pit::cp1250_defined(0x98) && pit::cp1250_defined(0x80), "cp1250 undefined bytes");
    check(pit::cp1250_to_utf8(pit::Bytes{0x81}) == "\xEF\xBF\xBD", "cp1250 undefined becomes U+FFFD");
    check(pit::dump_quote(v(pit::Bytes{'a', '"', '\\', 0x09, 0x81, 0xB9})) == "\"a\\\"\\\\\\x09\\x81ą\"", "dump quoting");
}

pit::Bytes make_archive(const char* magic)
{
    // Two members "A.DAT" = "xyz" and "B" = "", data right after the directory.
    pit::Bytes b(magic, magic + 5);
    put16(b, 2);
    const std::size_t dir_end = 7 + (1 + 5 + 8) + (1 + 1 + 8);
    b.push_back(5);
    puts_(b, "A.DAT");
    put32(b, dir_end - 5);
    put32(b, 3);
    b.push_back(1);
    puts_(b, "B");
    put32(b, dir_end + 3 - 5);
    put32(b, 0);
    puts_(b, "xyz");
    return b;
}

void test_archive()
{
    const pit::Bytes brf = make_archive("\x01" "BRF" "\x01");
    const pit::Archive a = pit::parse_archive(v(brf));
    check(a.magic == "BRF" && a.count == 2 && a.dir_end == brf.size() - 3, "archive header");
    check(a.entries.size() == 2 && std::string(a.entries[0].data.begin(), a.entries[0].data.end()) == "xyz",
          "archive offsets count from byte 5");
    check(a.entries[1].data.empty(), "archive empty member");
    check(pit::parse_archive(v(make_archive("GTSYS"))).magic == "GTSYS", "archive GTSYS magic");

    pit::Bytes cut = brf;
    cut.pop_back();
    check(throws([&] { pit::parse_archive(v(cut)); }), "archive member beyond end throws");
    pit::Bytes many(brf.begin(), brf.begin() + 5);
    put16(many, 0x400);
    check(throws([&] { pit::parse_archive(v(many)); }), "archive count above 0x3FF throws");
    check(throws([&] { pit::parse_archive(v(pit::Bytes{'X', 'Y'})); }), "non-archive throws");
}

void test_strings()
{
    const pit::Bytes plain{3, 'a', 'b', 'c', 0, 3, '/', 'E', '/'};
    const auto recs = pit::parse_strings(v(plain));
    check(recs.size() == 3 && recs[1].empty() && recs[2] == pit::Bytes{'/', 'E', '/'}, "plain short strings");
    const pit::Bytes exf{2, '>' , 'A'};
    check(pit::parse_strings(v(exf), pit::exf_xor_key)[0] == pit::Bytes{':', 'E'}, "EXF strings XOR 4");
    check(throws([] { pit::parse_strings(v(pit::Bytes{5, 'a'})); }), "cut-short string throws");
}

pit::Bytes make_bmp(unsigned bpp, unsigned w, unsigned h, unsigned clr_used, unsigned off_bits)
{
    pit::Bytes b{'B', 'M'};
    const std::size_t pal = bpp == 24 ? 0 : std::size_t{1} << bpp;
    const std::size_t stride = (w * bpp + 31) / 32 * 4;
    put32(b, static_cast<unsigned long>(54 + 4 * pal + stride * h));
    put16(b, 0);
    put16(b, 0);
    put32(b, off_bits);
    put32(b, 40);
    put32(b, w);
    put32(b, h);
    put16(b, 1);
    put16(b, bpp);
    put32(b, 0);
    put32(b, static_cast<unsigned long>(stride * h));
    put32(b, 0);
    put32(b, 0);
    put32(b, clr_used);
    put32(b, 0);
    b.resize(54 + 4 * pal + stride * h, 0x11);
    return b;
}

void test_bmp()
{
    // 24 bpp with biClrUsed = 2^24 (as in tlopit*.btm): no palette, pixels right after the header.
    const pit::Bytes bg = make_bmp(24, 3, 2, 1u << 24, 54);
    const pit::Bmp b = pit::parse_bmp(v(bg));
    check(b.palette_count == 0 && b.stride == 12 && b.pixels.size() == 24 && b.pixels_offset == 54, "BMP 24 bpp");
    // 8 bpp: 256 entries even if biClrUsed says fewer, and bfOffBits is not used.
    const pit::Bytes p8 = make_bmp(8, 5, 1, 16, 1234);
    const pit::Bmp c = pit::parse_bmp(v(p8));
    check(c.palette_count == 256 && c.pixels_offset == 54 + 1024 && c.stride == 8, "BMP 8 bpp like the EXE");
    pit::Bytes cut = bg;
    cut.pop_back();
    check(throws([&] { pit::parse_bmp(v(cut)); }), "BMP short pixels throws");
}

void test_riff()
{
    // WAV whose RIFF size claims 8 bytes too many and whose odd data chunk has no pad byte.
    pit::Bytes w;
    puts_(w, "RIFF");
    put32(w, 4 + 8 + 16 + 8 + 3 + 8);
    puts_(w, "WAVE");
    puts_(w, "fmt ");
    put32(w, 16);
    put16(w, 1);
    put16(w, 1);
    put32(w, 11025);
    put32(w, 11025);
    put16(w, 1);
    put16(w, 8);
    puts_(w, "data");
    put32(w, 3);
    puts_(w, "\x80\x81\x82");
    const pit::Riff r = pit::parse_riff(v(w));
    check(std::string(r.form.begin(), r.form.end()) == "WAVE" && r.size_beyond_file == 8, "RIFF size beyond file");
    check(r.events.size() == 3 && r.events[2].kind == pit::RiffEvent::Kind::PadMissing, "RIFF missing pad byte");

    pit::Bytes avi = w;
    avi[4] = static_cast<std::uint8_t>(avi[4] - 8);  // RIFF size now matches the 47 bytes written
    avi.push_back(0);                                // bytes after the RIFF chunk count as trailing,
    avi.insert(avi.end(), 5, 0xFF);                  // like the AVIs' padding to 512 bytes
    const pit::Riff t = pit::parse_riff(v(avi));
    check(t.size_beyond_file == 0, "RIFF size within file");
    check(!t.trailing.empty(), "RIFF trailing bytes");
}

void test_markup()
{
    using pit::Lines;
    // One exercise with the loader's quirks: fields found anywhere in the question, \points outside
    // \begin answer, a duplicate header line, blank lines, a help block with a \scale and no \window.
    const Lines exf = {
        "[TP] 5abc", "[TP] 5abc", "", "\\begin exercise", "\\globalexit", "[TL] Title of it",
        "\\begin text", "Ex text, $x=1$", "\\end text", "\\begin question", "[TL] Q title",
        "\\points 4", "\\begin answer", "\\length 5", "/W/ 3", "/C/ 1 2", "/C/ 7", "\\end answer",
        "\\begin help", "[NX]", "\\lose 2", "\\scale 0,0,1,1", "\\draw 0,0,1,1", "Help $\\circ$", "\\end help",
        "\\end question", "\\end exercise", "", ":E"};
    const pit::ExerciseFile f = pit::parse_exf(exf);
    check(f.code == "5abc" && !f.ex && f.errors.empty() && f.exercises.size() == 1, "EXF header and exercise");
    const pit::Exercise& ex = *f.exercises[0];
    check(ex.globalexit && !ex.disabled && ex.title == "tle of it", "EXF title drops 7 characters like the EXE");
    check(ex.text && ex.text->size() == 1 && ex.questions.size() == 1, "EXF exercise text");
    const pit::Question& q = ex.questions[0];
    check(q.points == "4" && q.length == "5" && q.weight == "3" && !q.evaluate, "EXF question numbers");
    check(q.answers == Lines{"12", "7"}, "EXF answers lose their spaces");
    check(q.help && q.help->size() == 7 && (*q.help)[2] == "\\window 0,0,35,7" && q.help->back() == " ",
          "EXF help gets a default window and a padding line");
    check(pit::classify("[NX]").cls == pit::LineClass::Page && pit::classify("\\lose 2").detail == "2",
          "line classes");
    check(pit::classify(".play a b.wav").detail == "ab.wav" && pit::classify("\\half").cls == pit::LineClass::Picture,
          "sound and inert lines");
    check(pit::picture_matches("\\textcolor 0,0,255") == std::vector<std::string>{"\\TEXTCOLOR", "\\text"},
          "picture keywords match as substrings");
    check(pit::math_commands("a \\pi $\\frac{1}{2}\\,x$") == Lines{"\\frac", "\\,"}, "math commands only inside $");
    check(pit::math_known("\\frac") && !pit::math_known("\\circ"), "math command table");
    check(pit::pascal_val("-12") == -12 && pit::pascal_val("$1F") == 31 && !pit::pascal_val("1x"), "Pascal Val");

    const Lines broken = {"[TP] x", "\\begin exercise", "\\end exercise", ":E"};
    const pit::ExerciseFile g = pit::parse_exf(broken);
    check(g.errors.size() == 1 && !g.exercises[0], "EXF exercise without \\points fails alone");
    check(throws([] { pit::parse_exf(Lines{}); }), "empty EXF throws");

    const auto topics = pit::parse_textbook(Lines{".topic A_b", ".ex tas", "x", ".topic C", "/E/", "ignored"});
    check(topics.size() == 2 && topics[0].first == "A_b" && topics[0].second.size() == 2, "textbook topics");
    const auto defs = pit::parse_dict(Lines{"/def T", "line", "/pict a .bmp", "/end", "/E/"});
    check(defs.size() == 1 && defs[0].pict == "a.bmp" && defs[0].lines.size() == 1, "glossary entries");
}

} // namespace

int main()
{
    check(!pit::port_version().empty(), "port_version is not empty");
    test_cp1250();
    test_archive();
    test_strings();
    test_bmp();
    test_riff();
    test_markup();
    if (failures == 0)
        std::puts("all core tests passed");
    return failures == 0 ? 0 : 1;
}
