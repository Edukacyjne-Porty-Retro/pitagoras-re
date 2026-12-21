// pit-tool: command-line access to the core (dumps, checks). Commands are added milestone by milestone.

#include "pit/version.hpp"

#include <cstdio>
#include <string_view>

namespace {

void print_usage()
{
    std::puts("usage: pit-tool <command>\n"
              "\n"
              "commands:\n"
              "  --version   print the port version\n"
              "  --help      show this help");
}

} // namespace

int main(int argc, char** argv)
{
    if (argc < 2) {
        print_usage();
        return 2;
    }
    const std::string_view cmd = argv[1];
    if (cmd == "--version") {
        std::printf("pit-tool %.*s\n", static_cast<int>(pit::port_version().size()), pit::port_version().data());
        return 0;
    }
    if (cmd == "--help" || cmd == "-h") {
        print_usage();
        return 0;
    }
    std::fprintf(stderr, "pit-tool: unknown command '%s'\n", argv[1]);
    print_usage();
    return 2;
}
