# Headless builds (no SDL): the runner used to inspect the emulator core, and a syntax check of the core. The game itself is built with CMake (see README.md).
CXX ?= g++
CXXFLAGS ?= -std=c++17 -O2 -w -fno-strict-aliasing
SRC = src/tms34010_core.cpp src/blitter.cpp src/tunit.cpp src/gfxstore.cpp src/adsp2105_core.cpp src/dcs.cpp src/png.cpp src/mods.cpp src/fills.cpp src/menu.cpp src/romfont.cpp src/romdata.cpp
build/run: tools/run.cpp $(SRC)
	mkdir -p build && $(CXX) $(CXXFLAGS) -Isrc $^ -o $@
clean:
	rm -rf build
.PHONY: clean
