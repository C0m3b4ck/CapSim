#!/bin/sh
# Build CapSim against the system FLTK (1.3+).
set -e
cd "$(dirname "$0")"
mkdir -p build
g++ -std=c++17 -O2 -Wall -Wextra \
	$(fltk-config --cxxflags) \
	src/main.cpp src/sim.cpp src/scale.cpp src/canvas.cpp \
	-o build/capsim \
	$(fltk-config --ldflags)
echo "built build/capsim"