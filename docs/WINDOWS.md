# MK2 en Windows

Estado: preparado pero SIN PROBAR en Windows (se escribio sin poder compilar para Windows). Si algo falla, el error de la compilacion o una captura bastan para corregirlo.

## Opcion A: GitHub (sin PC con Windows)
1. El repositorio ya trae `.github/workflows/build.yml` (Windows, macOS y Linux).
2. Pestana **Actions** > **Build** > **Run workflow** (tambien se ejecuta con cada push a `main`/`master`).
3. Al terminar, descarga el artefacto **MK2PC-win64** (un .zip con todo). Con una etiqueta `v*` se publica una Release.

## Opcion B: compilar en un PC con Windows (MSYS2)
1. Instala MSYS2 (msys2.org) y abre la terminal **MSYS2 MINGW64**.
2. `pacman -S --needed mingw-w64-x86_64-gcc mingw-w64-x86_64-cmake mingw-w64-x86_64-ninja mingw-w64-x86_64-SDL2 zip`
3. En la carpeta del proyecto: `tools/make_win.sh`
4. Resultado: `builds/MK2PC-win64/` y `builds/MK2PC-win64.zip`.

## Contenido de la carpeta
`mk2pc.exe` (sin ventana de consola, icono propio), `SDL2.dll`, `fills/`, `mods/`, `README.txt`. El runtime de GCC va enlazado dentro del .exe.

## ROMs y datos
- Las ROMs no van incluidas. La primera vez aparece un selector de carpeta (la de los archivos internos de `mk2.zip`, descomprimido; el zip solo no sirve); se recuerda y se ofrece copiarlas a `%APPDATA%\mk2pc\mk2pc\roms`.
- Busqueda de ROMs: argumento, carpeta guardada, `%APPDATA%\mk2pc\mk2pc\roms`, `roms\` junto al .exe.
- Datos del usuario en `%APPDATA%\mk2pc\mk2pc\`: `mk2pc.ini` (opciones, botones, colores, ranking), `cmos.bin`, `screenshots\`. Borrar la carpeta reinicia todo.

## Notas
- Windows SmartScreen: el .exe no esta firmado; "Mas informacion" > "Ejecutar de todas formas".
- El manifiesto (`pc/mk2pc.manifest`) activa UTF-8 como pagina de codigos para que rutas con acentos (usuarios como `C:\Users\Jose`) funcionen; requiere Windows 10 1903 o superior. En versiones anteriores las rutas con acentos pueden fallar.
- Con Visual Studio + vcpkg (`vcpkg install sdl2`) tambien deberia compilar con CMake (`cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=.../vcpkg.cmake`), pero la ruta probada en teoria es MSYS2/MinGW.
