# Packaging

How the port is installed and packaged for Windows and Linux (M7). macOS waits for the owner's
answer on signing ([PLAN.md](PLAN.md) §9). Every package holds the port only. No file of the
original goes in: on first run the user points the port at their own installed copy
([ui.md](ui.md#the-data-folder)).

## What a package holds

- The executable `pitagoras`, with the Qt libraries it needs.
- The port's own icon (`app/packaging/pitagoras.svg`, and `pitagoras.ico` made from it for the
  Windows executable). It is not the original's icon.
- `LICENSE` (GPL-3.0-or-later).
- For Wine's System font, which is built into the executable: its README, `COPYING.LIB`
  (LGPL-2.1-or-later), `AUTHORS` and its source `system.sfd`.
- On Linux, also the desktop entry `pitagoras.desktop` (it passes `desktop-file-validate`).

The install rules are in `app/CMakeLists.txt`; `cmake --install` lays them out:

| | Windows | Linux |
|---|---|---|
| executable | top folder, with the Qt DLLs and plugins that windeployqt copies (`qt_generate_deploy_app_script`) | `bin/` |
| licences | `LICENSE`, `licences/wine-fonts/` | `share/doc/pitagoras/` |
| desktop entry, icon | the icon inside the executable | `share/applications/`, `share/icons/hicolor/scalable/apps/` |

## Windows: a zip

`cpack` (ZIP generator, set in the top `CMakeLists.txt`) packs the install tree into
`pitagoras-VERSION-Windows-AMD64.zip`, with a top folder of the same name. To use it, unpack it
anywhere and run `pitagoras.exe`. The CI job `windows-zip` builds it with Qt 6.8 and Qt
Multimedia, and uploads it as the artifact `pitagoras-windows`.

```bash
cpack --config build/CPackConfig.cmake -C Release -B build/package
```

## Linux: an AppImage

The CI job `linux-appimage` builds on Ubuntu 22.04 (the oldest supported runner, so older systems
can run it) with Qt 6.8 and Qt Multimedia. It installs into an AppDir with
`DESTDIR=AppDir cmake --install build` (prefix `/usr`), and linuxdeploy with its Qt plugin bundles
the Qt libraries and makes the AppImage. That is uploaded as the artifact `pitagoras-linux`.
linuxdeploy comes from its `continuous` releases.

## What was checked

- The Linux install tree (`DESTDIR=… cmake --install build --prefix /usr`) holds the files above,
  and the installed executable draws the main screen with `--screen main`.
- `cpack` makes the zip on Linux with the same layout.
- The desktop entry validates.
- Not yet run: the two CI jobs, which need the repository pushed to GitHub. So the Windows zip
  (windeployqt, the icon resource) and the AppImage are **unchecked**, including whether
  linuxdeploy's Qt plugin bundles Qt Multimedia's plugins with `EXTRA_QT_MODULES=multimedia`
  (without them the AppImage is silent, as the port is without Qt Multimedia).
