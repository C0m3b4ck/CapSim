[🇵🇱 Polska wersja dokumentu](README_PL.md)

[![Total downloads](https://img.shields.io/github/downloads/C0m3b4ck/CapSim/total?style=flat-square)](https://github.com/C0m3b4ck/CapSim/releases)
[![Latest release](https://img.shields.io/github/v/release/C0m3b4ck/CapSim?style=flat-square)](https://github.com/C0m3b4ck/CapSim/releases/latest)
[![License: Apache-2.0](https://img.shields.io/badge/license-Apache--2.0-blue?style=flat-square)](LICENSE)

**🇪🇺 Made in Europe 🇪🇺**

# CapSim

A light program for simulating how a capacitor dies from overvoltage. Enter a value (there is a beginner mode), then watch the breakdown play out on the animation page with an event log and back/forward scrubbing.

# Supported OSes

![Windows x64](https://img.shields.io/badge/Windows-x64-0078D6?style=flat-square)
![Windows x86](https://img.shields.io/badge/Windows-x86-0078D6?style=flat-square)
![Linux](https://img.shields.io/badge/Linux-x64-333333?style=flat-square)

<div align="center">

<img src="https://raw.githubusercontent.com/C0m3b4ck/Bookworm-VisualBasic/main/badges/2000professional.svg" alt="Windows 2000 Professional" width="96" /><img src="https://raw.githubusercontent.com/C0m3b4ck/Bookworm-VisualBasic/main/badges/xp.svg" alt="Windows XP" width="96" /><img src="https://raw.githubusercontent.com/C0m3b4ck/Bookworm-VisualBasic/main/badges/vista.svg" alt="Windows Vista" width="96" /><img src="https://raw.githubusercontent.com/C0m3b4ck/Bookworm-VisualBasic/main/badges/7.svg" alt="Windows 7" width="96" /><img src="https://raw.githubusercontent.com/C0m3b4ck/Bookworm-VisualBasic/main/badges/8.svg" alt="Windows 8" width="96" /><img src="https://raw.githubusercontent.com/C0m3b4ck/Bookworm-VisualBasic/main/badges/10.svg" alt="Windows 10" width="96" /><img src="https://raw.githubusercontent.com/C0m3b4ck/Bookworm-VisualBasic/main/badges/11.svg" alt="Windows 11" width="96" /><img src="badges/tux.png" alt="Linux" width="96" />

</div>

<sub>Compatibility badges from <a href="https://github.com/C0m3b4ck/Bookworm-VisualBasic">Bookworm-VisualBasic</a>; visual indicator only. CapSim is not endorsed or certified by Microsoft.</sub>

Windows packages are self-contained: FLTK is statically linked, so no DLLs or
runtime install are needed.

| OS | Package |
|---|---|
| Windows 2000 – 11 (32-bit x86) | `CapSim-x86.exe` |
| Windows XP – 11 (x64 legacy) | `CapSim-x64-legacy.exe` |
| Windows Vista – 11 (x64) | `CapSim-x64.exe` |
| Linux x64 | `capsim` |

# Principles

- Fast, native and offline. FLTK used for minimal resource usage. No external server, API or website needed for program functionality.
- Portable. Does not require an installer or the user to manage any dependencies; the Windows builds are fully static.
- Privacy-conscious. No tracking, no telemetry, no external lookups.
- Resize-aware UI that scales from small windows up to large displays

# Features

- Two pages: enter the capacitor's values, then watch the overvoltage breakdown animate
- Beginner mode with the advanced values pre-filled; advanced inputs for type (electrolytic, tantalum, ceramic, film), ESR, ambient temperature and cooling
- Timeline computed up front and deterministic, so the animation scrubs backwards and forwards
- Event log covering the whole run — venting, arcing, explosion, or survival
- Capacitor look to choose from: aluminium (blue or black), tantalum, film (red) or ceramic
- Stored energy (E = C·U²/2) and the applied-to-rated voltage ratio
- Resize-aware UI that scales the whole layout; set `CAPSIM_UI_SCALE` to force a specific scale factor

# Download

**[Download the latest release →](https://github.com/C0m3b4ck/CapSim/releases/latest)**

Windows: run the `.exe` — nothing to install. Linux: `chmod +x capsim && ./capsim`.

# Building

FLTK 1.3.11 source is vendored in
[`external_libraries/fltk-1.3.11/`](external_libraries/fltk-1.3.11/) so the
Windows cross-builds are self-contained; Linux builds use the system FLTK
(1.3 or later) via `fltk-config`. Windows cross-builds need the
`x86_64-w64-mingw32-` and `i686-w64-mingw32-` gcc/g++ toolchains and `cmake`.

```bash
./build.sh                      # Linux -> build/capsim
./compile_windows.sh x64        # Windows Vista+ x64 -> build/CapSim-x64.exe
./compile_windows.sh x64-legacy # Windows XP+ x64 -> build/CapSim-x64-legacy.exe
./compile_windows.sh x86-legacy # Windows 2000+ x86 -> build/CapSim-x86.exe
```

One-shot wrappers are provided for each Windows target:
`build_windows_x64.sh`, `build_windows_x64_legacy.sh`,
`build_windows_x86_legacy.sh`.

The legacy targets are built to genuinely *load* on their target OSes: a shim
keeps APIs that are too new or absent there — `GetThreadId`, the Vista
condition-variable / SRWlock family and the wide-char CRT entry points — out of
the import table. Compatibility is established by auditing the PE import table,
not by running the binary.

| Dependency | Version | Bundled source | License |
|---|---|---|---|
| FLTK | 1.3.11 | [`external_libraries/fltk-1.3.11/`](external_libraries/fltk-1.3.11/) | LGPL v2 + FLTK exceptions |

# Author

Started on December 24th 2026 by C0m3b4ck.

# Bugs

This is a beta release (`v0.1.0-beta`). Please report issues on GitHub.

# Licenses

- CapSim: [Apache License 2.0](LICENSE)
- Bundled FLTK 1.3.11: LGPL v2 + FLTK exceptions — see [`external_libraries/fltk-1.3.11/COPYING`](external_libraries/fltk-1.3.11/COPYING)

# Credits

CapSim is based in part on the work of the FLTK project (https://www.fltk.org).
The UI-scaling policy and the legacy-Windows build layout are ported from
[CarCalc](https://github.com/C0m3b4ck/CarCalc). Thanks to the FLTK and MinGW-w64
teams.