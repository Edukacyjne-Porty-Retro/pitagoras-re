# Wine's System font

The port draws push-button captions and other System-font text with Wine's free System font for code
page 1250 (Central European), because Linux and macOS have no System font and the original's is
Microsoft's (docs/ui.md#standard-controls).

- `vgasyse.fon`: the compiled font, taken from Wine 11.23 (Arch Linux package `wine 11.23-1`,
  `/usr/share/wine/fonts/vgasyse.fon`). Wine builds it from `system.sfd` with its `sfnt2fon` tool,
  as the `#pragma makedep font vgasyse.fon` line in that file says (16 pixels, code page 1250,
  average width 7).
- `system.sfd`: its source (FontForge), from the Wine repository at tag `wine-11.23`,
  `fonts/system.sfd`. Copyright (C) 2004 Huw D M Davies, Dmitry Timoshkov.
- `COPYING.LIB`: the GNU Lesser General Public License 2.1, Wine's licence, under which both files
  are distributed (version 2.1 or, at your option, any later version).
- `AUTHORS`: Wine's list of authors, from the same tag.

The font is built into the application as a Qt resource (`app/CMakeLists.txt`) and read by
`app/systemfont.cpp`. It is not part of the original program and comes from no file of it.
