#!/usr/bin/env bash
# Run a command inside the 32-bit Wine container, with the repository mounted at the same path.
#
#   tools/wine/container.sh build                     # build the image once
#   tools/wine/container.sh tools/wine/run.sh --shot work/shot.png
#
# The container uses its own prefix (work/wine-i386) because a 32-bit prefix cannot be shared with
# the host's 64-bit one. Files it writes belong to the calling user (--userns=keep-id).
set -euo pipefail
REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
IMAGE="${PIT_WINE_IMAGE:-localhost/pitagoras-wine32}"

if [[ "${1:-}" == "build" ]]; then
    exec podman build --arch 386 -t "$IMAGE" -f "$REPO/tools/wine/Containerfile" "$REPO/tools/wine"
fi

(($#)) || { echo "usage: $0 build | <command> [args...]" >&2; exit 2; }

exec podman run --arch 386 --rm --userns=keep-id --network=none \
    -v "$REPO:$REPO" -w "$REPO" \
    -e PIT_WORK="$REPO/work/wine-i386" \
    -e PIT_DATA="${PIT_DATA:-$REPO/Pitagoras 2000}" \
    -e WINEDEBUG="${WINEDEBUG:--all}" \
    -e HOME="$REPO/work/wine-i386/home" \
    "$IMAGE" "$@"
