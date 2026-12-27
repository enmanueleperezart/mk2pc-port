#!/bin/bash
# Builds "MK2 PC.app" (self-contained macOS bundle) from this source tree.
#   tools/make_mac_app.sh            -> builds/MK2 PC.app
#   tools/make_mac_app.sh --dmg      -> also builds/MK2PC.dmg
# Needs: cmake, a C++17 compiler (Xcode command line tools) and SDL2 (framework or dylib; it is copied into the app).
set -e
cd "$(dirname "$0")/.."
ROOT=$PWD
APP_NAME="MK2 PC"
APP="$ROOT/builds/$APP_NAME.app"
BUILD="$ROOT/build-app"

# ---- ROMs: what is needed and what this computer has ----
PREFS="$HOME/Library/Application Support/mk2pc/mk2pc"
cat <<'TXT'

============================================================
 MK2 PC necesita TU ROM arcade de Mortal Kombat II
 Version:  L3.1   (placa T-Unit; en MAME es "mk2")
 El propio juego la identifica como REVISION 3.1
============================================================
 Las ROMs no vienen incluidas y otras versiones no sirven.
 mk2.zip NO sirve tal cual: DESCOMPRIMELO. Estos 20 archivos son los que van:

   Programa   ug12.l31  uj12.l31
   Graficos   ug14-vid  ug16-vid  ug17-vid  ug19-vid  ug20-vid  ug22-vid
              uj14-vid  uj16-vid  uj17-vid  uj19-vid  uj20-vid  uj22-vid
   Sonido     su2.l1  su3.l1  su4.l1  su5.l1  su6.l1  su7.l1

 Carpeta donde ponerlos:
   ~/Library/Application Support/mk2pc/mk2pc/roms
 (o donde quieras: la app te pregunta la carpeta al abrirse)

TXT
rm -rf "$BUILD" "$ROOT/builds"; mkdir -p "$BUILD" "$ROOT/builds"
CHECK="$BUILD/romcheck"; "${CXX:-c++}" -std=c++17 -O2 tools/romcheck.cpp -o "$CHECK" -w || { echo "No pude compilar. Faltan las herramientas de Xcode?  Ejecuta:  xcode-select --install"; exit 1; }
INIROMS=$(sed -n 's/^romdir=//p' "$PREFS/mk2pc.ini" 2>/dev/null | head -1)
ROMDIR=; SOME=
for R in "$MK2_ROMS" "$INIROMS" "$PREFS/roms" "$HOME/mk2roms" "$ROOT/roms"; do
  [ -n "$R" ] && [ -d "$R" ] || continue
  if "$CHECK" "$R" >/dev/null; then ROMDIR="$R"; break; fi
  if [ -z "$SOME" ] && "$CHECK" "$R" | grep -qv FALTA; then SOME="$R"; fi
done
if [ -n "$ROMDIR" ]; then echo "== Tus ROMs: completas y de la version correcta =="; echo "   $ROMDIR"
elif [ -n "$SOME" ]; then echo "== Tus ROMs: algo no cuadra en $SOME =="; "$CHECK" "$SOME" | grep -v '\[OK\]' || true
else echo "== Tus ROMs: no las encuentro en este equipo =="; fi
[ -n "$ROMDIR" ] || echo "   Compilo igualmente: la app saldra con el icono generico y te pedira las ROMs al abrirla."
echo

command -v cmake >/dev/null || { echo "Falta cmake (https://cmake.org/download)"; exit 1; }
echo "== Compilando desde cero (Release) =="
cmake -S . -B "$BUILD" -DCMAKE_BUILD_TYPE=Release ${CMAKE_EXTRA_ARGS}
cmake --build "$BUILD" --target mk2pc mkicon -j "$(sysctl -n hw.ncpu 2>/dev/null || echo 2)"
BIN="$BUILD/mk2pc"
[ -x "$BIN" ] || { echo "No se genero mk2pc (falta SDL2?)"; exit 1; }

echo "== Creando bundle =="
rm -rf "$APP"
mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources" "$APP/Contents/Frameworks"
cp "$BIN" "$APP/Contents/MacOS/mk2pc"
cp -R fills "$APP/Contents/Resources/fills"
mkdir -p "$APP/Contents/Resources/mods" && cp -R mods/. "$APP/Contents/Resources/mods/" 2>/dev/null || true
cp assets/icons/mk2_generic.icns "$APP/Contents/Resources/AppIcon.icns"

# Icon: when this computer has the player's ROMs, the app built here gets a portrait taken from them as its permanent icon (Finder, Dock, Launchpad).
# Without ROMs (GitHub Actions) it keeps the generic one. An app with the ROM icon is for private use: do not publish it.
ICON_OK=
if [ -z "$MK2_GENERIC_ICON" ] && [ -n "$ROMDIR" ] && "$BUILD/mkicon" "$ROMDIR" "$BUILD/rom.icns" 2>/dev/null; then
  cp "$BUILD/rom.icns" "$APP/Contents/Resources/AppIcon.icns"; ICON_OK=1; echo "Icono: hecho desde tu ROM (app para uso personal: no la publiques)"
fi
[ -n "$ICON_OK" ] || echo "Icono: generico"

cat > "$APP/Contents/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
  <key>CFBundleName</key><string>$APP_NAME</string>
  <key>CFBundleDisplayName</key><string>$APP_NAME</string>
  <key>CFBundleIdentifier</key><string>com.mk2pc.app</string>
  <key>CFBundleExecutable</key><string>mk2pc</string>
  <key>CFBundleIconFile</key><string>AppIcon</string>
  <key>CFBundlePackageType</key><string>APPL</string>
  <key>CFBundleVersion</key><string>1.1.1</string>
  <key>CFBundleShortVersionString</key><string>1.1.1</string>
  <key>LSMinimumSystemVersion</key><string>10.15</string>
  <key>LSApplicationCategoryType</key><string>public.app-category.games</string>
  <key>NSHighResolutionCapable</key><true/>
  <key>NSSupportsAutomaticGraphicsSwitching</key><true/>
</dict></plist>
PLIST

echo "== Incluyendo SDL2 =="
EXE="$APP/Contents/MacOS/mk2pc"
SDLREF=$(otool -L "$EXE" | awk '/SDL2/ {print $1; exit}')
if [ -z "$SDLREF" ]; then
  echo "SDL2 enlazado estaticamente: nada que copiar."
else
  echo "Referencia a SDL2: $SDLREF"
  case "$SDLREF" in
    *.framework*)
      # e.g. @rpath/SDL2.framework/Versions/A/SDL2  or /Library/Frameworks/SDL2.framework/Versions/A/SDL2
      FWNAME=$(echo "$SDLREF" | sed -E 's#.*/([^/]+\.framework)/.*#\1#')
      FWSRC=""
      if [[ "$SDLREF" == /* ]]; then FWSRC="${SDLREF%%.framework/*}.framework"; fi
      if [ -z "$FWSRC" ] || [ ! -d "$FWSRC" ]; then
        for d in "$HOME/Library/Frameworks" /Library/Frameworks /opt/homebrew/Frameworks /usr/local/Frameworks "$ROOT"/.. "$ROOT"/../Frameworks; do
          [ -d "$d/$FWNAME" ] && FWSRC="$d/$FWNAME" && break
        done
      fi
      [ -d "$FWSRC" ] || { echo "No encuentro $FWNAME. Pasa su carpeta: SDL2_FRAMEWORK=/ruta/$FWNAME $0"; [ -n "$SDL2_FRAMEWORK" ] && FWSRC="$SDL2_FRAMEWORK" || exit 1; }
      cp -R "$FWSRC" "$APP/Contents/Frameworks/"
      rm -rf "$APP/Contents/Frameworks/$FWNAME/Headers" "$APP/Contents/Frameworks/$FWNAME/Versions/A/Headers" 2>/dev/null || true
      install_name_tool -change "$SDLREF" "@executable_path/../Frameworks/$FWNAME/Versions/A/SDL2" "$EXE"
      # drop leftover rpaths that point to the build machine
      for rp in $(otool -l "$EXE" | awk '/LC_RPATH/{f=1} f&&/path /{print $2; f=0}'); do install_name_tool -delete_rpath "$rp" "$EXE" 2>/dev/null || true; done
      ;;
    *)
      LIB="$SDLREF"
      if [[ "$LIB" == @rpath/* ]]; then
        base=$(basename "$LIB"); LIB=""
        for rp in $(otool -l "$EXE" | awk '/LC_RPATH/{f=1} f&&/path /{print $2; f=0}') /opt/homebrew/lib /usr/local/lib; do
          [ -f "$rp/$base" ] && LIB="$rp/$base" && break
        done
      fi
      [ -f "$LIB" ] || { echo "No encuentro la biblioteca SDL2 ($SDLREF)"; exit 1; }
      DST="$APP/Contents/Frameworks/$(basename "$LIB")"
      cp -L "$LIB" "$DST"; chmod u+w "$DST"
      install_name_tool -id "@executable_path/../Frameworks/$(basename "$LIB")" "$DST"
      install_name_tool -change "$SDLREF" "@executable_path/../Frameworks/$(basename "$LIB")" "$EXE"
      ;;
  esac
fi
rmdir "$APP/Contents/Frameworks" 2>/dev/null || true

touch "$APP"   # Finder: reload the icon
echo "== Firmando (ad-hoc) =="
xattr -cr "$APP" 2>/dev/null || true
codesign --force --deep --sign - "$APP"
codesign --verify --deep "$APP" && echo "firma OK"

if [ "$1" = "--dmg" ]; then
  echo "== Creando DMG =="
  rm -f "$ROOT/builds/MK2PC.dmg"
  hdiutil create -volname "$APP_NAME" -srcfolder "$APP" -ov -format UDZO "$ROOT/builds/MK2PC.dmg"
fi
rm -rf "$BUILD"   # only the finished app is left
echo
echo "Listo: $APP"
echo "Primera vez: clic derecho > Abrir (la app no lleva firma de desarrollador)."
