#!/bin/sh
# Build CapSim for 32-bit Windows 2000 and later (_WIN32_WINNT=0x0500).
# Output: build/CapSim-x86.exe
set -e
cd "$(dirname "$0")"
exec ./compile_windows.sh x86-legacy