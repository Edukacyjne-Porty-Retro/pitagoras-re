// pit-tool: command-line access to the core (dumps, checks). Commands are added milestone by milestone.

#include "pit/dump.hpp"
#include "pit/version.hpp"

#include <cstdio>
#include <exception>
#include <string>
#include <string_view>

namespace {

void print_usage()
{
    std::puts("usage: pit-tool <command> [args]\n"
              "\n"
              "commands:\n"
              "  dump <folder|file>   canonical dump of every file (docs/formats.md)\n"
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
