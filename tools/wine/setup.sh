#!/usr/bin/env bash
# Create the Wine prefix (once) and reset C:\PIT-D to a fresh copy of the user's data folder.
# Idempotent: run it before every session that must start from the installed state.
set -euo pipefail
source "$(dirname "${BASH_SOURCE[0]}")/env.sh"

[[ -f "$PIT_DATA/Pit2000.exe" ]] || { echo "Pit2000.exe not found in PIT_DATA=$PIT_DATA" >&2; exit 1; }

if [[ ! -f "$WINEPREFIX/system.reg" ]]; then
    mkdir -p "$PIT_WORK"
    DISPLAY= timeout 300 wineboot --init >/dev/null 2>&1
    timeout 60 wineserver --wait
fi

# The program writes into its own folder (e.g. PIT.WTS), so it always runs on a copy.
rm -rf "$PIT_INSTALL"
cp -r "$PIT_DATA" "$PIT_INSTALL"
echo "prefix: $WINEPREFIX"
echo "C:\\PIT-D reset from: $PIT_DATA"
