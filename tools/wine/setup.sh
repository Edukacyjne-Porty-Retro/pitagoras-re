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

# The user's own Arial and Courier New, when container.sh mounted them (PIT_FONTS).
if [[ -d /fonts ]]; then
    fontdir="$WINEPREFIX/drive_c/windows/Fonts"
    mkdir -p "$fontdir"
    find /fonts -maxdepth 1 -type f \( -iname 'arial*.ttf' -o -iname 'cour*.ttf' \) \
        -exec cp -t "$fontdir" {} +
fi

# The program registers its symbol font with AddFontResource("pit-smb.fot"); the user's folder has
# only PIT-SMB.TTF, so that fails and Greek letters come out as Latin ones (docs/re-notes.md).
# Installing the TrueType file in the prefix makes PitagorasSymbol available.
fontdir="$WINEPREFIX/drive_c/windows/Fonts"
mkdir -p "$fontdir"
find "$PIT_DATA" -maxdepth 1 -type f -iname 'pit-smb.ttf' -exec cp -t "$fontdir" {} +

# The program writes into its own folder (e.g. PIT.WTS), so it always runs on a copy.
rm -rf "$PIT_INSTALL"
cp -r "$PIT_DATA" "$PIT_INSTALL"
echo "prefix: $WINEPREFIX"
echo "C:\\PIT-D reset from: $PIT_DATA"
