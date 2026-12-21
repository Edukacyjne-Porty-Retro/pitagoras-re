// pit-tool: command-line access to the core (dumps, checks). Commands are added milestone by milestone.

#include "pit/answer.hpp"
#include "pit/dump.hpp"
#include "pit/evaluate.hpp"
#include "pit/markup.hpp"
#include "pit/mathlayout.hpp"
#include "pit/picture.hpp"
#include "pit/version.hpp"

#include <cstdio>
#include <exception>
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
              "  layout <line>...     drawing operations of text lines with fixed metrics (docs/render.md)\n"
              "  picture [--textbook] <line>...  one picture block at y=2 with fixed metrics\n"
              "  eval <expr>...       read expressions as the original does (docs/answers.md)\n"
              "  check [--evaluate] <typed> <correct>...  check an answer (docs/answers.md)\n"
              "  --version            print the port version\n"
              "  --help               show this help");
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
