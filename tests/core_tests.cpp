// Core unit tests. Plain checks for now; a test framework comes with the first real format reader (M1).

#include "pit/version.hpp"

#include <cstdio>

namespace {

int failures = 0;

void check(bool ok, const char* what)
{
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

} // namespace

int main()
{
    check(!pit::port_version().empty(), "port_version is not empty");
    if (failures == 0)
        std::puts("all core tests passed");
    return failures == 0 ? 0 : 1;
}
