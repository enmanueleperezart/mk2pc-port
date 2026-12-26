#!/bin/bash
# Builds the Linux package (tar.gz with the binary, fills/ and a README). Needs: g++, cmake, libsdl2-dev.
#   tools/make_linux.sh   ->  builds/MK2PC-linux-x86_64.tar.gz     (the player needs the SDL2 runtime: apt install libsdl2-2.0-0)
set -e
cd "$(dirname "$0")/.."
ROOT=$PWD; BUILD="$ROOT/build-linux"; OUT="$ROOT/builds/MK2PC-linux"
rm -rf "$BUILD" "$OUT"; mkdir -p "$OUT/roms" "$OUT/mods"
cmake -S . -B "$BUILD" -DCMAKE_BUILD_TYPE=Release
cmake --build "$BUILD" --target mk2pc -j "$(nproc)"
cp "$BUILD/mk2pc" "$OUT/mk2pc"; strip "$OUT/mk2pc" 2>/dev/null || true
cp -R fills "$OUT/fills"; cp -R mods/. "$OUT/mods/" 2>/dev/null || true
cat > "$OUT/README.txt" <<'TXT'
MK2 PC (arcade emulation core + PC front-end) - Linux

THE ROMs ARE NOT INCLUDED. You need your own copy of mk2.zip (Mortal Kombat II, T-Unit L3.1, "mk2" in MAME).
mk2.zip itself does NOT work: UNZIP it and put the files that were inside (ug12.l31, uj12.l31, ug14-vid ... uj22-vid, su2.l1 ... su7.l1) in the "roms"
folder next to mk2pc, or in ~/.local/share/mk2pc/mk2pc/roms, or run:  ./mk2pc /path/to/the/folder

Needs the SDL2 runtime (Debian/Ubuntu: sudo apt install libsdl2-2.0-0).
The first start takes about 30 seconds: it makes the title screen, the fighter palettes and the icon from YOUR ROM (once).
TXT
( cd "$ROOT/builds" && tar czf MK2PC-linux-x86_64.tar.gz MK2PC-linux )
echo "Done: $ROOT/builds/MK2PC-linux-x86_64.tar.gz"
