# Shared settings for the Wine harness. Source this file; do not run it.
#
# PIT_DATA   the user's installed "Pitagoras 2000" folder (read only; never modified)
# PIT_WORK   where the Wine prefix lives (git-ignored)

REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
PIT_DATA="${PIT_DATA:-$REPO/Pitagoras 2000}"
PIT_WORK="${PIT_WORK:-$REPO/work/wine}"

export WINEPREFIX="$PIT_WORK/prefix"
# win64 on the host's WoW64 Wine; the 32-bit container sets PIT_WINEARCH=win32.
export WINEARCH="${PIT_WINEARCH:-win64}"
export WINEDEBUG="${WINEDEBUG:--all}"
# A Polish locale makes Wine decode the program's CP1250 text correctly.
export LANG=pl_PL.UTF-8 LC_ALL=pl_PL.UTF-8

# The EXE hard-codes C:\PIT-D\ as its folder. The harness runs a copy there.
PIT_INSTALL="$WINEPREFIX/drive_c/PIT-D"
