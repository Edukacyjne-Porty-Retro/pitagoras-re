#!/usr/bin/env bash
# Run a command inside the 32-bit Wine container, with the repository mounted at the same path.
#
#   tools/wine/container.sh build                     # build the image once
#   PIT_WINE_IMAGE=localhost/pitagoras-wine8 tools/wine/container.sh build \
#       --build-arg BASE=docker.io/i386/debian:bookworm-slim   # an image with another Wine
#   tools/wine/container.sh tools/wine/run.sh --shot work/shot.png
#
# The container uses its own prefix (work/wine-i386) because a 32-bit prefix cannot be shared with
# the host's 64-bit one. Files it writes belong to the calling user (--userns=keep-id).
set -euo pipefail
REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
IMAGE="${PIT_WINE_IMAGE:-localhost/pitagoras-wine32}"

if [[ "${1:-}" == "build" ]]; then
    shift
    exec podman build --arch 386 -t "$IMAGE" "$@" -f "$REPO/tools/wine/Containerfile" "$REPO/tools/wine"
fi

(($#)) || { echo "usage: $0 build | <command> [args...]" >&2; exit 2; }

# PIT_FONTS: a folder with the user's own Arial / Courier New TrueType files, mounted read only and
# installed into the prefix by setup.sh. Without them Wine uses Liberation fonts, whose average
# character width differs from Arial's, so text squeezed to a CreateFont width comes out narrower
# than on Windows (docs/re-notes.md).
# PIT_SCREEN: the display size for run.sh, such as 1024x900 (default 1024x768).
fonts=()
[[ -n "${PIT_FONTS:-}" ]] && fonts=(-v "$PIT_FONTS:/fonts:ro")

exec podman run --arch 386 --rm --userns=keep-id --network=none "${fonts[@]}" \
    -v "$REPO:$REPO" -w "$REPO" \
    -e PIT_WORK="${PIT_WINE_WORK:-$REPO/work/wine-i386}" \
    -e PIT_DATA="${PIT_DATA:-$REPO/Pitagoras 2000}" \
    -e PIT_WINE_THEME="${PIT_WINE_THEME:-}" \
    -e PIT_SCREEN="${PIT_SCREEN:-}" \
    -e WINEDEBUG="${WINEDEBUG:--all}" \
    -e HOME="${PIT_WINE_WORK:-$REPO/work/wine-i386}/home" \
    "$IMAGE" "$@"
