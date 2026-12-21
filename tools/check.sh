#!/usr/bin/env bash
# Run every test layer and print a short summary; non-zero exit on any failure.
#
#   tools/check.sh                 # build in build/, unit tests, format conformance
#   PIT_DATA=/path tools/check.sh  # the user's "Pitagoras 2000" folder (default: ./Pitagoras 2000)
#
# Layers that need the original's files are skipped (with a note) when PIT_DATA is missing.
set -uo pipefail
REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PIT_DATA="${PIT_DATA:-$REPO/Pitagoras 2000}"
cd "$REPO"
mkdir -p work
status=0
step() { printf '%-40s' "$1"; }
ok() { echo "ok${1:+ ($1)}"; }
fail() { echo "FAILED${1:+ ($1)}"; status=1; }

step "build"
if cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug >work/check-build.log 2>&1 \
   && cmake --build build >>work/check-build.log 2>&1; then
    warnings=$(grep -c 'warning:' work/check-build.log || true)
    [[ "$warnings" == 0 ]] && ok || fail "$warnings warnings, see work/check-build.log"
else
    fail "see work/check-build.log"
fi

step "unit tests"
ctest --test-dir build --output-on-failure >work/check-ctest.log 2>&1 && ok || fail "see work/check-ctest.log"

if [[ -f "$PIT_DATA/Pit2000.exe" ]]; then
    step "dump: C++ = Python reference"
    python3 -I tools/pitfmt.py dump "$PIT_DATA" >work/dump-py.txt \
        && build/cli/pit-tool dump "$PIT_DATA" >work/dump-cpp.txt \
        && cmp -s work/dump-py.txt work/dump-cpp.txt \
        && ok "$(grep -c '^file ' work/dump-cpp.txt) files" || fail "diff work/dump-py.txt work/dump-cpp.txt"

    step "dump: no parse errors"
    errors=$(grep -c '^  error ' work/dump-cpp.txt || true)
    [[ "$errors" == 0 ]] && ok || fail "$errors errors in work/dump-cpp.txt"

    step "damaged input: readers agree"
    python3 -I tools/difftest.py "$PIT_DATA" build/cli/pit-tool 1000 >work/check-difftest.log 2>&1 \
        && ok "$(tail -1 work/check-difftest.log)" || fail "see work/check-difftest.log"
else
    echo "format conformance: skipped (no Pit2000.exe in PIT_DATA=$PIT_DATA)"
fi

exit $status
