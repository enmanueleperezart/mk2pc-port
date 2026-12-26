#!/bin/bash
# Builds the Windows package (folder + zip) from this source tree. Run it inside an MSYS2 "MINGW64" terminal:
#   pacman -S --needed mingw-w64-x86_64-gcc mingw-w64-x86_64-cmake mingw-w64-x86_64-ninja mingw-w64-x86_64-SDL2 zip
#   tools/make_win.sh
# Result: builds/MK2PC-win64/ (mk2pc.exe, SDL2.dll, fills/, mods/) and builds/MK2PC-win64.zip
set -e
cd "$(dirname "$0")/.."
ROOT=$PWD
OUT="$ROOT/builds/MK2PC-win64"
BUILD="$ROOT/build-win"

echo "== Compilando (Release) =="
rm -rf "$BUILD"
cmake -S . -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE=Release ${CMAKE_EXTRA_ARGS}
cmake --build "$BUILD" --target mk2pc
EXE="$BUILD/mk2pc.exe"
[ -f "$EXE" ] || { echo "No se genero mk2pc.exe (falta SDL2? ejecuta esto en la terminal MSYS2 MINGW64)"; exit 1; }

echo "== Creando carpeta =="
rm -rf "$OUT"; mkdir -p "$OUT/roms"
cp "$EXE" "$OUT/mk2pc.exe"
cp -R fills "$OUT/fills"
mkdir -p "$OUT/mods" && cp -R mods/. "$OUT/mods/" 2>/dev/null || true

echo "== Copiando DLL necesarias =="
# every DLL the .exe needs that is not part of Windows itself (SDL2.dll, and anything MSYS2 added)
for dll in $(ldd "$EXE" | awk '/=> \/(mingw64|ucrt64|clang64)/ {print $3}'); do
  echo "  $(basename "$dll")"; cp "$dll" "$OUT/"
done

cat > "$OUT/README.txt" <<'TXT'
MK2 PC (arcade emulation core + PC front-end) - Windows

THE ROMs ARE NOT INCLUDED. You need your own copy of mk2.zip (Mortal Kombat II, T-Unit L3.1, "mk2" in MAME).
mk2.zip itself does NOT work: UNZIP it and put the files that were inside (ug12.l31, uj12.l31, ug14-vid ... uj22-vid, su2.l1 ... su7.l1) in the "roms"
folder next to mk2pc.exe, or in %APPDATA%\mk2pc\mk2pc\roms, or choose that folder when the program asks.

1. Open mk2pc.exe. If Windows says "Windows protected your PC": More info > Run anyway (the program is not code-signed).
2. The first start takes about 30 seconds: it makes the title screen, the fighter palettes and the icon from YOUR ROM (once).
3. Your data (options, colours, ranking, scores) is in %APPDATA%\mk2pc\mk2pc  (delete that folder to reset everything).
TXT

echo "== Comprimiendo =="
rm -f "$ROOT/builds/MK2PC-win64.zip"
( cd "$ROOT/builds" && zip -qr MK2PC-win64.zip MK2PC-win64 )
echo
echo "Listo: $OUT"
echo "       $ROOT/builds/MK2PC-win64.zip"
