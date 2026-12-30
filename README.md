# Reader Custom

![Reader Custom](docs/images/banner.png)

**轻量的原生 Windows 离线阅读器 — 基于 binbyu/Reader 的个人定制版**

[English](README.en.md) · v6 · C++ / Win32 x64 · networkless · 自定义修改采用 MIT

> 本仓库是基于 [binbyu/Reader](https://github.com/binbyu/Reader)（`master` 分支 `c7acef2`，显示版本 3.1.6.5）源码的公开个人定制版，用于保存定制修改、构建脚本与版本记录。**它不是上游官方仓库。**

## 界面预览

![Reader Custom 界面示意](docs/images/overview.png)

> 图片为**界面示意图 · 演示数据 / UI mockup**，用来展示阅读界面与排版选项；实际界面与内容取决于你的书籍与设置。

## 项目简介

Reader 是使用原生 Win32 API 与 C/C++ 开发的轻量桌面阅读器，不依赖额外的运行框架，启动快、资源占用低。本定制版基于上游源码，重点解决 **Windows 10 22H2 下的后台自动隐藏与快捷键恢复**问题，并构建为纯本地的 **x64 Release、networkless** 版本。

当前定制版的主要改动集中在 `Reader\utils\SingleApp.cpp`、`Reader\utils\SingleApp.h`、`Reader\ui\MainWin.cpp`、`Reader\common\main.cpp` 等文件。

## 功能概览

### 阅读与排版（继承自上游）

- **本地电子书格式**：TXT、EPUB、MOBI；TXT 内置编码自动识别，减少乱码。
- **原生轻量**：C/C++ 与 Win32 API 实现，启动快，内存占用低。
- **阅读显示**：窗口透明度与字体透明度、无边框极简模式、全屏、窗口置顶、背景纯色/取色/背景图平铺、鼠标移出窗口自动隐藏、快速隐藏。
- **排版调节**：字体、字号、颜色、字距、行距、段距、内边距、压缩空行、首行缩进、英文自动换行（Word wrap）。
- **渲染**：Direct2D 硬件加速，旧系统可降级到 GDI+。
- **翻页与导航**：自动翻页、左右侧区域点击翻页、滚轮平滑滚动、按百分比跳转、全文查找、书签、章节跳转。
- **目录解析**：支持用自定义正则解析 TXT 章节目录，方便长篇小说定位。
- **缓存转换工具**：`tool\olweb2txt.exe` 可把缓存文件转换为标准 `.txt` 文本。

### 关于 networkless

本定制版在构建时从 `Reader\Reader.vcxproj` 的预处理器定义中移除了 `ENABLE_NETWORK;`，因此**不会编译在线书源、网络连载抓取与 Legado 局域网 Web 阅读等联网模块**。本版本面向离线阅读：打开本地 TXT / EPUB / MOBI 文件、调整排版、快捷键与自动隐藏均可在离线环境使用。上游文档中有关在线书源、刷新目录（`F5` / `Ctrl+F5`）的说明不适用于本构建。

### 定制改进

1. **后台自动隐藏与快捷恢复**
   - 窗口不在前台时可按设置自动隐藏；使用恢复热键或再次运行程序可以重新唤起。
   - 定制版加固了窗口置前、焦点设置与自动隐藏定时器之间的协作。

2. **v4：键盘钩子与焦点自愈**
   - 放宽键盘钩子的焦点判定条件，避免隐藏窗口后按键事件收不到。
   - 在 `IDT_AUTOHIDE` 自动隐藏定时器中加入焦点自愈逻辑。
   - `showWindow(true)` 显示窗口时主动设置焦点。

3. **v5：Windows 10 22H2 适配**
   - 新增 `SingleApp::bringToForeground`，统一窗口置前逻辑。
   - 针对 Windows 10 的 UIPI（用户界面特权隔离）限制：普通权限进程在处于前台的高权限窗口上收不到按键，因此在允许静默提权的系统上，以 `--restore-helper <mainWnd> <mainPid>` 拉起高权限恢复助手，由助手完成窗口唤起。
   - 再次运行程序（第二实例）时，通过 `AllowSetForegroundWindow` 与 `WM_RESTORE_WINDOW` 唤起已经存在的窗口。
   - 如果系统会弹出 UAC 提示，则不启动恢复助手，保留原有恢复逻辑。

4. **v6：修复「单按 Ctrl 就恢复隐藏窗口」**
   - `Reader\utils\SingleApp.cpp` 与 `Reader\ui\MainWin.cpp` 在每次按键事件中用 `GetAsyncKeyState` 实时校正另一个修饰键的状态（当前按键仍以键盘事件为准）。
   - 增加触发锁存：只有 **Ctrl 与 Alt 实际同时按住**且窗口处于隐藏状态时才触发一次恢复；任一键未按住即复位，避免单按 Ctrl 误唤醒。
   - 对应的恢复热键是同时按住 `Ctrl + Alt`（`Ctrl` 与 `Alt` 修饰键）。

## 构建

### 环境要求

- Windows x64；
- Visual Studio Build Tools（MSVC v143，包含 MSBuild 与 C++ 工具集）；
- Windows 10 SDK 10.0；
- PowerShell 5.1 或更高版本。

### 一键构建

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\build_reader.ps1
```

构建脚本会：

1. 依次查找 MSBuild：环境变量 `MSBUILD_EXE` → `vswhere` 找到的最新实例 → 常见的 `C:\VSBuildTools\MSBuild\Current\Bin\MSBuild.exe` 与 Visual Studio 安装路径；
2. 临时移除 `Reader\Reader.vcxproj` 中的 `ENABLE_NETWORK;`（构建完成后在 `finally` 中恢复原文件）；
3. 清理并构建 `Release|x64`，日志写入 `build\build.log`；
4. 在 `x64\Release\Reader.exe` 生成最终程序，并打印文件大小与 SHA256。

上游自带的 `rebuild.bat` 会构建多个平台与联网/无网络变体；本定制版只使用 **x64 Release networkless**。

### 产物

```text
x64\Release\Reader.exe
```

构建目录、日志与中间文件属于本地生成物。若使用 Visual Studio 打开解决方案，请自行确认目标平台为 `x64`、配置为 `Release`，且未定义 `ENABLE_NETWORK`。

## 使用说明

- 直接运行 `Reader.exe`，使用 `Ctrl + O` 或把电子书文件拖入窗口打开；支持本地 TXT、EPUB、MOBI。
- 所有快捷键均可在菜单 **【设置】 > 【按键设置】** 中自行修改。常用默认快捷键：
  - **打开文件**：`Ctrl + O`
  - **全文查找**：`Ctrl + F`；**按百分比跳转**：`Ctrl + G`
  - **字体放大 / 缩小**：`Ctrl + =` / `Ctrl + -`
  - **窗口置顶**：`Ctrl + T`；**全屏**：`F11` / `Esc`；**无边框**：`F12`
  - **快速隐藏 / 显示**：`Alt + H`（也可同时按鼠标左右键）
  - **鼠标移出窗口后自动隐藏开关**：`Ctrl + Alt + Shift + P`
  - **翻页**：`←` / `→`；**章节跳转**：`Ctrl + ←` / `Ctrl + →`；**自动翻页**：`空格`
  - **书签**：`Ctrl + M`；**编辑与复制模式**：`Ctrl + E`
- 定制版中，窗口自动隐藏或收起后，同时按住 `Ctrl + Alt` 可恢复；再次运行 `Reader.exe` 也会唤起已有窗口（v5 逻辑）。
- 设置保存在程序同级目录的 `.settings.json`（早期版本为隐藏文件 `.cache.dat`）。如需恢复默认设置，退出程序后删除该文件再重新启动。

更完整的按键、书源（仅上游联网版）与高级功能说明见 `misc\readme.txt`、`doc\bs.md` 与 `CHANGELOG.md`；上游 README 原文存档在 [`docs/UPSTREAM-README.md`](docs/UPSTREAM-README.md)。

## 仓库结构

```text
Reader\                 C++ 源码与工程文件（Reader.sln、Reader.vcxproj 等）
3rdparty\               第三方库（各自许可证见目录内文件）
doc\                    上游文档与图片资源
misc\                   上游参考手册与示例
tool\                   辅助工具（含 olweb2txt.exe）
Reader.sln              Visual Studio 解决方案
Reader\Reader.vcxproj   项目文件
build_reader.ps1        本定制版的一键 x64 networkless 构建脚本
build\                  本地构建日志（生成物）
x64\                    构建输出（生成物）
LICENSE                 由 linnahan 新增/修改部分的 MIT 许可
NOTICE                  许可作用范围说明
docs\images\            README 示意图
docs\UPSTREAM-README.md 上游 README 原文存档
```

## 许可与归属

- **上游项目**：[binbyu/Reader](https://github.com/binbyu/Reader)，本仓库基于其 `master` 分支 `c7acef2`（显示版本 3.1.6.5）。上游源码的版权归上游作者所有。上游仓库目前**没有提供 `LICENSE` 文件**（GitHub API 返回 `license: null`），因此不能将上游代码视为 MIT 或任意开源许可授权。
- **本定制版新增或修改的部分**：由 linnahan 完成，采用 MIT License，Copyright (c) 2026 linnahan，详见 [`LICENSE`](LICENSE)。
- **许可范围**：`LICENSE` 仅适用于 linnahan 新增或修改的部分，不授予上游代码或 `3rdparty\` 中第三方库的任何权利。详见 [`NOTICE`](NOTICE)。`3rdparty\` 下的组件仍适用其各自目录中的版权与许可条款。
- **再分发**：如需再分发本仓库中的上游源码或其衍生部分，请先确认上游作者的授权与适用条款；本仓库只是个人定制与源码留档，不代表上游官方立场。
- 上游 README 原文中的徽章、联系方式与免责声明属于上游项目；存档见 [`docs/UPSTREAM-README.md`](docs/UPSTREAM-README.md)。

## 版本记录

| 版本 | 内容 |
|---|---|
| **v6**（2026-12-30） | 修复单按 Ctrl 就恢复隐藏窗口；Ctrl + Alt 实际同时按住才触发、任一键松开即复位；每次按键用 `GetAsyncKeyState` 校正另一个修饰键 |
| v5 | Windows 10 22H2 适配：`SingleApp::bringToForeground`、`--restore-helper` 提权恢复助手、第二实例通过 `AllowSetForegroundWindow` + `WM_RESTORE_WINDOW` 唤起 |
| v4 | 放宽键盘钩子焦点判定、`IDT_AUTOHIDE` 焦点自愈、`showWindow(true)` 设置焦点 |
| 构建定制 | x64 Release networkless；`build_reader.ps1` 自动去除 `ENABLE_NETWORK` 并在结束后恢复工程文件 |
