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

step "student files: C++ = Python"
python3 -I tools/studentfixtures.py work/students-test \
    && python3 -I tools/pitfmt.py dump work/students-test >work/students-py.txt \
    && build/cli/pit-tool dump work/students-test >work/students-cpp.txt \
    && cmp -s work/students-py.txt work/students-cpp.txt \
    && ok "$(grep -c '^file ' work/students-cpp.txt) files, $(grep -c '^  error ' work/students-cpp.txt) cut" \
    || fail "diff work/students-py.txt work/students-cpp.txt"

if [[ -f "$PIT_DATA/Pit2000.exe" ]]; then
    step "dump: C++ = Python reference"
    python3 -I tools/pitfmt.py dump "$PIT_DATA" >work/dump-py.txt \
        && build/cli/pit-tool dump "$PIT_DATA" >work/dump-cpp.txt \
        && cmp -s work/dump-py.txt work/dump-cpp.txt \
        && ok "$(grep -c '^file ' work/dump-cpp.txt) files" || fail "diff work/dump-py.txt work/dump-cpp.txt"

    step "dump: no parse errors"
    errors=$(grep -c '^  error ' work/dump-cpp.txt || true)
    [[ "$errors" == 0 ]] && ok || fail "$errors errors in work/dump-cpp.txt"

    step "markup: C++ = Python reference"
    python3 -I tools/pitmarkup.py dump "$PIT_DATA" >work/markup-py.txt \
        && build/cli/pit-tool markup "$PIT_DATA" >work/markup-cpp.txt \
        && cmp -s work/markup-py.txt work/markup-cpp.txt \
        && ok "$(grep -c '^  exercise ' work/markup-cpp.txt) exercises" || fail "diff work/markup-py.txt work/markup-cpp.txt"

    step "markup self-test"
    python3 -I tools/pitmarkup.py selftest "$PIT_DATA" >work/selftest-py.txt
    py_rc=$?
    build/cli/pit-tool selftest "$PIT_DATA" >work/selftest-cpp.txt
    cc_rc=$?
    if [[ $py_rc == 0 && $cc_rc == 0 ]] && cmp -s work/selftest-py.txt work/selftest-cpp.txt; then
        ok "0 problems, $(grep -oE 'known_defects +[0-9]+' work/selftest-cpp.txt | grep -oE '[0-9]+$') known defects"
    else
        fail "see work/selftest-cpp.txt"
    fi

    step "catalog: C++ = Python reference"
    python3 -I tools/pitmarkup.py catalog "$PIT_DATA" >work/catalog-py.txt \
        && build/cli/pit-tool catalog "$PIT_DATA" >work/catalog-cpp.txt \
        && cmp -s work/catalog-py.txt work/catalog-cpp.txt \
        && ok "$(grep -c '^      exercises=' work/catalog-cpp.txt) topics" || fail "diff work/catalog-py.txt work/catalog-cpp.txt"

    step "damaged input: readers agree"
    python3 -I tools/difftest.py "$PIT_DATA" build/cli/pit-tool 1000 >work/check-difftest.log 2>&1 \
        && ok "$(grep -E 'damaged' work/check-difftest.log | sed 's/, 0 differences//' | paste -sd'+' | sed 's/+/ + /g')" \
        || fail "see work/check-difftest.log"
else
    echo "format conformance: skipped (no Pit2000.exe in PIT_DATA=$PIT_DATA)"
fi

exit $status
