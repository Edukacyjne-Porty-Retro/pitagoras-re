/* winsize CLASS WIDTH HEIGHT: gives a top-level window an outer size, as dragging its frame does.
 * The headless run has no window manager, so a frame it should draw cannot be dragged. Built and run
 * like wndtree.c.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <windows.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
    HWND w = argc == 4 ? FindWindowA(argv[1], NULL) : NULL;
    if (!w)
        return 1;
    return !SetWindowPos(w, NULL, 0, 0, atoi(argv[2]), atoi(argv[3]), SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}
