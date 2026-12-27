# MK2 PC

PC / Mac / Linux front-end (SDL2) with an emulation core of the **Midway T-Unit** arcade board (TMS34010 + DCS sound), for use with **your own** ROM of the game
*Mortal Kombat II* (arcade, T-Unit L3.1 = `mk2` in MAME). Independent fan project, see [DISCLAIMER.md](DISCLAIMER.md).

*(Español más abajo.)*

## ROMs — please read
**The ROMs are not included and are not provided.** You need the files of `mk2.zip` (Mortal Kombat II, T-Unit **L3.1**):

```
ug12.l31  uj12.l31                                          (program)
ug14-vid ug16-vid ug17-vid ug19-vid ug20-vid ug22-vid       (graphics)
uj14-vid uj16-vid uj17-vid uj19-vid uj20-vid uj22-vid
su2.l1 su3.l1 su4.l1 su5.l1 su6.l1 su7.l1                   (sound; without them the game runs silent)
```

The game identifies itself as **REVISION 3.1**; other versions do not work. Files with other names (some MAME versions rename them) are recognised by their contents.

**`mk2.zip` itself does not work: unzip it** and put the files that were *inside* it in a folder:

| System | Where the program looks |
|---|---|
| macOS | `~/Library/Application Support/mk2pc/mk2pc/roms`, or any folder you choose when the app asks |
| Windows | `roms\` next to `mk2pc.exe`, `%APPDATA%\mk2pc\mk2pc\roms`, or the folder you choose |
| Linux | `roms/` next to `mk2pc`, `~/.local/share/mk2pc/mk2pc/roms`, or `./mk2pc /path/to/folder` |

### First start (about 30 seconds, once)
Nothing of the game ships with this program. On the first start it builds, from your ROM, and stores in your user folder: a settings memory (CMOS) written by the
game itself, the animated **title screen** behind the main menu, the **Color Edit data**, the **stage pictures** of SELECT STAGE and the **window / Dock icon**
(a character portrait). The **menu fonts** are read from the game's graphics ROM every time it starts. A "PREPARING DATA FROM YOUR ROM" screen shows the progress.

## Download
Packages for Windows, macOS (10.15 or later, Intel; also runs on Apple Silicon through Rosetta) and Linux are built by GitHub Actions: see the **Releases** page
(or the *Actions* tab → *Build* → artifacts). macOS/Windows builds are not signed: macOS → right click → Open; Windows → More info → Run anyway.

## Features
What changed in each version: [CHANGELOG.md](CHANGELOG.md).

- Main menu (START on the title screen): ARCADE, VERSUS, PRACTICE (infinite life and time), COLOR EDIT, OPTION.
- VERSUS with stage selection: the ten stages, Goro's Lair included, or RANDOM.
- Color Edit: your own colours for every fighter, kept in fades and fatalities.
- Technical menu (ESC, F1 or the Guide button; keyboard, controller or mouse): free play, shadows, keys, reset.
- Screenshots: F12 or Ctrl+S (Mac: Fn+F12 or Cmd+S). Options are saved automatically. PlayStation button symbols with PlayStation controllers.
- Pause (START in a fight) with the command list, sound test, options (difficulty, time limit, game speed, screen aspect and smoothing, buttons, audio...).
- Fixed crop of 12 px on each side (the arcade never drew the edges of some scenes); the strips the game leaves empty at the top (continue) and bottom (character select) are completed from their own picture.
- Character ranking, keyboard and game controller support, controller vibration, free play, shadows at any opacity, hidden transition glitches.
- The command lists are in `src/cmdlist.h` (sources in [NOTICE.md](NOTICE.md)). Details: [docs/PC.md](docs/PC.md).

## Build
Everything is built by GitHub Actions (`.github/workflows/build.yml`). To build by hand you need CMake, a C++17 compiler and SDL2:

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --target mk2pc -j4
tools/make_mac_app.sh        # macOS:  builds/MK2 PC.app
tools/make_win.sh            # Windows (MSYS2 MINGW64): builds/MK2PC-win64.zip
tools/make_linux.sh          # Linux:  builds/MK2PC-linux-x86_64.tar.gz
```
More: [docs/MAC.md](docs/MAC.md), [docs/WINDOWS.md](docs/WINDOWS.md), [docs/PC.md](docs/PC.md).

## Credits and licence
BSD-3-Clause ([LICENSE](LICENSE)). Built on the TMS34010 / T-Unit / DCS work of **MAME** (BSD-3-Clause). Thanks to **TriUnit Recomp**. Details in [NOTICE.md](NOTICE.md).

---

## Español
Interfaz para PC / Mac / Linux (SDL2) con un núcleo que emula la placa arcade **Midway T-Unit**, para usar con **tu propia** ROM de *Mortal Kombat II*
(arcade, T-Unit L3.1 = `mk2` en MAME). Proyecto independiente de aficionados.

**Las ROM no se incluyen.** Necesitas los archivos de `mk2.zip` (L3.1, lista arriba). **El zip no sirve tal cual: descomprímelo** y pon los archivos
internos en la carpeta de ROMs (tabla de arriba), o elige esa carpeta cuando la app la pida.

La primera vez tarda unos 30 segundos: el programa crea, a partir de tu ROM, la pantalla de título animada, los datos de Color Edit, las imágenes
de los escenarios (VERSUS deja elegir entre los diez, con Goro's Lair, o RANDOM) y el icono (un retrato de personaje, fijo en la app si la compilas en tu Mac con tus ROMs); las fuentes de los menús se leen de la ROM en cada arranque. Nada de eso viaja con el programa. Los paquetes se compilan en
GitHub (pestaña *Releases*). Los cambios de cada versión están en [CHANGELOG.md](CHANGELOG.md).
