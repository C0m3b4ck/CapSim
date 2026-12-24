# CapSim

CapSim simulates how a capacitor dies from overvoltage. Enter a value (there is
a beginner mode), then watch the breakdown play out on the animation page with
an event log and back/forward scrubbing. The window resizes by scaling a
snapshot of its design-time layout — the same policy used by
[CarCalc](https://github.com/C0m3b4ck/CarCalc).

## Building

### Linux

Builds against the system FLTK (1.3 or later) via `fltk-config`:

```sh
./build.sh
```

Output: `build/capsim`.

### Windows

`compile_windows.sh` cross-compiles from Linux with mingw-w64 against the
vendored FLTK (below) and emits a fully static `.exe` — no DLL dependencies
beyond the OS:

```sh
./compile_windows.sh [target]
```

| Target | Output | Runs on |
|---|---|---|
| `x64` (default) | `build/CapSim-x64.exe` | Windows Vista and later, 64-bit |
| `x64-legacy` | `build/CapSim-x64-legacy.exe` | Windows XP / Server 2003 era, 64-bit |
| `x86-legacy` | `build/CapSim-x86.exe` | Windows 2000 and later, 32-bit |

One-shot wrappers are provided for each target: `build_windows_x64.sh`,
`build_windows_x64_legacy.sh`, `build_windows_x86_legacy.sh`.

Cross-build requirements: the `x86_64-w64-mingw32-` and `i686-w64-mingw32-`
gcc/g++ toolchains, and `cmake`.

The legacy targets are built to genuinely *load* on their target OSes. A shim
generated inside `compile_windows.sh` supplies Win2000/XP-safe behavior and
overrides the import-table slots for APIs that are too new or absent there —
`GetThreadId`, the Vista condition-variable / SRWlock family, and the wide-char
CRT file/environment entry points — so none of them end up in the final import
table. Compatibility is established by auditing the PE import table, not by
running the binary.

## Vendored FLTK

FLTK 1.3.11 source is vendored at `external_libraries/fltk-1.3.11/` so the
Windows builds are self-contained and reproducible (the vendoring convention
CarCalc uses). Each `(triple, winnt)` pair is cross-compiled once into
`.win-deps/` and reused on later runs. Linux builds use the system FLTK
instead.

## UI scaling

On resize, CapSim multiplies every position, size, and font by one shared
factor derived from the window size, so nothing outgrows anything else. Set
`CAPSIM_UI_SCALE` to force a specific factor instead:

```sh
CAPSIM_UI_SCALE=1.5 ./build/capsim
```

## Credit

The UI scaling policy and the legacy-Windows build layout are ported from
[CarCalc](https://github.com/C0m3b4ck/CarCalc).

## License

Apache License 2.0 — see [LICENSE](LICENSE).