# MK2 en macOS: app `.app`

## Crear la app
```
git clone https://github.com/<user>/mk2pc.git ~/mk2pc; cd ~/mk2pc
chmod +x tools/make_mac_app.sh
tools/make_mac_app.sh          # genera builds/MK2 PC.app
tools/make_mac_app.sh --dmg    # ademas builds/MK2PC.dmg
```
Necesita cmake, las herramientas de linea de comandos de Xcode y SDL2 (framework o dylib; el script lo detecta con `otool -L` y lo copia dentro de la app, asi la app no depende de nada instalado). Si SDL2 es un framework fuera de las rutas habituales: `SDL2_FRAMEWORK=/ruta/SDL2.framework tools/make_mac_app.sh`.

Contenido: `Contents/MacOS/mk2pc`, `Contents/Frameworks/SDL2`, `Contents/Resources/{AppIcon.icns, fills/, mods/}`. La firma es ad-hoc: la primera vez, clic derecho > Abrir.

## ROMs
Las ROMs no van dentro de la app y `mk2.zip` hay que DESCOMPRIMIRLO (valen los archivos de dentro). Al abrirla se buscan, en este orden: argumento, carpeta guardada, `~/Library/Application Support/mk2pc/mk2pc/roms`, `roms/` junto al programa. Si no estan, aparece un selector de carpeta (la de los archivos internos de `mk2.zip`, descomprimido) y la eleccion se guarda en `mk2pc.ini`.

## Datos del usuario
`~/Library/Application Support/mk2pc/mk2pc/`: `mk2pc.ini` (opciones, mapa de botones, colores), `cmos.bin` (puntuaciones/ajustes del arcade), `screenshots/`, y los datos creados desde tu ROM la primera vez (`title_loop.bin`, `fighter_colors.bin`, `gen_cmos.bin`, `fills/`). Se puede borrar para reiniciar.

## Windows
Ver `docs/WINDOWS.md`.
