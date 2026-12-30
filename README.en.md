# Reader Custom

![Reader Custom](docs/images/banner.png)

**A lightweight native offline reader for Windows — a personal customization of binbyu/Reader**

[中文](README.md) · v6 · C++ / Win32 x64 · networkless · custom modifications under MIT

> This repository is a public personal customization based on the source of [binbyu/Reader](https://github.com/binbyu/Reader) (`master` commit `c7acef2`, displayed version 3.1.6.5). It keeps the custom changes, build script and release notes. **It is not the official upstream repository.**

## Screenshots

![Reader Custom — UI mockup](docs/images/overview.png)

> This is a **UI mockup with demo data** showing the reading view and typography controls. The real window and content depend on your books and settings.

## Overview

Reader is a lightweight desktop reader built with native Win32 APIs and C/C++, with no extra runtime framework. This custom edition starts from the upstream source and focuses on **background auto-hide and hotkey restore under Windows 10 22H2**, built as a local-only **x64 Release, networkless** binary.

The custom changes are concentrated in `Reader\utils\SingleApp.cpp`, `Reader\utils\SingleApp.h`, `Reader\ui\MainWin.cpp` and `Reader\common\main.cpp` (plus related files).

## Features

### Reading and typography (inherited from upstream)

- **Local ebook formats**: TXT, EPUB and MOBI; TXT includes automatic encoding detection to reduce garbled text.
- **Native and lightweight**: C/C++ and Win32 APIs; fast launch and low memory use.
- **Reading display**: window and font transparency, borderless minimal mode, fullscreen, always-on-top, solid/color-picked/tiled background images, auto-hide when the mouse leaves the window, quick hide.
- **Typography**: font, size, color, letter/line/paragraph spacing, padding, blank-line compression, first-line indent and English word wrap.
- **Rendering**: Direct2D hardware acceleration with a GDI+ fallback on older systems.
- **Navigation**: auto page turn, left/right zone click paging, smooth mouse-wheel scrolling, jump by percentage, full-text search, bookmarks and chapter navigation.
- **Table of contents**: custom regular expressions for parsing TXT chapter headings.
- **Cache conversion tool**: `tool\olweb2txt.exe` converts cached files into plain `.txt`.

### About "networkless"

This custom edition removes `ENABLE_NETWORK;` from the preprocessor definitions in `Reader\Reader.vcxproj` during the build. Online book sources, web serial crawling and the Legado LAN web reader are therefore **not compiled**. This build is for offline reading: opening local TXT/EPUB/MOBI files, typography adjustments, hotkeys and auto-hide work without a network connection. Upstream documentation about online sources and refreshing chapters (`F5` / `Ctrl+F5`) does not apply to this build.

### Custom improvements

1. **Background auto-hide and quick restore**
   - The window can auto-hide when it is not in the foreground; a restore hotkey or launching the program again brings it back.
   - This edition hardens coordination between bringing the window to the foreground, setting focus and the auto-hide timer.

2. **v4: keyboard hook and focus self-healing**
   - Relaxes the keyboard hook's focus condition so key events are still delivered after the window is hidden.
   - Adds focus self-healing to the `IDT_AUTOHIDE` auto-hide timer.
   - Sets focus explicitly when `showWindow(true)` shows the window.

3. **v5: Windows 10 22H2 adaptation**
   - Adds `SingleApp::bringToForeground` as the unified way to bring the window forward.
   - Works around Windows 10 UIPI (User Interface Privilege Isolation): a normal-privilege process does not receive keys while a higher-privilege window is in the foreground. On systems that allow silent elevation, a high-privilege restore helper is launched as `--restore-helper <mainWnd> <mainPid>` to restore the window.
   - On a second launch, the existing window is restored via `AllowSetForegroundWindow` + `WM_RESTORE_WINDOW`.
   - If Windows would show a UAC prompt, the helper is not started and the original restore logic is kept.

4. **v6: fix "a single Ctrl restores the hidden window"**
   - In `Reader\utils\SingleApp.cpp` and `Reader\ui\MainWin.cpp`, each key event corrects the other modifier's state with `GetAsyncKeyState` (the current key still comes from the keyboard event).
   - A trigger latch ensures restore fires only once when **Ctrl and Alt are both actually held** and the window is hidden; releasing either key resets the latch, preventing a lone Ctrl from waking the window.
   - The restore hotkey is holding `Ctrl + Alt` together.

## Building

### Requirements

- Windows x64;
- Visual Studio Build Tools (MSVC v143, including MSBuild and the C++ toolset);
- Windows 10 SDK 10.0;
- PowerShell 5.1 or later.

### One-command build

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\build_reader.ps1
```

What the script does:

1. Locates MSBuild in order: `MSBUILD_EXE` environment variable → latest instance via `vswhere` → common locations such as `C:\VSBuildTools\MSBuild\Current\Bin\MSBuild.exe` and Visual Studio install paths;
2. Temporarily removes `ENABLE_NETWORK;` from `Reader\Reader.vcxproj` (the original file is restored in a `finally` block);
3. Cleans and builds `Release|x64`, logging to `build\build.log`;
4. Produces `x64\Release\Reader.exe` and prints its size and SHA256.

The upstream `rebuild.bat` builds multiple platforms and online/offline variants; this customization uses **x64 Release networkless** only.

### Output

```text
x64\Release\Reader.exe
```

Build directories, logs and intermediate files are local artifacts. If you open the solution in Visual Studio, make sure the platform is `x64`, the configuration is `Release`, and `ENABLE_NETWORK` is not defined.

## Usage

- Run `Reader.exe`, press `Ctrl + O` or drop an ebook file into the window to open it; local TXT, EPUB and MOBI are supported.
- All shortcuts can be changed under **Settings → Key settings**. Common defaults:
  - **Open file**: `Ctrl + O`
  - **Find**: `Ctrl + F`; **jump by percentage**: `Ctrl + G`
  - **Font bigger / smaller**: `Ctrl + =` / `Ctrl + -`
  - **Always on top**: `Ctrl + T`; **fullscreen**: `F11` / `Esc`; **borderless**: `F12`
  - **Quick hide / show**: `Alt + H` (or hold both mouse buttons)
  - **Toggle auto-hide when the mouse leaves the window**: `Ctrl + Alt + Shift + P`
  - **Paging**: `←` / `→`; **previous/next chapter**: `Ctrl + ←` / `Ctrl + →`; **auto page turn**: `Space`
  - **Bookmark**: `Ctrl + M`; **edit/copy mode**: `Ctrl + E`
- In this customized build, hold `Ctrl + Alt` together to restore an auto-hidden window; launching `Reader.exe` again also restores the existing window (v5 logic).
- Settings are stored in `.settings.json` next to the executable (an older version used the hidden file `.cache.dat`). To reset, quit the app, delete the file and launch again.

See `misc\readme.txt`, `doc\bs.md` and `CHANGELOG.md` for upstream documentation on keys, book sources (online upstream builds only) and advanced features. The original upstream README is archived at [`docs/UPSTREAM-README.md`](docs/UPSTREAM-README.md).

## Repository layout

```text
Reader\                 C++ sources and project files (Reader.sln, Reader.vcxproj, etc.)
3rdparty\               third-party libraries (see their own license files)
doc\                    upstream docs and image assets
misc\                   upstream reference manual and samples
tool\                   helper tools (including olweb2txt.exe)
Reader.sln              Visual Studio solution
Reader\Reader.vcxproj   project file
build_reader.ps1        one-command x64 networkless build script for this customization
build\                  local build logs (generated)
x64\                    build output (generated)
LICENSE                 MIT license for additions/modifications by linnahan
NOTICE                  scope of the license
docs\images\            README artwork
docs\UPSTREAM-README.md archived upstream README
```

## License and attribution

- **Upstream**: [binbyu/Reader](https://github.com/binbyu/Reader), commit `c7acef2` on `master` (displayed version 3.1.6.5). Copyright of the upstream source belongs to the upstream author. The upstream repository currently provides **no `LICENSE` file** (GitHub API reports `license: null`), so the upstream code must not be treated as MIT- or otherwise open-source-licensed.
- **Additions and modifications in this edition**: made by linnahan and licensed under the MIT License, Copyright (c) 2026 linnahan — see [`LICENSE`](LICENSE).
- **Scope**: `LICENSE` applies only to linnahan's original modifications/additions and grants no rights to the upstream code or third-party libraries under `3rdparty\`. See [`NOTICE`](NOTICE). Components under `3rdparty\` remain subject to their respective copyright and license terms.
- **Redistribution**: before redistributing upstream code or derived parts from this repository, confirm authorization and applicable terms with the upstream author. This repository is a personal customization and source archive, not an official upstream release.
- Badges, contact details and disclaimers in the archived upstream README belong to the upstream project; see [`docs/UPSTREAM-README.md`](docs/UPSTREAM-README.md).

## Changelog

| Version | Notes |
|---|---|
| **v6** (2026-12-30) | Fixes restore triggered by a single Ctrl; restore only fires while Ctrl + Alt are both actually held and resets when either is released; each key event corrects the other modifier with `GetAsyncKeyState` |
| v5 | Windows 10 22H2 adaptation: `SingleApp::bringToForeground`, `--restore-helper` elevated restore helper, second-instance restore through `AllowSetForegroundWindow` + `WM_RESTORE_WINDOW` |
| v4 | Relaxed keyboard-hook focus condition, `IDT_AUTOHIDE` focus self-healing, focus set in `showWindow(true)` |
| Build customization | x64 Release networkless; `build_reader.ps1` removes `ENABLE_NETWORK` and restores the project file afterwards |
