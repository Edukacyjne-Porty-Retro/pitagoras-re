# Packaging

How the port is installed, packaged and released for Windows, Linux and macOS. Every package
holds the port only. No file of the original goes in: on first run the user points the port at
their own installed copy ([ui.md](ui.md#the-data-folder)). The user-facing instructions are in the
[README](../README.md).

## What a package holds

- The executable `pitagoras` (on macOS the bundle `pitagoras.app`), with the Qt libraries it needs.
- The port's own icon (`app/packaging/pitagoras.svg`; `pitagoras.ico` for the Windows executable
  and `pitagoras.icns` for the macOS bundle are made from it). It is not the original's icon.
- `README.md` and `LICENSE` (GPL-3.0-or-later).
- For Wine's System font, which is built into the executable: its README, `COPYING.LIB`
  (LGPL-2.1-or-later), `AUTHORS` and its source `system.sfd`.
- On Linux, also the desktop entry `pitagoras.desktop` (it passes `desktop-file-validate`).

The install rules are in `app/CMakeLists.txt`; `cmake --install` lays them out:

| | Windows | macOS | Linux |
|---|---|---|---|
| program | top folder, with the Qt DLLs and plugins that windeployqt copies | `pitagoras.app`, filled by macdeployqt, then signed ad hoc | `bin/` |
| README, licences | `README.md`, `LICENSE`, `licences/wine-fonts/` | the same, beside the bundle | `share/doc/pitagoras/` |
| icon | inside the executable | inside the bundle (`Resources/pitagoras.icns`) | `share/applications/`, `share/icons/hicolor/scalable/apps/` |

windeployqt and macdeployqt run through `qt_generate_deploy_app_script`.

## The packages

`cpack` packs the install tree: a zip on Windows (and Linux, for checking) with a top folder of the
same name, a disk image (DragNDrop, volume "Pitagoras", with the usual link to Applications) on
macOS. The release workflow names them with `-D CPACK_PACKAGE_FILE_NAME=…`.

```bash
cpack --config build/CPackConfig.cmake -C Release -B build/package
```

- **Windows**: `pitagoras-VERSION-windows-x64.zip`; unpack anywhere, run `pitagoras.exe`. Not
  signed, so SmartScreen may warn.
- **macOS**: `pitagoras-VERSION-macos.dmg`, one universal bundle (arm64 and x86_64, deployment
  target macOS 12, Qt 6.8's minimum). The owner has no Apple developer account
  ([PLAN.md](PLAN.md#1-decisions)), so the bundle carries only an ad-hoc signature (`codesign --sign -` after macdeployqt, which Apple
  silicon needs to run modified binaries at all) and is not notarised: Gatekeeper blocks the first
  start until the user allows it (README).
- **Linux**: `pitagoras-VERSION-linux-x86_64.AppImage`, built on Ubuntu 22.04 (the oldest
  supported runner, so glibc 2.35 and newer run it). `DESTDIR=AppDir cmake --install build`
  (prefix `/usr`), then linuxdeploy with its Qt plugin (from their `continuous` releases) bundles
  the Qt libraries, Qt Multimedia's plugins with `EXTRA_QT_MODULES=multimedia`, and makes the
  AppImage.

## Releases

`.github/workflows/release.yml` builds the three packages with Qt 6.8 and Qt Multimedia, and calls
`build.yml` (which also runs by itself for other branches and pull requests) for the tests. Nothing
is published unless all of them pass. `tools/publish-release.sh` then publishes:

- A push to `main` or `master` (or a manual run there) makes the release `build-<hash>`, marked
  **Latest**, with packages named `pitagoras-<hash>-…`. Only when it is complete are the older
  `build-…` releases and their tags deleted. A newer push cancels an older run, and a rerun of an old
  run publishes nothing.
- The tag has the prefix because git cannot tell a tag that is a bare hash from the commit.
- A tag `vX.Y.Z` makes a release `Pitagoras vX.Y.Z` with packages `pitagoras-X.Y.Z-…` and
  generated notes, also marked Latest until the next push; it is never deleted. The project version
  in `CMakeLists.txt` (bundle version) is set by hand.

## What was checked

- The Linux install tree (`DESTDIR=… cmake --install build --prefix /usr`) holds the files above,
  the installed executable draws the main screen with `--screen main`, and `cpack` makes the zip,
  also with a file name given by `-D CPACK_PACKAGE_FILE_NAME`.
- The desktop entry validates; the `.icns` holds PNG images of 16 to 1024 pixels in the right
  entries (checked by a parser; no macOS here); the workflow files parse as YAML.
- The release workflow has run on GitHub. Its first macOS build failed to link, as Qt 6.8 asks for
  the AGL framework that newer macOS SDKs no longer have; `app/CMakeLists.txt` now drops it. The
  runs since then, and the packages themselves (the Windows zip, the disk image, and whether the
  AppImage brings Qt Multimedia's plugins, without which the port is silent), are **unchecked**.
