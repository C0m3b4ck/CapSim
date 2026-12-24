#!/bin/sh
# Build CapSim for 64-bit Windows XP / Server 2003 era (_WIN32_WINNT=0x0502).
# Output: build/CapSim-x64-legacy.exe
set -e
cd "$(dirname "$0")"
exec ./compile_windows.sh x64-legacy