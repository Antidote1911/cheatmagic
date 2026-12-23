# CheatMagic

[![Build](https://github.com/Antidote1911/cheatmagic/actions/workflows/build.yml/badge.svg)](https://github.com/Antidote1911/cheatmagic/actions/workflows/build.yml)
[![Latest release](https://img.shields.io/github/v/release/Antidote1911/cheatmagic)](https://github.com/Antidote1911/cheatmagic/releases/latest)
[![Downloads](https://img.shields.io/github/downloads/Antidote1911/cheatmagic/total)](https://github.com/Antidote1911/cheatmagic/releases)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue)](LICENSE)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C?logo=cplusplus)](https://en.cppreference.com/w/cpp/20)
[![Qt 6](https://img.shields.io/badge/Qt-6-41CD52?logo=qt)](https://www.qt.io)
![Platforms](https://img.shields.io/badge/platforms-Linux%20%7C%20Windows-lightgrey)
[![Manual](https://img.shields.io/badge/manual-online-informational)](https://antidote1911.github.io/cheatmagic/)

🇫🇷 [Version française](README.fr.md)

**Memory editor and trainer generator for Linux and Windows**, written in C++20 / Qt 6 and inspired by
[Cheat Engine](https://www.cheatengine.org/). All the code is original.

CheatMagic finds and changes values (health, ammo, gold…) in a game's memory, traces back to the
code that modifies them, then **generates a small standalone trainer** (a single executable with no
dependency) that applies these cheats with keyboard shortcuts.

📖 **[Full user manual](https://antidote1911.github.io/cheatmagic/)** (English / français, light or
dark theme): scan and value types, floats, memory options, pointers, hex view, scripts, trainers,
step-by-step tutorial.

![Main window](docs/main-window.png)

> ⚠️ Use it on your **single-player** games only. Cheating online harms other players and can get
> you banned: anti-cheat systems detect this kind of tool.

## Features

| Feature | Details |
|---|---|
| **Value scanner** | Byte, 2/4/8 bytes, float, double, text (UTF-8 / UTF-16, case-sensitive or not), array of bytes with wildcards (`48 8B ?? 05`, half bytes `4?`). |
| **Scan types** | Exact value, bigger / smaller than, between, unknown initial value, increased / decreased (by…), changed / unchanged. Float rounding: rounded, truncated, exact. **Signed or unsigned** integers (display and comparisons). |
| **Memory options** | Address range, writable / executable (yes / no / don't care), fast scan with alignment, pause the game while scanning, **restrict to one module**. |
| **"Not" option** | Inverts the search: any value except 100, outside the range, changed ↔ unchanged. |
| **Speedhack** | Speeds the game up or slows it down (×0.05 to ×50): the `libcmspeed.so` library is loaded into the running game (remote dlopen) and hooks `clock_gettime` / `gettimeofday`. Continuous time, never going backwards. Native 64-bit Linux games. |
| **Structure dissection** | Memory read as a sequence of guessed typed fields (expandable pointers, integers, floats, text), updated live; a field can be added to the table with its pointer path. List of **memory regions** (protections, files). |
| **Undo scan** | Back to the previous result. |
| **Cheat table** | Freezing values (normal, allow increases, allow decreases), editing values, hex display, signed / unsigned, address expressions, scripts. Nested, collapsible **groups** whose checkbox enables everything inside. Shortcuts: Space to toggle, Del to delete. |
| **Address expressions** | CE-compatible: `game.exe+1F00`, `"libfoo.so.6"+10`, `[[game.exe+10]+28]+8`, symbols, `#100` (decimal). |
| **Pointer scan** | Static paths `module+offset -> … -> target`, multithreaded, dead-end pruning, filtering after a game restart, export / import. |
| **"What writes to / accesses this address?"** | **Hardware** breakpoints (DR0–DR7): ptrace on Linux, debugging API on Windows (including 32-bit WOW64 games). List of instructions, hit counts, registers. |
| **Memory viewer** | Hex editor (direct editing, modified bytes in red) + x86/x64 disassembler (Capstone): function names (ELF/PE symbols, demangled Rust and C++ names), resolved `call` targets and imports, values of `[rip ± X]` operands, jump arrows, register highlighting, cross-references, instruction search, comments and bookmarks saved in the table. Edit an instruction (built-in mini assembler or bytes), NOP, restore. "Which addresses does this instruction access?". |
| **Built-in debugger** | Software breakpoints (`int3`, invisible to reads and preserved by patches) and hardware ones (execute, write, access), **conditional** (`rax == 5 && [rdi+10] > #100`); pause, continue, step into / over / out, run to cursor, set rip; editable registers (+ xmm), stack with return addresses, threads; **trace** of N instructions with their registers; **change registers at this location** (the breakpoint changes registers and lets the game continue). **Launch under the debugger** (stops at the entry point) or attach from the main window. Linux (ptrace) and Windows (debugging API). Launch of an external debugger (edb, x64dbg) on the opened game. |
| **AOB signatures** | Generates a unique signature for an instruction (relative addresses replaced by `??`) and **automatically creates a script** (NOP or modified instruction) that survives game updates. |
| **Patch scripts** | Syntax close to the Auto Assembler: `[ENABLE]`/`[DISABLE]`, `aobscan`, `aobscanmodule`, `aobscanregion`, `define`, `registersymbol`, `db/dw/dd/dq`, `dd (float)1.5`, `nop N`, `readmem`, **code injection** (`alloc`, `dealloc`, `label`, assembled instructions, template generated from the disassembler). An empty `[DISABLE]` **automatically restores** the original bytes. Transactional writes (all or nothing). |
| **Tables** | JSON `.cmt` format + **import of Cheat Engine `.ct` tables** (addresses, pointers, types, sign, group tree). |
| **Processes** | Filterable list, pause / resume, **launching an executable** from CheatMagic (and `.exe` files through Wine), detection of Wine/Proton games (`.exe` name and 32/64-bit PE architecture). |
| **Standalone trainer** | See below. |

### Improvements over Cheat Engine

- Native on **Linux** (including Windows games under Wine / Proton) and Windows, interface in English and French.
- Multithreaded scans on all cores, scan limited to one module.
- "Unknown initial value" scan of big games: above 512 MiB, the memory snapshot goes to mapped
  temporary files (`~/.cache/cheatmagic`, or `CHEATMAGIC_TMPDIR`) instead of RAM; they disappear
  on their own, even after a crash.
- Automatic disabling without a `[DISABLE]` section, transactional scripts.
- AOB signature + script generation (NOP or modified instruction) from the debugger or the disassembler.
- **Truly standalone**, tiny trainers (static binary, no DLL), which can be generated for Linux
  **and** Windows from Linux.

## Standalone trainer

Menu **File › Generate standalone trainer…** (Ctrl+T): choose the table entries, the action
(freeze / set / add a value, enable a script), a shortcut (F1–F12, digits, numeric keypad, letters,
with or without Ctrl / Alt / Shift) and the target platform.

The trainer is a precompiled *stub* (no dependency) to which CheatMagic appends the configuration.
When launched it waits for the game, attaches to it, and applies the cheats through **global**
shortcuts or a click on the line.

![Trainer](docs/trainer.png)

The interface is a window in the spirit of old-school *keygens*: borderless (drag it by its
header), starfield, copper bars, sine scroller (title + "About" text) and an oscilloscope of the
music.

- **Music**: choose an **`.xm`** tracker module (or `.mod` / `.s3m`) in the dialog; it is embedded
  in the executable and played in a loop by [libxm](third_party/libxm). `♪` button to mute, `--mute`
  option to start silent. No module is provided: use music you have the rights to (see for example
  [The Mod Archive](https://modarchive.org/)).
- **Logo**: an image (transparent PNG recommended, 560×180 at most, scaled down otherwise) replaces
  the title in the header.
- **Icon**: a square image becomes the window icon and, for Windows, the icon of the `.exe`
  (the stub's 16 / 32 / 48 / 64 px icons are replaced in place).
- **Accent colour** of your choice.
- **Still dependency-free**: rendering is done in software. On Windows the stub only uses
  GDI + waveOut; on Linux it speaks the X11 protocol directly on the socket (XWayland included) and
  sends sound to `pacat`, `pw-cat` or `aplay` when they are present. The Linux binary stays 100%
  static.
- **Linux**: `sudo ./my_trainer` (memory access + global shortcuts through `/dev/input`). Without
  root, shortcuts work while the window has the focus. Without a display server, or with
  `--console`, the trainer falls back to the old text interface.
- **Windows**: double-click (as administrator if the game requires it).

Tip: use **static pointers** or **AOB scripts** in your trainers, they stay valid after the game
restarts (unlike raw addresses).

![Memory viewer](docs/memory-viewer.png)

## Language

The interface exists in **French** and **English** and follows the system language. To force it:
menu **Help › Language**, or `cheatmagic --lang fr|en|auto`. Generated trainers are also displayed
in the system language of whoever runs them.

Source texts are in French; English comes from the `src/core/i18n_en.inc` table
(`scripts/check_i18n.py` checks that no interface string is left out).

## Installation

- **Arch Linux / Packarch**: `cheatmagic` package from the [myrepo](https://github.com/packarch/myrepo) repository.
- **Windows and other Linux systems**: archives from the
  [Releases](https://github.com/Antidote1911/cheatmagic/releases) page, built by GitHub Actions.

## Building

Requirements: CMake ≥ 3.21, a C++20 compiler (GCC 11+, Clang 14+, MSVC 2022 — the trainers' music
needs a GNU/Clang C23 compiler: GCC 14+ or a recent MinGW-w64), Qt 6 (Widgets, Concurrent).
Optional: [Capstone](https://www.capstone-engine.org/) (disassembler), MinGW-w64 (to also build
the Windows stub from Linux).

### Linux

```bash
# Arch: sudo pacman -S qt6-base capstone cmake mingw-w64-gcc
# Debian/Ubuntu: sudo apt install qt6-base-dev libcapstone-dev cmake g++ mingw-w64
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
sudo setcap cap_sys_ptrace=eip build/cheatmagic   # access to other processes' memory
./build/cheatmagic
```

Trainer stubs are built in `build/stubs/` (`trainer-stub-linux` and, if MinGW is present,
`trainer-stub-windows.exe`).

**Permissions**: Linux (Yama `ptrace_scope=1`) only allows access to the memory of child
processes. Pick one: the `setcap` above, run with `sudo`, `echo 0 | sudo tee
/proc/sys/kernel/yama/ptrace_scope`, or start the game from **Process › Launch executable**.

### Windows

With Qt 6 and (optionally) Capstone through vcpkg:

```powershell
vcpkg install capstone
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake -DCMAKE_PREFIX_PATH=C:/Qt/6.x/msvc2022_64
cmake --build build --config Release
windeployqt build/Release/cheatmagic.exe
```

Run CheatMagic as administrator for protected games.

### CMake options

| Option | Default | Purpose |
|---|---|---|
| `CHEATMAGIC_BUILD_GUI` | ON | Qt interface (OFF = core + stub only) |
| `CHEATMAGIC_BUILD_TESTS` | ON | `testgame` example game and `core_test` test |
| `CHEATMAGIC_WINDOWS_STUB` | ON | On Linux, also builds the Windows stub with MinGW |

## Practising with the example game

```bash
./build/testgame              # health goes down, gold goes up…
./build/cheatmagic --pid $(pgrep -n testgame) examples/testgame.cmt
```

1. Type the displayed health, **First scan**; wait for it to change, type it again, **Next scan**.
2. Double-click the result to add it to the table, tick "Active" to freeze it.
3. Right-click › **What writes to this address?** → **Create script…** → **NOP** → **Create script**: invincibility.
4. Right-click › **Pointer scan** to get a stable address.
5. **Ctrl+T** to generate the trainer.

Automated test of the core (scan, pointers, debugger, scripts, trainer):

```bash
ctest --test-dir build --output-on-failure
```

## Architecture

```
src/core/      Qt-free core, shared by the interface and the trainers
  process_*    memory access (process_vm_readv/writev + /proc/pid/mem; Read/WriteProcessMemory)
  scanner      multithreaded scanner (dense bitmap / sparse blocks, cancellation)
  snapbuf      snapshots in RAM or in a mapped temporary file
  pointerscan  pointer map + depth-first search
  watcher      hardware breakpoints (ptrace / Windows debugging API)
  script       patch script engine + aobScan
  expression   CE-compatible address evaluator
  disasm       disassembler (Capstone) + AOB signatures
  trainer      trainer format (stub + payload + "CMTRAIN1" magic)
src/gui/       Qt 6 interface
src/trainer/   standalone trainer stub
  engine       logic (finding the game, shortcuts, freezes, scripts)
  gui          software-rendered "keygen" interface
  window_*     Win32/GDI window and raw X11 (no Xlib)
  music, audio_*  module playback (libxm) and sound output
  console      fallback text interface (Linux)
third_party/   libxm (WTFPL)
examples/      practice game + example table
tests/         end-to-end test of the core
```

## License

CheatMagic is distributed under the [MIT](LICENSE) license. Third-party components included in the
repository: [libxm](third_party/libxm) (WTFPL v2) and the glyphs of `src/trainer/font8x16.hpp`,
derived from Terminus Font (SIL Open Font License 1.1).

## Roadmap

- Built-in x86 assembler (Keystone) for code injection scripts (`alloc`, `jmp`, code cave).
- Speedhack, full step-by-step debugger, structure dissector, Lua scripting.
- Global shortcuts in the main interface.
- Trainer: full-frame background image, 256 px icon, native Wayland window.
- Validation on real Windows (the Windows code is compiled and checked with MinGW; testing in progress).
