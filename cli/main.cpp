// pit-tool: command-line access to the core (dumps, checks). Commands are added milestone by milestone.

#include "pit/answer.hpp"
#include "pit/answerfield.hpp"
#include "pit/catalog.hpp"
#include "pit/dump.hpp"
#include "pit/evaluate.hpp"
#include "pit/markup.hpp"
#include "pit/mathlayout.hpp"
#include "pit/picture.hpp"
#include "pit/scoring.hpp"
#include "pit/version.hpp"

#include <cstdint>
#include <cstdio>
#include <exception>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

void print_usage()
{
    std::puts("usage: pit-tool <command> [args]\n"
              "\n"
              "commands:\n"
              "  dump <folder|file>   canonical dump of every file (docs/formats.md)\n"
              "  markup <folder>      parse trees of every exercise, textbook and glossary (docs/markup.md)\n"
              "  selftest <folder>    unknown commands and unresolved references in the markup\n"
              "  catalog <folder>     topic trees, levels and the chooser's files of every topic (docs/catalog.md)\n"
              "  layout <line>...     drawing operations of text lines with fixed metrics (docs/render.md)\n"
              "  picture [--textbook] <line>...  one picture block at y=2 with fixed metrics\n"
              "  eval <expr>...       read expressions as the original does (docs/answers.md)\n"
              "  check [--evaluate] <typed> <correct>...  check an answer (docs/answers.md)\n"
              "  score <folder> <archive>/<member>#<n> <event>...  replay hints and answers on an exercise:\n"
              "                       hint:Q, answer:Q:TEXT (Q from 1), leave (docs/answers.md)\n"
              "  type <step>...       replay keys in the answer field (fixed metrics, client 389x184):\n"
              "                       text types its characters; :left :right :up :down :bs :del :frac\n"
              "                       :root :clear :click:X,Y (docs/answers.md#the-answer-field)\n"
              "  --version            print the port version\n"
              "  --help               show this help");
}

const char* end_name(pit::ExerciseEnd e)
{
    switch (e) {
    case pit::ExerciseEnd::AllCorrectLast: return "all done, last right (100)";
    case pit::ExerciseEnd::AllWrongLast: return "all done, last wrong (0x58)";
    case pit::ExerciseEnd::Failed: return "niedostateczny (0x32)";
    case pit::ExerciseEnd::Other: return "other (0)";
    }
    return "?";
}

std::string quoted(const std::string& s)
{
    const auto* p = reinterpret_cast<const std::uint8_t*>(s.data());
    return pit::dump_quote(pit::ByteView(p, s.size()));
}

// Replays keys in the answer field and prints the text, the cursor and its stop after each step.
int type_keys(const std::vector<std::string>& steps)
{
    const pit::FixedMetrics metrics;
    pit::AnswerField field(metrics, 389, 184);
    for (const std::string& step : steps) {
        bool ok = true;
        if (step == ":left") field.left();
        else if (step == ":right") field.right();
        else if (step == ":up") field.up();
        else if (step == ":down") field.down();
        else if (step == ":bs") field.backspace();
        else if (step == ":del") field.del();
        else if (step == ":frac") ok = field.fraction();
        else if (step == ":root") ok = field.root();
        else if (step == ":clear") field.clear();
        else if (step.rfind(":click:", 0) == 0) {
            int x = 0, y = 0;
            if (std::sscanf(step.c_str() + 7, "%d,%d", &x, &y) != 2) {
                std::fputs("pit-tool: :click:X,Y expects two numbers\n", stderr);
                return 2;
            }
            field.click(x, y);
        } else {
            for (const char c : step) ok = field.key(static_cast<unsigned char>(c)) && ok;
        }
        const pit::CursorStop* s = field.cursorStop();
        std::printf("%s -> %s cursor=%d", quoted(step).c_str(), quoted(field.text()).c_str(), field.cursor());
        if (s) std::printf(" at %d,%d", s->x, s->y);
        std::printf("%s\n", ok ? "" : " beep");
    }
    return 0;
}

// Replays a student's actions on one exercise and prints what the original shows after each.
int score(const std::string& folder, const std::string& spec, const std::vector<std::string>& events)
{
    const auto slash = spec.find('/'), hash = spec.find('#');
    if (slash == std::string::npos || hash == std::string::npos || hash < slash) {
        std::fputs("pit-tool: score expects <archive>/<member>#<n>\n", stderr);
        return 2;
    }
    const std::string archive = spec.substr(0, slash), member = spec.substr(slash + 1, hash - slash - 1);
    const int number = std::stoi(spec.substr(hash + 1));
    const pit::ExerciseFile f = pit::parse_exf(pit::member_records(folder, archive, member));
    if (number < 1 || static_cast<std::size_t>(number) > f.exercises.size() || !f.exercises[number - 1])
        throw std::runtime_error("no exercise " + std::to_string(number) + " in " + member);
    const pit::Exercise& ex = *f.exercises[number - 1];
    pit::ExerciseScore sc(ex);
    std::vector<pit::HintPaging> paging;
    std::vector<std::size_t> revealed(ex.questions.size(), 0);
    for (const auto& q : ex.questions) paging.push_back(q.help ? pit::hint_paging(*q.help) : pit::HintPaging{});
    std::printf("exercise %d of %s: %d question(s), %d points%s\n", number, member.c_str(), sc.questions(),
                sc.total(), ex.globalexit ? ", \\globalexit" : "");
    for (int q = 0; q < sc.questions(); ++q) {
        std::printf("  q%d: %d pkt, /W/ %d, hint costs%s", q + 1, sc.points(q),
                    ex.questions[q].weight ? pit::markup_byte(*ex.questions[q].weight) : 0,
                    paging[q].first_free ? " (first page free)" : "");
        for (int c : paging[q].costs) std::printf(" %d", c);
        std::puts("");
    }
    auto question = [&](const std::string& ev, std::size_t at) {
        const int q = std::stoi(ev.substr(at)) - 1;
        if (q < 0 || q >= sc.questions()) throw std::runtime_error("no question in " + ev);
        if (sc.done(q)) throw std::runtime_error(ev + ": question already done");
        return q;
    };
    std::optional<pit::ExerciseEnd> end;
    for (const auto& ev : events) {
        if (end) throw std::runtime_error(ev + ": the exercise has ended");
        if (ev.rfind("hint:", 0) == 0) {
            const int q = question(ev, 5);
            if (revealed[q] >= paging[q].costs.size()) throw std::runtime_error(ev + ": no more hint pages");
            const int cost = paging[q].costs[revealed[q]++];
            sc.hint_shown(q, cost);
            std::printf("%s: page %zu, \\lose %d, do uzyskania %d pkt\n", ev.c_str(), revealed[q], cost, sc.obtainable(q));
        } else if (ev.rfind("answer:", 0) == 0) {
            const auto colon = ev.find(':', 7);
            if (colon == std::string::npos) throw std::runtime_error(ev + ": expected answer:Q:TEXT");
            const int q = question(ev, 7);
            const std::string typed = ev.substr(colon + 1);
            const auto& qq = ex.questions[q];
            const pit::Verdict v = pit::check_answer(typed, qq.answers, qq.evaluate);
            if (v == pit::Verdict::BadExpression) {
                std::printf("%s: \"Błąd w wyrażeniu!\"\n", ev.c_str());
                continue;
            }
            bool last_right = v == pit::Verdict::Correct;
            if (last_right) {
                sc.correct(q);
                std::printf("%s: \"Odpowiedź poprawna\", %d pkt\n", ev.c_str(), sc.obtainable(q));
            } else if (sc.wrong(q) == pit::WrongOutcome::TryAgain) {
                std::printf("%s: \"źle!\", do uzyskania %d pkt\n", ev.c_str(), sc.obtainable(q));
            } else {
                std::printf("%s: \"Bardzo źle!\", 0 pkt\n", ev.c_str());
            }
            if (sc.done(q) && sc.next_open() < 0)
                end = last_right ? pit::ExerciseEnd::AllCorrectLast : pit::ExerciseEnd::AllWrongLast;
            else if (sc.done(q))
                std::printf("  next: q%d\n", sc.next_open() + 1);
        } else if (ev == "leave") {
            end = sc.leave();
            if (!end) {
                std::puts("leave: window closed, nothing stored");
                return 0;
            }
            if (*end == pit::ExerciseEnd::Failed) std::puts("leave: \"Ocena za zadanie - niedostateczny\"");
            else std::puts("leave: closed");
        } else {
            throw std::runtime_error("unknown event " + ev);
        }
    }
    if (!end) {
        std::puts("(the exercise is still open)");
        return 0;
    }
    std::printf("end: %s, earned %d of %d, %d %%\n", end_name(*end), sc.earned(*end), sc.total(), sc.percent(*end));
    return 0;
}

} // namespace

int main(int argc, char** argv)
{
    if (argc < 2) {
        print_usage();
        return 2;
    }
    const std::string_view cmd = argv[1];
    try {
        if (cmd == "dump" && argc == 3) {
            const std::string out = pit::dump_path(argv[2]);
            std::fwrite(out.data(), 1, out.size(), stdout);
            return 0;
        }
        if (cmd == "markup" && argc == 3) {
            const std::string out = pit::markup_dump(argv[2]);
            std::fwrite(out.data(), 1, out.size(), stdout);
            return 0;
        }
        if (cmd == "catalog" && argc == 3) {
            const std::string out = pit::catalog_dump(argv[2]);
            std::fwrite(out.data(), 1, out.size(), stdout);
            return 0;
        }
        if (cmd == "selftest" && argc == 3) {
            std::string report;
            const int rc = pit::markup_selftest(argv[2], report);
            std::fwrite(report.data(), 1, report.size(), stdout);
            return rc;
        }
        if (cmd == "layout" && argc >= 3) {
            const pit::FixedMetrics metrics;
            int y = 0;
            for (int a = 2; a < argc; ++a) {
                std::vector<pit::DrawOp> ops;
                const int h = pit::layout_text_line(argv[a], 0, y, metrics, {}, &ops);
                std::printf("line y=%d height=%d\n", y, h);
                for (const auto& op : ops) std::printf("  %s\n", pit::describe(op).c_str());
                y += h;
            }
            return 0;
        }
        if (cmd == "picture" && argc >= 3) {
            const pit::FixedMetrics metrics;
            std::vector<pit::DrawOp> ops;
            std::vector<std::string> lines(argv + 2, argv + argc);
            pit::PictureAdvance mode = pit::PictureAdvance::Window;
            if (lines.front() == "--textbook") {
                mode = pit::PictureAdvance::Lowest;
                lines.erase(lines.begin());
            }
            const int advance = pit::layout_picture(lines, 2, metrics, &ops, mode);
            std::printf("picture y=2 advance=%d\n", advance);
            for (const auto& op : ops) std::printf("  %s\n", pit::describe(op).c_str());
            return 0;
        }
        if (cmd == "eval" && argc >= 3) {
            for (int a = 2; a < argc; ++a) {
                const pit::Evaluation e = pit::evaluate(argv[a]);
                std::printf("%s = %.17g error=%d%s\n", argv[a], e.value, e.error, e.fault ? " fault" : "");
            }
            return 0;
        }
        if (cmd == "check" && argc >= 4) {
            int a = 2;
            const bool evaluate = std::string_view(argv[a]) == "--evaluate";
            if (evaluate) ++a;
            if (argc - a < 2) {
                print_usage();
                return 2;
            }
            const std::string typed = argv[a++];
            const std::vector<std::string> correct(argv + a, argv + argc);
            const pit::Verdict v = pit::check_answer(typed, correct, evaluate);
            std::puts(v == pit::Verdict::Correct ? "correct" : v == pit::Verdict::Wrong ? "wrong" : "bad expression");
            return 0;
        }
        if (cmd == "type" && argc >= 3) return type_keys(std::vector<std::string>(argv + 2, argv + argc));
        if (cmd == "score" && argc >= 4)
            return score(argv[2], argv[3], std::vector<std::string>(argv + 4, argv + argc));
        if (cmd == "--version") {
            std::printf("pit-tool %.*s\n", static_cast<int>(pit::port_version().size()), pit::port_version().data());
            return 0;
        }
        if (cmd == "--help" || cmd == "-h") {
            print_usage();
            return 0;
        }
    } catch (const std::exception& e) {
        std::fprintf(stderr, "pit-tool: %s\n", e.what());
        return 1;
    }
    std::fprintf(stderr, "pit-tool: unknown command '%s'\n", argv[1]);
    print_usage();
    return 2;
}
