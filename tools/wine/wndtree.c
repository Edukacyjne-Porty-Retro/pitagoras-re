/* wndtree: print every window on the desktop with its geometry, for comparing screens of the
 * original with the port (docs/ui.md). Built with the host's MinGW by tools/wine/run.sh and run inside
 * the Wine container; Wine shares one window manager between 16- and 32-bit programs, so the
 * original's windows are listed too.
 *
 * One line per window, children indented under their parent in Z order:
 *   <hwnd> class="<class>" text="<text>" id=<id> style=<hex> exstyle=<hex> vis=<0|1>
 *          win=<left>,<top>,<w>x<h> client=<left>,<top>,<w>x<h>
 * win is the outer rectangle, client the client area, both in screen coordinates. Text is the
 * window text in the ANSI code page (CP1250 in the container's Polish locale), with `\` and `"`
 * escaped and control bytes as \xHH.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <windows.h>
#include <stdio.h>

static void put_quoted(const char *s)
{
    putchar('"');
    for (; *s; ++s) {
        unsigned char c = (unsigned char)*s;
        if (c == '\\' || c == '"')
            printf("\\%c", c);
        else if (c < 0x20 || c == 0x7f)
            printf("\\x%02x", c);
        else
            putchar(c);
    }
    putchar('"');
}

static void print_window(HWND w, int depth)
{
    char cls[256] = "", text[512] = "";
    RECT r, c;
    POINT o = {0, 0};
    GetClassNameA(w, cls, sizeof cls);
    GetWindowTextA(w, text, sizeof text);
    GetWindowRect(w, &r);
    GetClientRect(w, &c);
    ClientToScreen(w, &o);
    printf("%*s%08lx class=", 2 * depth, "", (unsigned long)(ULONG_PTR)w);
    put_quoted(cls);
    printf(" text=");
    put_quoted(text);
    printf(" id=%ld style=%08lx exstyle=%08lx vis=%d win=%ld,%ld,%ldx%ld client=%ld,%ld,%ldx%ld\n",
           (long)GetWindowLongA(w, GWL_ID), (unsigned long)GetWindowLongA(w, GWL_STYLE),
           (unsigned long)GetWindowLongA(w, GWL_EXSTYLE), IsWindowVisible(w) ? 1 : 0, r.left, r.top,
           r.right - r.left, r.bottom - r.top, o.x, o.y, c.right - c.left, c.bottom - c.top);
    for (HWND ch = GetWindow(w, GW_CHILD); ch; ch = GetWindow(ch, GW_HWNDNEXT))
        print_window(ch, depth + 1);
}

int main(void)
{
    for (HWND w = GetWindow(GetDesktopWindow(), GW_CHILD); w; w = GetWindow(w, GW_HWNDNEXT))
        print_window(w, 0);
    return 0;
}
