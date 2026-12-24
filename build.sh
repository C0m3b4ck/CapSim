#!/bin/sh
# Build CapSim for Linux against the system FLTK (1.3+).
# Output: build/capsim
set -e
cd "$(dirname "$0")"
mkdir -p build
g++ -std=c++17 -O2 -Wall -Wextra \
	$(fltk-config --cxxflags) -Isrc -I. \
	src/main.cpp src/sim.cpp src/scale.cpp src/canvas.cpp capsim_ui.cxx \
	-o build/capsim \
	$(fltk-config --ldflags)
echo "built build/capsim"