#!/bin/sh
# Build CapSim for modern 64-bit Windows (Vista and later).
# Output: build/CapSim-x64.exe
set -e
cd "$(dirname "$0")"
exec ./compile_windows.sh x64