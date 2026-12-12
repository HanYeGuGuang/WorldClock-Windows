# 世界时钟 Windows 版

纯 Win32 桌面世界时钟，不链接 CRT、不带任何运行库，单个 exe 双击即用（Windows 7 及以上）。通过各国 NTP 授时服务器校准时间（断网自动回退系统时间），显示 24 个城市的时间与日期（读注册表时区数据，自动跟随夏令时），支持手动切换时间源与自动重校。

Android / iOS / Linux 版本在各自的仓库：

- [WorldClock-Android](https://github.com/HanYeGuGuang/WorldClock-Android) —— Android
- [WorldClock-iOS](https://github.com/HanYeGuGuang/WorldClock-iOS) —— iOS
- [WorldClock-Linux](https://github.com/HanYeGuGuang/WorldClock-Linux) —— Linux 终端版

## 下载安装

Release 里提供 64 位与 32 位两个单文件 exe：

```text
https://github.com/HanYeGuGuang/WorldClock-Windows/releases/download/v2026.12.12-7/WorldClock-2.0-windows-x64.exe
https://github.com/HanYeGuGuang/WorldClock-Windows/releases/download/v2026.12.12-7/WorldClock-2.0-windows-x86.exe
```

- `WorldClock-2.0-windows-x64.exe` —— 64 位系统（约 138 KB）
- `WorldClock-2.0-windows-x86.exe` —— 32 位系统 / 老机器（约 137 KB）

双击打开即用；右键属性里能看到文件版本 2.0.0.0。程序不写安装项、不落盘缓存，只读取系统时区数据。

## 编译

不需要 MSVC，用 clang + lld-link 交叉编译出 PE，且不链接 CRT。在 Linux / macOS 上即可完成（Windows 上装 LLVM 也可以）：

```bash
sudo apt install clang lld llvm python3    # 需要 clang、lld-link、llvm-dlltool、llvm-rc
./build.sh x64     # 64 位 → build/x64/WorldClock.exe
./build.sh x86     # 32 位 → build/x86/WorldClock.exe（默认也是 x86）
```

核心算法自测：

```bash
gcc -O2 -o test_core test_core.c && ./test_core
```

## 工程结构

```text
main.c             Win32 主程序：窗口、自绘城市列表、NTP 线程、时区渲染
win.h              手写 Win32 API 声明（不用 windows.h，免 SDK 依赖）
core.h             平台无关核心：二进制长除法、NTP 报文解析、时间戳换算
app.rc / app.ico   图标资源与 VERSIONINFO（文件版本 2.0.0.0）
app.manifest       Win7~Win11 兼容声明 + Common Controls 6
gen_defs.py        从用法生成 kernel32/user32/gdi32/advapi32/ws2_32/comctl32 的 .def
build.sh           clang + lld-link 构建脚本（x64 / x86）
test_core.c        核心算法自测（NTP 偏差与延迟）
```

## 技术要点

- `-ffreestanding -fno-builtin`、自备 `memset/memcpy`、`/nodefaultlib`、`/entry:WinMainCRTStartup`，进程内完全没有 CRT；导入表只有 6 个系统 DLL
- PE 子系统 `windows,6.01`（Win7+），嵌入 manifest 声明兼容性与 Common Controls 6，控件用系统主题绘制
- 时区数据读 `HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion\Time Zones`，自动跟随夏令时
- NTP 走 UDP 123，`core.h` 用纯整数做时间戳换算与长除法，避免依赖编译器运行库
- 校时服务器选择写注册表 `Software\WorldClockApp`，默认「自动」按顺序尝试

## 版本历史

- **v2026.12.12-7**（2026-12-12）：首个 Windows 版本，与 Android v2.0 同版本号；x64 + x86 双架构、24 个 NTP 服务器、24 城市、文件版本 2.0.0.0

## 许可

个人练习项目，可自由使用与修改。