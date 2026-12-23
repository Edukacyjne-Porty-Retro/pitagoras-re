// Core unit tests on synthetic data only (the original's files are never needed in CI).
// The whole-folder check against the Python reference reader is tools/check.sh.

#include "pit/answer.hpp"
#include "pit/answerfield.hpp"
#include "pit/archive.hpp"
#include "pit/catalog.hpp"
#include "pit/evaluate.hpp"
#include "pit/help.hpp"
#include "pit/bmp.hpp"
#include "pit/cp1250.hpp"
#include "pit/dump.hpp"
#include "pit/markup.hpp"
#include "pit/ne.hpp"
#include <cmath>
#include "pit/mathlayout.hpp"
#include "pit/picture.hpp"
#include "pit/results.hpp"
#include "pit/riff.hpp"
#include "pit/scoring.hpp"
#include "pit/strings.hpp"
#include "pit/tests.hpp"
#include "pit/version.hpp"

#include <cfloat>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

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


std::vector<std::string> layout(const std::string& line, int* height = nullptr)
{
    std::vector<pit::DrawOp> ops;
    const int h = pit::layout_text_line(line, 0, 0, pit::FixedMetrics{}, {}, &ops);
    if (height) *height = h;
    std::vector<std::string> out;
    for (const auto& op : ops) out.push_back(pit::describe(op));
    return out;
}

void test_layout()
{
    // Expected values worked out by hand from docs/render.md with the fixed metrics
    // (heights 16/14/19, widths 6/5/7).
    check(pit::math_prepare("a+b") == "|a|+|b|", "math: operators get bars");
    check(pit::math_prepare("\\frac{1}{2}") == "|\\frac{1|}{2|}|", "math: bar before } after a digit");
    check(pit::math_prepare("U") == "|\xc8|", "math: capital U is a union sign");
    check(pit::math_prepare("\\leftarrow").find("\xa4||ftarrow") != std::string::npos,
          "math: \\le is replaced before \\leftarrow");

    int h = 0;
    auto ops = layout("ab", &h);
    check(h == 20 && ops == std::vector<std::string>{"text base 0,3 \"a\"", "text base 6,3 \"b\""},
          "layout: plain text line");

    ops = layout("$x^2$", &h);
    check(h == 20 && ops == std::vector<std::string>{"text base 0,7 \" \"", "text base 6,7 \"x\"",
                                                     "text small 12,3 \"2\"", "text base 17,7 \" \""},
          "layout: one-character exponent");

    ops = layout("$\\frac{1}{2}$", &h);
    check(h == 37 && ops == std::vector<std::string>{"text base 0,13 \" \"", "text base 6,3 \"1\"",
                                                     "text base 12,3 \" \"", "text base 6,21 \"2\"",
                                                     "text base 12,21 \" \"", "line 6,21,16,21",
                                                     "text base 18,13 \" \""},
          "layout: fraction");

    // Measuring advances '|' by its own width, drawing by a space's: a fraction is as wide as its
    // parts measured with '|' (3 here), so "1|" over "2|" makes the bar 6 + 3 - 2 = 7 px.
    struct NarrowBar final : pit::FontMetrics {
        int height(pit::FontId f) const override { return pit::FixedMetrics{}.height(f); }
        int width(pit::FontId f, unsigned char c) const override
        {
            return c == '|' ? 3 : pit::FixedMetrics{}.width(f, c);
        }
    };
    std::vector<pit::DrawOp> fops;
    pit::layout_math("\\frac{1}{2}", 0, 0, NarrowBar{}, {}, &fops);
    bool bar7 = false;
    for (const auto& op : fops)
        if (op.kind == pit::DrawOp::Kind::Polyline && op.points.size() == 4)
            bar7 = op.points[2] - op.points[0] == 7;
    check(bar7, "layout: fraction width measures '|' as itself");

    const pit::MathBox b = pit::layout_math("\\sqrt{x}", 0, 0, pit::FixedMetrics{}, {}, nullptr);
    check(b.width == 6 + 3 * 6 + (6 + 6) + 6 && b.height == 18 && b.up == 2, "layout: root box");
}

} // namespace

void test_picture()
{
    // Arguments (docs/render.md#the-interpreter): an empty field takes the next one; with a '$'
    // the text is cut there, its spaces removed and an 'a' appended.
    check(pit::picture_field("\\draw 0.2,0.8,0.7,0.6", 3) == "0.7", "picture: third field");
    check(pit::picture_field("\\draw 1,,3", 2) == "3", "picture: empty field reads the next");
    check(pit::picture_field("\\text 1 ,2,$x$", 3) == "a", "picture: '$' cuts, 'a' appended");
    check(pit::picture_number("-s(3)") == 0 && pit::picture_number("2s(4)") == 2 && pit::picture_number("1/6") == pit::r48(1.0 / 6),
          "picture: fields through the evaluator, s( unread");

    const pit::FixedMetrics m;
    std::vector<pit::DrawOp> ops;
    check(pit::layout_picture({"\\window 1,1,9,9", "\\draw 0,0,1,1"}, 2, m, &ops) == 0 && ops.empty(),
          "picture: two-line blocks are skipped");

    // The square of the textbook's "Czworokat", worked out by hand: the window becomes
    // left 10, right 420, height 130 (sx = 410/3, sy = 130); the nearest mapped y (v = 0.1) is 23
    // below the line top, so the picture is drawn 23 higher and D lands on y = 2.
    const std::vector<std::string> square = {
        "\\window 3,1,63,9", "\\scale 0,0,3,1", "\\draw 0.2,0.8,0.8,0.8", "\\dotted",
        "\\draw 0.2,0.8,0.8,0.2", "\\text 0.2,0.1,D"};
    ops.clear();
    const int advance = pit::layout_picture(square, 2, m, &ops);
    std::vector<std::string> got;
    for (const auto& op : ops) got.push_back(pit::describe(op));
    check(advance == 124, "picture: page advance is the window height - 6");
    check(got == std::vector<std::string>{"clip 10,-11,424,122", "line 37,93,119,93",
                                          "dots 37,93,119,15", "text base 37,2 \"D\"", "clip none"},
          "picture: square operations");
    check(pit::layout_picture(square, 2, m, nullptr, pit::PictureAdvance::Lowest) == 108,
          "picture: textbook advance is the lowest y + 17");

    // The picture pane (render.md#the-picture-pane): windows keep their place (left 7, top
    // 30 + round(17.5) = 48, right 147, bottom 30 + round(157.5) = 188; 14 pixels a unit), and
    // the pane is sized from the largest mapped x and y within the window: B lies outside it.
    ops.clear();
    const pit::PaneSize pane = pit::layout_pane(
        {"\\window 1,1,21,9", "\\scale -5,5,5,-5", "\\text 4,-4,A", "\\text 6,-6,B"}, m, &ops);
    got.clear();
    for (const auto& op : ops) got.push_back(pit::describe(op));
    check(got == std::vector<std::string>{"clip 7,48,151,191", "text base 133,174 \"A\"",
                                          "text base 161,202 \"B\"", "clip none"},
          "pane: operations");
    check(pane.width == 133 + 50 && pane.height == 174 + 60, "pane: size from the largest mapped x and y");

    // Reals are stored as Turbo Pascal Reals (render.md, "Numbers"): sx = 410/3 is stored too
    // large, so X(0.75) = 10 + 0.75 * sx lies above 112.5 and rounds to 113 (a double gives 112).
    ops.clear();
    pit::layout_picture({"\\window 3,0,63,9", "\\scale 0,0,3,1", "\\text 0.75,0.5,A"}, 2, m, &ops);
    check(ops.size() >= 2 && pit::describe(ops[1]).rfind("text base 113,", 0) == 0,
          "picture: a stored Real decides the tie at 112.5");

    // Arguments are expressions (the plots use fractions of pi).
    check(std::abs(pit::picture_number("1/6") - 1.0 / 6) < 1e-12, "picture: 1/6");
    check(std::abs(pit::picture_number("-1/3") + 1.0 / 3) < 1e-12, "picture: -1/3");
    check(pit::picture_number("2*3+1") == 7, "picture: 2*3+1");

    // Plots (render.md, "Function plots"). Window 1,1,21,9 on a page: 130 x 130 pixels, scale
    // -5..5, so 13 pixels a unit; the highest plotted point lies 10 below the line top, so the
    // picture moves up by 10 and the window's top is at y = 2.
    const auto plot = [&](const char* cmd) {
        std::vector<pit::DrawOp> o;
        pit::layout_picture({"\\window 1,1,21,9", "\\scale -5,-5,5,5", cmd}, 2, m, &o);
        std::vector<std::string> d;
        for (const auto& op : o) d.push_back(pit::describe(op));
        return d;
    };
    // \cos adds p3 to x: with p3 = 0 it still draws cos x; at x = -5, y = 2 + (5 - cos 5) * 13.
    const auto cosine = plot("\\cos 0,1,0,0");
    check(cosine.size() >= 2 && cosine[cosine.size() - 2].rfind("line 10,63,10,63,11,64,", 0) == 0,
          "picture: \\cos reads p3 + x");
    // \ftrln with p8 = 1 ends with the line y = p5 x + p6 across the scale.
    const auto ftrln = plot("\\ftrln 0,1,1,0,1,0,1,1");
    check(ftrln.size() >= 2 && ftrln[ftrln.size() - 2] == "line 10,132,140,2",
          "picture: \\ftrln straight line");
}

// One test per rule of docs/answers.md.
void test_answers()
{
    auto ev = [](const char* t) { return pit::evaluate(t); };
    check(ev("2+3*4").value == 14 && ev("2-3-4").value == -5 && ev("12/3/2").value == 2, "eval: precedence, left to right");
    check(ev("(2+3").value == 5 && ev("(2+3").error == 0, "eval: missing ) is not an error");
    check(ev("2^3^2").value == 64 && ev("(-2)^3").value == 8 && ev("-2^2").value == 4, "eval: ^ by exp(y ln|x|)");
    check(ev("0^2").error == 3, "eval: 0^ leaves the exponent unread");
    check(ev("SQRT4").value == 2 && ev("sqrt(9)").value == 3 && ev("k3").value == 9 && ev("abs-2").value == -2,
          "eval: functions take a primary");
    check(ev("fact5").value == 120 && ev("fact0").value == 1 && ev("fact3.9").value == 6, "eval: FACT truncates");
    check(ev("log100").value == 2 && ev("ln1").value == 0 && ev("exp0").value == 1, "eval: LOG, LN, EXP");
    check(ev("2x").value == 2 && ev("2x").error == 2 && ev("s(3)").value == 0 && ev("s(3)").error == 1,
          "eval: unknown text stops reading");
    check(ev(".5").value == 0.5 && ev("+3").value == 3 && ev("2E3").value == 2000 && ev("2+ 3").value == 5,
          "eval: leading . and +, exponent, spaces");
    check(ev("pi").value == pit::r48(3.14) && ev("PI").error != 0, "eval: lower-case pi is 3.14");
    check(ev("1/0").fault && ev("sqrt(-1)").fault && ev("ln0").fault, "eval: runtime errors are faults");
    check(pit::r48(410.0 / 3) > 410.0 / 3 && pit::pascal_fixed(0.125, 2) == "0.13" && pit::pascal_fixed(-0.5, 0) == "-1",
          "Real rounding and Str rounding half up");

    check(pit::prepare_typed("12\\sqrt{3}") == "12*sqrt(3)" && pit::prepare_typed("2\\sqrt{3}") == "2sqrt(3)" &&
              pit::prepare_typed("12\\frac{1}{3}") == "12+(1)/(3)" &&
              pit::prepare_typed("| 5 |") == "5",
          "answer: preparing the typed text");
    check(pit::prepare_typed_evaluate("2p") == "2*pi" && pit::prepare_typed_evaluate("p2") == "pi*2" &&
              pit::prepare_typed_evaluate("3(2)") == "3*(2)" && pit::prepare_typed_evaluate("\xeb") == "pi*" && pit::prepare_typed_evaluate("\xeb+1") == "pi+1",
          "answer: \\evaluate rewrites");
    check(pit::check_answer("||\xeb|", {"p"}, true) == pit::Verdict::Correct &&
              pit::check_answer("0", {"p"}, true) == pit::Verdict::Correct,
          "answer: a lone pi and 0 both match p (observed in the original, AN-FP-03)");
    using V = pit::Verdict;
    auto ck = [](const char* t, std::vector<std::string> c, bool e) { return pit::check_answer(t, c, e); };
    check(ck("0.5", {"1/2"}, true) == V::Correct && ck("2/4", {"1/2"}, true) == V::Correct &&
              ck("0,5", {"1/2"}, true) == V::Correct && ck("0.333", {"1/3"}, true) == V::Wrong,
          "answer: \\evaluate compares Reals exactly");
    check(ck("2\\sqrt{3}", {"2s(3)"}, true) == V::Correct && ck("31p/18", {"31p/18"}, true) == V::Correct &&
              ck("2x", {"2"}, true) == V::BadExpression,
          "answer: \\evaluate roots, pi and bad expressions");
    check(ck("1,5", {"1.5"}, false) == V::Wrong && ck("1,5", {"1.5", "1,5"}, false) == V::Correct &&
              ck("T", {"t"}, false) == V::Correct,
          "answer: text compare, upper-cased, alternatives in order");
    check(ck("(-5)", {"-5"}, false) == V::Correct && ck("(2+3)", {"2+3"}, false) == V::Wrong &&
              ck("(1)/(2)", {"1/2"}, false) == V::Correct,
          "answer: brackets around plain terms");
    check(ck("2+x", {"x+2"}, false) == V::Correct && ck("y=1+2x", {"y=2x+1"}, false) == V::Correct &&
              ck("2x", {"x+y"}, false) == V::Correct && ck("x+3", {"x+2"}, false) == V::Wrong,
          "answer: equal as functions, all variables alike");
    check(!pit::equal_as_functions("5", "5"), "answer: no variable, no function test");
}

void test_scoring()
{
    using pit::ExerciseEnd;
    using pit::WrongOutcome;
    // \points 3, /W/ 2; \points 4, /W/ 0
    pit::ExerciseScore s({3, 4}, {2, 0}, false);
    check(s.total() == 7 && s.obtainable(0) == 3 && s.next_open() == 0, "score starts at \\points");
    s.hint_shown(0, 2);
    check(s.obtainable(0) == 1, "hint lowers the points by \\lose");
    s.hint_shown(0, 5);
    check(s.obtainable(0) == 0 && !s.done(0), "hint never goes below 0");
    check(s.wrong(0) == WrongOutcome::Closed && s.done(0), "wrong with nothing left closes");
    check(s.next_open() == 1, "next open question from the start");
    check(s.wrong(1) == WrongOutcome::TryAgain && s.obtainable(1) == 4, "/W/ 0: unlimited tries");
    s.correct(1);
    check(s.next_open() == -1, "all done");
    check(s.earned(ExerciseEnd::AllCorrectLast) == 4 && s.percent(ExerciseEnd::AllCorrectLast) == 57,
          "score: 4 of 7 is 57%");
    check(s.earned(ExerciseEnd::Failed) == 0, "niedostateczny scores 0");

    pit::ExerciseScore w({5}, {2}, false);
    check(w.wrong(0) == WrongOutcome::TryAgain && w.obtainable(0) == 3, "wrong: minus /W/");
    check(w.wrong(0) == WrongOutcome::TryAgain && w.obtainable(0) == 1, "wrong again");
    check(w.wrong(0) == WrongOutcome::Closed && w.obtainable(0) == 0, "wrong: 1 - 2 < 1 closes");

    pit::ExerciseScore g({2, 2}, {0, 0}, true);
    g.correct(0);
    check(g.earned(ExerciseEnd::Other) == 0, "\\globalexit: leaving early scores 0");
    pit::ExerciseScore n({2, 2}, {0, 0}, false);
    n.correct(0);
    check(n.earned(ExerciseEnd::Other) == 2 && n.percent(ExerciseEnd::Other) == 50,
          "without \\globalexit leaving keeps the done questions");

    check(n.leave() == ExerciseEnd::Other, "leave: two questions, no \\globalexit, no box");
    check(g.leave() == ExerciseEnd::Failed, "leave: \\globalexit gives niedostateczny");
    pit::ExerciseScore one({3}, {2}, false);
    check(!one.touched() && !one.leave(), "leave untouched: nothing stored");
    one.hint_shown(0, 0);
    check(one.leave() == ExerciseEnd::Failed, "leave after a hint, one question: niedostateczny");
    pit::ExerciseScore one2({3}, {2}, false);
    one2.wrong(0);
    check(one2.leave() == ExerciseEnd::Failed && one2.percent(*one2.leave()) == 0,
          "leave after a wrong answer: niedostateczny, 0% (observed, 7SYM-01)");

    {
        const auto a = pit::hint_paging({"\\inside", "\\lose 1", "a", "[NX]", "\\lose 2", "b", "[NX]",
                                         "\\lose 1", "c"});
        check(!a.first_free && a.costs == std::vector<int>{1, 2, 1},
              "hints: each click reveals up to [NX] and costs its \\lose (FU-TR-09, 5 -> 1 observed)");
        const auto b = pit::hint_paging({"[NX]", "\\firstfree", "\\lose 3", "a", "[NX]", "\\lose 1 0", "b"});
        check(b.first_free && b.costs == std::vector<int>{10}, "hints: leading [NX] dropped, \\firstfree page free, spaces taken out");
        const auto c = pit::hint_paging({"a", "[NX]", "b", "[NX]"});
        check(c.costs == std::vector<int>{0, 0}, "hints: pages without \\lose cost nothing; a closing [NX] ends a page");
        check(pit::hint_paging({}).costs.empty(), "hints: none");
        using Shown = std::vector<std::size_t>;
        check(a.shown == Shown{0, 4, 7, 9} && a.lines.size() == 9, "hints: lines shown after each click");
        check(b.shown == Shown{4, 6} && b.lines.size() == 6 && b.lines[0] == "\\firstfree",
              "hints: the free page is shown at once; the leading [NX] line is not paged");
    }

    {
        // FU-TR-09 under Wine: wrong then right on q1, one hint (\lose 1) and right on q2
        pit::ExerciseScore r({5, 5}, {2, 2}, true);
        r.wrong(0);
        r.correct(0);
        r.hint_shown(1, 1);
        r.correct(1);
        check(r.next_open() == -1 && r.percent(ExerciseEnd::AllCorrectLast) == 70,
              "replay: 3 + 4 of 10 is 70% (observed)");
    }

    check(pit::x87_percent(23, 40) == 58, "57.5 computed exactly rounds to even 58");
    check(pit::x87_percent(1, 8) == 12 && pit::x87_percent(3, 8) == 38, "ties to even");
    check(pit::x87_percent(59, 200) == 29, "8087 quotient rounding: 29.4999...");
    check(pit::x87_percent(0, 0) == 0 && pit::x87_percent(7, 7) == 100, "percent edges");
    check(pit::markup_byte("300") == 44 && pit::markup_byte("x") == 0, "markup numbers kept in a byte");
}

void test_ne()
{
    // menu: popup "&A" { item 7 "x", item 8 (end) "y" }, item 9 (end) "z"
    const pit::Bytes menu = {0, 0, 0, 0, 0x10, 0, '&', 'A', 0, 0, 0, 7, 0, 'x', 0, 0x80, 0, 8, 0, 'y', 0,
                             0x80, 0, 9, 0, 'z', 0};
    const pit::Menu m = pit::parse_menu(menu);
    check(m.items.size() == 2 && m.items[0].children.size() == 2 && m.items[0].children[1].id == 8
              && m.items[1].id == 9 && m.end == menu.size(),
          "NE menu: popup with two items, then a last item");
    // dialog: style DS_SETFONT, one static control with an ordinal text
    const pit::Bytes dlg = {0x40, 0, 0, 0, 1, 1, 0, 2, 0, 30, 0, 20, 0, 0, 0, 'T', 0, 8, 0, 'H', 0,
                            3, 0, 4, 0, 10, 0, 8, 0, 101, 0, 0, 0, 0, 0x50, 0x82, 0xFF, 5, 0, 0};
    const pit::Dialog g = pit::parse_dialog(dlg);
    check(g.cx == 30 && g.caption == pit::Bytes{'T'} && g.point_size == 8 && g.items.size() == 1
              && g.items[0].class_code == 0x82 && g.items[0].text.id == 5 && g.end == dlg.size(),
          "NE dialog: font, one control with a class code and an ordinal text");
    pit::Bytes block(16, 0);
    block[1] = 2;
    block.insert(block.begin() + 2, {'o', 'k'});
    const auto strs = pit::parse_string_block(block, 3);
    check(strs.size() == 1 && strs[0].id == 33 && strs[0].text == pit::Bytes{'o', 'k'},
          "NE string block: block 3 holds ids 32..47");
    bool threw = false;
    try {
        pit::parse_menu(pit::Bytes{0, 0, 0, 0, 0, 0, 1, 0, 'x'});
    } catch (const pit::FormatError&) {
        threw = true;
    }
    check(threw, "NE menu: unterminated text is an error");
}

void test_catalog()
{
    const auto nodes = pit::parse_tree({"\xDA *ALGEBRA[10,11]", "|     \xC3 %Liczby[10]", "plain", "/E/", "%after"});
    check(nodes.size() == 3 && nodes[0].section && nodes[0].label == "ALGEBRA" && nodes[0].ids == "10,11"
              && !nodes[1].section && nodes[1].marker == 8 && nodes[1].label == "Liczby" && nodes[2].marker == 5,
          "catalog: tree lines up to /E/, sections, topics and lines without a marker");
    check(pit::split_ids("10,11,") == pit::Lines{"10", "11", ""}, "catalog: ids split at commas");
    const pit::Bytes zk = {2, 1, 1, 1, 1, 1, 0, 1, 0, 1, 1};
    const pit::Scope sc = pit::parse_zk(zk);
    const pit::Lines mod = {"p5", "p6", "p7", "p8", "pe", "l1", "l2", "l3", "l4", "lm", "/E/"};
    check(sc.scope == 2 && pit::scope_bank(sc) == "pit-l.bnk" && pit::scope_levels(sc, mod) == pit::Lines{"l2", "l4", "lm"},
          "catalog: the advanced scope takes the ticked boxes 6..10");
    check(pit::scope_levels(pit::parse_zk(pit::Bytes{1, 1}), mod) == pit::Lines{"p5"}, "catalog: a short ZK.DAT");
    check(pit::pit_lst_levels({"E", "a.res", "S", "b", "E", "c.res", "/E/", "E", "d"}) == pit::Lines{"a.res", "c.res"},
          "catalog: PIT.LST levels after E records, up to /E/");
    check(pit::bank_name(pit::Bytes{'p', '.', 'b', '\r', '\n'}) == "p.b", "catalog: BANK.CFG up to a control byte");
    check(pit::wrd_value({"W_OK      = \"OK\"", "W_EXER    = \"Zadanie\""}, "W_EXER") == "Zadanie"
              && pit::wrd_value({"W_X = \"a\""}, "W") == "",
          "catalog: PIT.WRD values by key");
}

void test_shown_tree()
{
    // Klasa V alone in the basic scope [obs: work/m6h/z2.png]: the topics without files go, the line
    // before a section and the last line turn their ├ into └.
    const pit::Lines lines = {"\xDA *A[1,2,3]", "|     \xC3 %One[1]", "|     \xC3 %Two[2]", "|     \xC0 %Three[3]",
                              "\xC0 *B[4,5]", "      \xC3 %Four[4]", "      \xC0 %Five[5]", "/E/"};
    const auto shown = pit::shown_tree(pit::parse_tree(lines), [](const pit::TreeNode& n) {
        return n.ids == "1" || n.ids == "2" || n.ids == "4";
    });
    check(shown.size() == 5, "topics without files are removed, sections stay");
    if (shown.size() == 5) {
        check(shown[2].raw == "|     \xC0 %Two[2]", "the topic before a section ends its branch");
        check(shown[4].raw == "      \xC0 %Four[4]", "the last topic ends its branch");
        check(shown[1].raw == "|     \xC3 %One[1]", "other topics keep their tee");
    }
    check(pit::shown_tree(pit::parse_tree(lines), [](const pit::TreeNode&) { return true; }).size() == 7,
          "with every topic's files the tree is as stored");
}

void test_answer_field()
{
    // Key sequences typed into the original under Wine (docs/answers.md#the-answer-field).
    const pit::FixedMetrics m;
    pit::AnswerField f(m, 389, 184);
    const auto typed = [&](const std::string& keys) {
        for (const char c : keys) f.key(static_cast<unsigned char>(c));
    };
    check(f.text() == "||" && f.cursor() == 0, "field: starts as || on the first stop");
    typed("12+3");
    check(f.text() == "|12|+|3|" && f.cursor() == 6, "field: an operator gets a slot on each side");
    f.left();
    f.left();
    f.backspace();
    check(f.text() == "|12|+|3|" && f.cursor() == 4, "field: Backspace after a slot does nothing");
    f.right();
    f.right();
    f.backspace();
    check(f.text() == "|123|" && f.cursor() == 3, "field: Backspace after an operator's slot removes both");
    f.backspace();
    check(f.text() == "|13|" && f.cursor() == 2, "field: Backspace removes the character before");

    f.set("||", 0);
    typed("-P/16");
    check(f.text() == "||-|\xeb|/|61|", "field: -P/16 shows - pi / 61, as observed");

    f.set("||", 0);
    f.fraction();
    check(f.text() == "|\\frac{|}{|}|" && f.cursor() == 1, "field: a fraction, cursor in the numerator");
    typed("1");
    f.down();
    check(f.cursor() == 4, "field: Down from the numerator's end goes to the nearest stop below");
    f.backspace();
    check(f.text() == "||" && f.cursor() == 0, "field: Backspace after a fraction removes it");

    f.clear();
    typed("9");
    f.clear();
    f.fraction();
    typed("1");
    f.down();
    typed("2");
    check(f.text() == "|\\frac{|}{12|}|", "field: C keeps the cursor; the fraction fills from the denominator");

    f.clear();
    typed("x2");
    check(f.cursor() == 3, "field: C left the cursor on the last stop");
    typed("^");
    check(f.text() == "|X2|", "field: ^ on a slot does nothing");
    f.left();
    typed("^");
    check(f.text() == "|X^2|" && f.cursor() == 2, "field: ^ raises the operand under the cursor");
    f.set("|X|", 1);
    typed("^");
    check(f.text() == "|X|", "field: ^ needs an operand before the one under the cursor");

    f.set("||", 0);
    f.root();
    typed("2");
    check(f.text() == "|\\sqrt{2|}|", "field: typing into a root");
    f.left();
    f.backspace();
    check(f.text() == "||" && f.cursor() == 0, "field: Backspace on the root's first stop removes it");
    f.set("|5|\\sqrt{2|}|", 3);
    f.backspace();
    check(f.text() == "|5|" && f.cursor() == 2, "field: the cursor goes to the stop before the root");
    f.set("|5|", 1);
    f.root();
    check(f.text() == "|5|\\sqrt{|}|" && f.cursor() == 2, "field: a root after a digit leaves the cursor before it");

    f.set("|12|", 2);
    typed("T");
    check(f.text() == "|T|", "field: T makes the answer |T|");
    std::vector<pit::DrawOp> ops = f.draw();
    check(!ops.empty() && ops[1].kind == pit::DrawOp::Kind::Bitmap && ops[1].text == "YES_B",
          "field: T is drawn as the YES_B bitmap");

    f.set("||", 0);
    typed("xyp");
    ops = f.draw();
    check(ops.size() > 2 && ops[1].text == "x", "field: X is drawn in lower case");
    check(f.stops().size() == 5 && f.stops()[1].x == 29 && f.stops()[1].y == 114,
          "field: stops 3 right of the character, 2 above its cell bottom");
    f.click(36, 110);
    check(f.cursor() == 2, "field: a click picks the stop under it");

    f.set("||", 0);
    for (int k = 0; k < 6; ++k) {
        f.fraction();
        f.right();
    }
    const std::string six = f.text();
    check(!f.fraction() && f.text() == six, "field: no seventh fraction");

    f.set("||", 0);
    typed(std::string(80, '7'));
    check(f.text().size() < 70, "field: keys that would not fit are refused");
}

void test_results()
{
    pit::StudentResults r;
    pit::ResultRecord a;
    a.file = 25;
    a.topics = {11, 0, 0, 0};
    a.percent = 70;
    a.day = 20;
    a.month = 12;
    a.year = 2026;
    a.hour = 10;
    a.minute = 5;
    a.level = 81;
    pit::record_result(r.records, a, 1);
    check(r.records.size() == 1 && r.records[0].exercises[0] == 70 && r.records[0].exercises[1] == 200,
          "record_result sets the exercise's score, the others not done");
    pit::ResultRecord b = a;
    b.file = 19;
    b.percent = 45;
    pit::record_result(r.records, b, 1);
    b.percent = 30;
    pit::record_result(r.records, b, 2);
    check(r.records.size() == 2 && r.records[1].file == 19 && r.records[1].exercises[0] == 45
              && r.records[1].exercises[1] == 30 && r.records[1].percent == 30,
          "record_result replaces the file's record and keeps its scores");
    pit::ResultRecord c = a;
    c.level = 82;
    pit::record_result(r.records, c, 3);
    check(r.records.size() == 3 && r.records[2].exercises[0] == 200 && r.records[2].exercises[2] == 70,
          "the key is the file and the level");
    pit::add_progress(r.progress, {20, 10, 12, 2026});
    pit::add_progress(r.progress, {1, 22, 12, 2026});
    pit::add_progress(r.progress, {5, 22, 12, 2026});
    check(r.progress.size() == 2 && r.progress[1].percent == 1, "one progress point per date, the first stays");

    const pit::Bytes bytes = pit::write_results(r);
    check(bytes.size() == 2 + 3 * 29 + 2 + 2 * 5, "results file size");
    const pit::StudentResults back = pit::parse_results(pit::ByteView(bytes.data(), bytes.size()));
    check(pit::write_results(back) == bytes && back.records[1].exercises[1] == 30 && back.progress[0].year == 2026,
          "results round trip");
    std::string err;
    const pit::StudentResults cut = pit::parse_results_partial(pit::ByteView(bytes.data(), 40), &err);
    check(cut.records.size() == 1 && !err.empty(), "a cut file keeps the whole records");

    // The values the original shows for these records (work/m6w, obs): Funkcje 22 % and 57 %.
    pit::LevelInfo lv;
    lv.codes = {"81"};
    lv.count[11] = 9;
    lv.count[29] = 8;
    std::vector<pit::ResultRecord> recs;
    pit::ResultRecord x = a;
    pit::record_result(recs, x, 1);
    x.file = 19;
    x.percent = 45;
    pit::record_result(recs, x, 1);
    x.file = 4;
    x.topics = {29, 0, 0, 0};
    x.percent = 100;
    pit::record_result(recs, x, 1);
    const pit::Totals f = pit::totals(recs, "[11]", lv);
    check(f.solved == 22 && f.score == 57 && f.progress == 13, "Funkcje: 2 of 9 files, (70 + 45) / 2 truncated");
    const pit::Totals g = pit::totals(recs, "\"Geometria\" [29,30]", lv);
    check(g.solved == 12 && g.score == 100, "a group record's ids; 1 of 8 is 12.5, ties to even");
    lv.codes = {"82"};
    check(pit::totals(recs, "[11]", lv).solved == 0, "records of levels switched off do not count");
    lv.codes = {"81"};
    check(pit::session_scores(recs, "[11]", lv) == std::vector<int>{70, 45}, "session chart values");
    check(pit::session_step(2) == 500 && pit::session_step(9) == 62 && pit::session_step(4) == 167,
          "session chart step, 62.5 to even");
    check(pit::group_ids("\"Algebra\"  [10,11,12,13]") == "10,11,12,13" && pit::group_name("\"Algebra\" [10]") == "Algebra",
          "group record parts");

    // the exercise shown when a file is opened
    auto first = [](int) { return 0; };
    auto last = [](int n) { return n - 1; };
    std::vector<pit::ResultRecord> e;
    check(pit::choose_exercise(e, 3, "81", 4, last) == 4, "no record: random");
    pit::ResultRecord y = a;
    y.file = 3;
    y.percent = 50;
    pit::record_result(e, y, 2);
    check(pit::choose_exercise(e, 3, "81", 4, first) == 1 && pit::choose_exercise(e, 3, "81", 4, last) == 4,
          "exercises not done first");
    for (int k : {1, 3, 4}) {
        y.percent = static_cast<std::uint8_t>(60 + k);
        pit::record_result(e, y, k);
    }
    check(pit::choose_exercise(e, 3, "81", 4, last) == 2, "all done: the lowest score");
    for (int k : {1, 2, 3, 4}) {
        y.percent = 80;
        pit::record_result(e, y, k);
    }
    check(pit::choose_exercise(e, 3, "81", 4, last) == 4, "all equal: random");
    check(pit::choose_exercise(e, 3, "82", 4, first) == 1, "another level: random");

    const std::vector<pit::Line> on = {"81"}, off = {"82"};
    check(pit::previous_result(recs, 19, on) && pit::previous_result(recs, 19, on)->percent == 45
              && !pit::previous_result(recs, 7, on) && !pit::previous_result(recs, 19, off),
          "previous result by file, of a level switched on");
    check(pit::result_date_time(a) == "20.12.2026, 10:05", "date and time as the chooser shows them");

    const pit::Lines tree = {"1lrz = 10", "1fwl = 11", "2ukl = 12", "1ukl = 12", "/E/"};
    check(pit::topic_ids("1fwl", tree) == std::array<std::uint8_t, 4>{11, 0, 0, 0}, "topic of a tree code");
    check(pit::topic_ids(" 1UKL", tree) == std::array<std::uint8_t, 4>{12, 0, 0, 0}, "codes without case and spaces");
    check(pit::topic_ids("1fwl,1lrz", tree)[1] == 0, "a second code starts at its comma and never matches");

    const std::vector<pit::StudentEntry> users = {{"Uczeń", "usr0001"}, {"Ala", "usr0002"}};
    const pit::Bytes ul = pit::write_userlist(users);
    const auto ub = pit::parse_userlist(pit::ByteView(ul.data(), ul.size()));
    check(ub.size() == 2 && ub[1].name == "Ala" && ub[1].stem == "usr0002", "userlist round trip");
    check(pit::new_student_stem([](const pit::Line& s) { return s == "usr0001"; }) == "usr0002", "new student stem");

    check(pit::x87_progress(22, 57) == 13 && pit::x87_progress(1, 71) == 1 && pit::x87_progress(0, 50) == 0
              && pit::x87_progress(100, 100) == 100,
          "progress percentages");
#if (defined(__x86_64__) || defined(__i386__)) && LDBL_MANT_DIG == 64
    // The host's 80-bit long double does what the 8087 does: compare every case.
    int bad = 0;
    for (int sv = 0; sv <= 100; ++sv)
        for (int wv = 0; wv <= 100; ++wv) {
            volatile long double q1 = static_cast<long double>(sv) / 100.0L;
            volatile long double q2 = static_cast<long double>(wv) / 100.0L;
            volatile long double p = q1 * q2;
            volatile long double v = p * 100.0L;
            if (pit::x87_progress(sv, wv) != static_cast<int>(std::nearbyint(static_cast<long double>(v))))
                ++bad;
        }
    check(bad == 0, "x87_progress agrees with the host's 80-bit arithmetic");
#endif
}

void test_tests()
{
    // Two tests of "alg" as the original records them [obs: docs/tests.md].
    std::vector<pit::TestItem> items;
    pit::test_started(items, "alg", 1);
    pit::test_ended(items, "alg", 1, 28, 130);
    pit::test_started(items, "alg", 2);
    pit::test_ended(items, "alg", 2, 68, 130);
    const pit::Bytes b = pit::write_tests(items);
    const std::string expect = std::string("\x05\x00", 2) + "\x05" "&&alg\x01" + "\x13*1*alg^ 00:02:10   \x1c"
                               + "\x05&&alg\x02" + "\x13*2*alg^ 00:02:10   D" + "\x03" "algD";
    check(std::string(b.begin(), b.end()) == expect, "test items are written as the original writes them");
    const auto back = pit::parse_tests(pit::ByteView(b.data(), b.size()));
    check(back.size() == 5 && back[3].text == "*2*alg^ 00:02:10   " && back[4].value == 68, "test items read back");
    check(throws([&] { pit::parse_tests(pit::ByteView(b.data(), b.size() - 1)); }), "a cut test file throws");
    std::string err;
    const auto part = pit::parse_tests_partial(pit::ByteView(b.data(), 9), &err);
    check(part.size() == 1 && err == "record 1 beyond end", "a cut test file keeps the items before the cut");

    check(pit::clock_text(0) == "00:00:00" && pit::clock_text(3725) == "01:02:05", "clock_text");
    check(pit::duration_text(" 00:02:10") == "2 min. 10 sek.", "duration with minutes and seconds");
    check(pit::duration_text(" 01:00:05") == "1 godz. 5 sek.", "a zero part is left out");
    check(pit::duration_text(" 00:00:27") == "27 sek.", "seconds only");

    // Wyniki testów [obs: a crafted file: 10, 11, 11 of ten tests; 20 and 43 of three rows].
    std::vector<pit::TestRow> rows;
    auto add = [&](int group, int number, bool done, int score) {
        pit::TestRow r;
        r.group = group;
        r.number = number;
        r.done = done;
        r.score = score;
        rows.push_back(r);
    };
    add(0, 0, false, 0);
    for (int k = 1; k <= 10; ++k) add(0, k, k <= 3, k == 1 ? 10 : 11);
    add(1, 0, false, 0);
    add(1, 1, true, 20);
    add(1, 1, true, 43);
    add(1, 2, false, 0);
    const pit::TestFigures a = pit::test_figures(rows, 0), g = pit::test_figures(rows, 1);
    check(a.done == 30 && a.mean == 11 && a.best == 11, "test figures of a section");
    check(g.done == 67 && g.mean == 32 && g.best == 43, "test figures count rows and round the mean");
    check(pit::test_figures(rows, 5).done == 0, "a section without rows");
}

// A small WinHelp file built by hand: a directory with |SYSTEM, |CONTEXT and an uncompressed |TOPIC
// of one topic (docs/help.md#pithlp).
void puts_z(pit::Bytes& b, const char* s)
{
    while (*s)
        b.push_back(static_cast<std::uint8_t>(*s++));
    b.push_back(0);
}

pit::Bytes help_btree(const char* structure, const std::vector<pit::Bytes>& entries)
{
    pit::Bytes t;
    put16(t, 0x293B);
    put16(t, 0x0002);
    put16(t, 256);  // page size
    for (int k = 0; k < 16; ++k)
        t.push_back(static_cast<std::uint8_t>(k < static_cast<int>(std::strlen(structure)) ? structure[k] : 0));
    put16(t, 0);       // must be zero
    put16(t, 0);       // splits
    put16(t, 0);       // root page
    put16(t, 0xFFFF);  // -1
    put16(t, 1);       // pages
    put16(t, 1);       // levels
    put32(t, static_cast<std::uint32_t>(entries.size()));
    pit::Bytes page;
    put16(page, 0);
    put16(page, static_cast<unsigned>(entries.size()));
    put16(page, 0xFFFF);
    put16(page, 0xFFFF);
    for (const auto& e : entries)
        page.insert(page.end(), e.begin(), e.end());
    page.resize(256);
    t.insert(t.end(), page.begin(), page.end());
    return t;
}

void test_help()
{
    check(pit::help_hash("A") == 17 && pit::help_hash("AB") == 17 * 43 + 18, "context hash of letters");
    check(pit::help_hash("") == 1, "the empty context string hashes to 1");
    check(pit::help_hash("OkZakres") == pit::help_hash("okzakres"), "context hashes ignore case");

    // LZ77: three literals, then a token copying them (distance 3, length 3).
    const pit::Bytes lz = {0x08, 'a', 'b', 'c', 0x02, 0x00};
    const pit::Bytes ex = pit::help_lz77(v(lz));
    check(std::string(ex.begin(), ex.end()) == "abcabc", "LZ77 literal and back-reference");
    check(pit::help_lz77(v(lz), 4).size() == 4, "LZ77 stops at its limit");

    pit::Bytes system;
    put16(system, 0x036C);
    put16(system, 21);
    put16(system, 1);
    put32(system, 0);
    put16(system, 0);  // flags: 4 KB blocks, not compressed
    put16(system, 1);
    put16(system, 2);
    puts_z(system, "T");

    // The topic header (pos 12) and one text record (pos 67).
    pit::Bytes topic;
    put32(topic, 0xFFFFFFFF);
    put32(topic, 12);
    put32(topic, 12);
    auto link = [&](std::uint8_t type, const pit::Bytes& ld1, const pit::Bytes& ld2, std::int32_t next) {
        put32(topic, static_cast<std::uint32_t>(21 + ld1.size() + ld2.size()));
        put32(topic, static_cast<std::uint32_t>(ld2.size()));
        put32(topic, 0);
        put32(topic, static_cast<std::uint32_t>(next));
        put32(topic, static_cast<std::uint32_t>(21 + ld1.size()));
        topic.push_back(type);
        topic.insert(topic.end(), ld1.begin(), ld1.end());
        topic.insert(topic.end(), ld2.begin(), ld2.end());
    };
    pit::Bytes header(28, 0), title;
    puts_z(title, "Title");
    link(2, header, title, 67);
    pit::Bytes ld1;
    put16(ld1, (16384 + 9) * 2);  // topic size 9, signed
    ld1.push_back(8 * 2);         // length 8
    ld1.insert(ld1.end(), {0, 0x80, 0, 0, 0x02, 0x00, 0x84});  // id 0, bits: space above, (2 + 64) * 2
    ld1.insert(ld1.end(), {0x80, 1, 0, 0x82, 0xFF});            // font 1, end of paragraph, end
    const pit::Bytes ld2 = {0, 'H', 'i', '!', 0, 0, 0, 0};
    link(0x20, ld1, ld2, -1);

    pit::Bytes ctx_entry;
    put32(ctx_entry, static_cast<std::uint32_t>(pit::help_hash("TOP")));
    put32(ctx_entry, 0);

    // Lay out: header, the internal files, the directory last.
    pit::Bytes f(16, 0);
    std::vector<pit::Bytes> dir_entries;
    auto add = [&](const char* name, const pit::Bytes& data) {
        pit::Bytes e;
        puts_z(e, name);
        put32(e, static_cast<std::uint32_t>(f.size()));
        dir_entries.push_back(e);
        put32(f, static_cast<std::uint32_t>(data.size() + 9));
        put32(f, static_cast<std::uint32_t>(data.size()));
        f.push_back(0);
        f.insert(f.end(), data.begin(), data.end());
    };
    add("|CONTEXT", help_btree("L4", {ctx_entry}));
    add("|SYSTEM", system);
    add("|TOPIC", topic);
    const std::size_t dir_at = f.size();
    const pit::Bytes dir = help_btree("z4", dir_entries);
    put32(f, static_cast<std::uint32_t>(dir.size() + 9));
    put32(f, static_cast<std::uint32_t>(dir.size()));
    f.push_back(4);
    f.insert(f.end(), dir.begin(), dir.end());
    f[0] = 0x3F; f[1] = 0x5F; f[2] = 0x03; f[3] = 0x00;
    for (int k = 0; k < 4; ++k) {
        f[4 + k] = static_cast<std::uint8_t>(dir_at >> (8 * k));
        f[8 + k] = 0xFF;
        f[12 + k] = static_cast<std::uint8_t>(f.size() >> (8 * k));
    }

    const pit::HelpFile h = pit::parse_help(v(f));
    check(h.error.empty(), "a small help file reads without error");
    check(h.files.size() == 3 && h.file("|TOPIC") != nullptr, "the directory lists the internal files");
    check(h.has_system && h.minor == 21 && h.records.size() == 1 && h.records[0].type == 1, "|SYSTEM and its title record");
    check(h.contexts.size() == 1 && h.contexts[0].first == pit::help_hash("TOP"), "|CONTEXT entries");
    check(h.links.size() == 2, "both topic links are read");
    if (h.links.size() == 2) {
        check(std::string(h.links[0].title.begin(), h.links[0].title.end()) == "Title", "the topic's title");
        const auto& items = h.links[1].items;
        using K = pit::HelpItem::Kind;
        check(items.size() == 4 && items[0].kind == K::Paragraph && items[1].kind == K::Font && items[1].value == 1
                  && items[2].kind == K::Text && items[3].kind == K::ParEnd,
              "a paragraph: font, text, end of paragraph");
        check(h.links[1].topic_size == 9 && h.links[1].topic_length == 8, "compressed signed and unsigned integers");
        check(!items.empty() && items[0].paragraph.above == 2, "paragraph spacing");
    }
    const pit::Bytes cut(f.begin(), f.begin() + static_cast<std::ptrdiff_t>(f.size() - 40));
    const pit::HelpFile c = pit::parse_help(v(cut));
    check(!c.error.empty() && c.has_header, "a cut help file reports damage and keeps what it read");
}

int main()
{
    check(!pit::port_version().empty(), "port_version is not empty");
    test_cp1250();
    test_archive();
    test_strings();
    test_bmp();
    test_ne();
    test_catalog();
    test_riff();
    test_markup();
    test_layout();
    test_picture();
    test_answers();
    test_scoring();
    test_answer_field();
    test_shown_tree();
    test_results();
    test_tests();
    test_help();
    if (failures == 0)
        std::puts("all core tests passed");
    return failures == 0 ? 0 : 1;
}
