#!/usr/bin/env bash
# Run the original headless under Xvfb, take a screenshot, and shut everything down.
#
#   tools/wine/run.sh [--shot FILE] [--wait SECONDS] [--log FILE] [--keep] [--steps FILE]
#
# --wait  seconds to let the program run before the screenshot (default 15)
# --log   file for Wine's output; set WINEDEBUG (e.g. +int21,+relay) to trace
# --keep  do not reset C:\PIT-D first (keep the state of the previous run)
# --steps file of UI steps run after --wait, one per line (screen coordinates of the display, 1024x768
#         unless PIT_SCREEN gives another size):
#         click X Y | dclick X Y | move X Y | focus | key KEYS | type TEXT | sleep SECONDS | shot FILE | # comment
#         | wnd FILE [HWND] (the window tree, or one window in detail, from winedbg "info wnd")
#         | tree FILE (every window with class, text, id, style and screen rectangles, from
#           work/wndtree.exe: i686-w64-mingw32-gcc -O2 -s -o work/wndtree.exe tools/wine/wndtree.c)
# Prints the visible top-level window titles. Exits non-zero if no window appeared.
set -euo pipefail
source "$(dirname "${BASH_SOURCE[0]}")/env.sh"

shot="" wait_s=15 log=/dev/null keep=0 steps=""
while (($#)); do
    case "$1" in
        --shot) shot="$2"; shift 2 ;;
        --wait) wait_s="$2"; shift 2 ;;
        --log)  log="$2"; shift 2 ;;
        --keep) keep=1; shift ;;
        --steps) steps="$2"; shift 2 ;;
        *) echo "unknown option: $1" >&2; exit 2 ;;
    esac
done

((keep)) || "$(dirname "${BASH_SOURCE[0]}")/setup.sh" >/dev/null

# Start Xvfb on a free display.
fifo="$(mktemp -u)"; mkfifo "$fifo"
Xvfb -displayfd 3 -screen 0 "${PIT_SCREEN:-1024x768}x24" -nolisten tcp 3>"$fifo" >/dev/null 2>&1 &
xvfb_pid=$!
read -r -t 10 disp <"$fifo"; rm -f "$fifo"
export DISPLAY=":$disp"

cleanup() {
    timeout 20 wineserver -k >/dev/null 2>&1 || true
    kill "$xvfb_pid" 2>/dev/null || true
}
trap cleanup EXIT

(cd "$PIT_INSTALL" && exec timeout $((wait_s + 300)) wine Pit2000.exe) >"$log" 2>&1 &

sleep "$wait_s"
if [[ -n "$steps" ]]; then
    while read -r verb rest; do
        case "$verb" in
            ''|'#'*) ;;
            click)  read -r x y <<<"$rest"; xdotool mousemove "$x" "$y" click 1; sleep 1 ;;
            dclick) read -r x y <<<"$rest"; xdotool mousemove "$x" "$y" click --repeat 2 1; sleep 1 ;;
            move)   read -r x y <<<"$rest"; xdotool mousemove "$x" "$y" ;;
            # focus: give the keyboard to the window under the pointer for good, so that keys
            # still reach it after the pointer moves away (no window manager: focus follows it).
            focus)  eval "$(xdotool getmouselocation --shell)"; xdotool windowfocus --sync "$WINDOW" ;;
            key)    xdotool key $rest; sleep 1 ;;
            type)   xdotool type --delay 50 -- "$rest"; sleep 1 ;;
            sleep)  sleep "$rest" ;;
            shot)   import -window root "$rest" ;;
            wnd)    read -r f h <<<"$rest"
                    timeout 60 wine winedbg --command "info wnd${h:+ $h}" >"$f" 2>&1 || true ;;
            tree)   timeout 60 wine "$(dirname "${BASH_SOURCE[0]}")/../../work/wndtree.exe" >"$rest" 2>/dev/null || true ;;
            *) echo "unknown step: $verb" >&2 ;;
        esac
    done <"$steps"
fi
titles="$(xdotool search --onlyvisible --name '.' getwindowname %@ 2>/dev/null | grep -v '^Default IME$' || true)"
[[ -n "$shot" ]] && import -window root "$shot"
echo "$titles"
[[ -n "$titles" ]]
