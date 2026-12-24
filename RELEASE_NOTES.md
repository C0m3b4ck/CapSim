## CapSim v0.1.0 (beta)

First public beta of **CapSim** — a simulator for how a capacitor dies from
overvoltage. Enter a value (a beginner mode is included), then watch the
breakdown play out on the animation page with an event log and back/forward
scrubbing.

> **Beta release.** This is an early build — expect rough edges. Please report
> problems on the [issue tracker](https://github.com/C0m3b4ck/CapSim/issues).

### Downloads

| File | Runs on |
|---|---|
| `capsim` | Linux, x86-64 |
| `CapSim-x64.exe` | Windows Vista and later, 64-bit |
| `CapSim-x64-legacy.exe` | Windows XP / Server 2003 era, 64-bit |
| `CapSim-x86.exe` | Windows 2000 and later, 32-bit |

The Windows binaries are fully static — no DLL dependencies beyond the OS. The
two *legacy* builds are compiled to genuinely load on old Windows: a shim keeps
post-2000 APIs (`GetThreadId`, the Vista condition-variable / SRWlock family,
and the wide-char CRT entry points) out of the import table, verified by
auditing the PE import table rather than by running the binary.

On Linux, mark the binary executable before first run:

```sh
chmod +x capsim
./capsim
```

### UI scaling

The window resizes by scaling a snapshot of its design-time layout, so nothing
outgrows anything else. To force a specific scale factor instead, set
`CAPSIM_UI_SCALE`:

```sh
CAPSIM_UI_SCALE=1.5 ./capsim
```

### Source

This release is tagged [`v0.1.0-beta`](https://github.com/C0m3b4ck/CapSim/tree/v0.1.0-beta).
Build instructions for all four targets are in
[README.md](https://github.com/C0m3b4ck/CapSim/blob/v0.1.0-beta/README.md).

CapSim's UI-scaling policy and legacy-Windows build layout are ported from
[CarCalc](https://github.com/C0m3b4ck/CarCalc). Licensed under Apache-2.0.