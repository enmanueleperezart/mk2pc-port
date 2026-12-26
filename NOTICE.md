# Third-party notices and credits

## MAME
`src/tms34010_core.cpp`, `src/34010*.hxx`, `src/fld.inc`, `src/tbl.inc`, `src/ops.inc`, `src/class_decl.inc`, `src/tms34010_regs.h`: derived from the TMS34010
core of MAME (Alex Pasadyn, Zsolt Vasvari, Aaron Giles), **BSD-3-Clause**. The MAME framework was removed and a minimal bus / IRQ / I/O layer added.
`src/blitter.cpp` and parts of `src/tunit.cpp` (memory map, DMA registers, graphics ROM order, protection): based on `midtunit_v.cpp`, `midtunit.cpp` and
`midtunit_m.cpp` of MAME (BSD-3-Clause, same authors). Full licence: `third_party/mame/LICENSE`.
`src/adsp2105_core.cpp`, `src/adsp_*.inc`, `src/adsp2105.h` and `src/dcs.cpp` follow MAME's `adsp2100` core and `dcs.cpp` (BSD-3-Clause, Aaron Giles).

## TriUnit Recomp — thanks
Thanks to the authors of **TriUnit Recomp** (<https://github.com/macielrecomp/triunit-recomp>, BSD-3-Clause), whose public work on these same arcade boards
was a reference for this project. No code of TriUnit Recomp is included in this repository.

## SDL2
The front-end uses SDL2 (zlib licence), linked dynamically; the macOS and Windows packages include the SDL2 library.

## Command list
The move lists (`src/cmdlist.h`) were typed from public fan sources, not from the game: **MKKomplete** (<https://icemantraveler.github.io/mkksg>)
and the **MKII FAQ** rev. 16. Credit to their authors.

## What is NOT in this project
No ROMs and nothing derived from them. The menu fonts, title loop, Color Edit data and icon are generated from the player's own ROM at run time
(`src/romfont.cpp` only holds the *addresses* of the glyphs inside the graphics ROM; `src/romdata.cpp` runs the game headless to capture the rest).
See `DISCLAIMER.md`.
