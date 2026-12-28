# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

SDL2/OpenGL port of the DOS game *Commander Keen in Keen Dreams*. GPLv2+ C (`gnu99`).

## Build and run

Needs SDL2, OpenGL and GLEW (macOS: `brew install cmake sdl2 glew`). Supported platforms are Linux and macOS, including arm64.

```sh
make                            # configures and builds in build/
make clean; make debug; make    # debug build
```

The top-level `Makefile` only wraps CMake. Never run `cmake .` at the top level: an in-source build overwrites it.

There are no tests and no linter. An AddressSanitizer build is a useful substitute: pass `-DCMAKE_C_FLAGS="-fsanitize=address,undefined"`. Reports of misaligned access are expected, as the engine uses packed structs and casts data files directly; anything else is a real problem.

By default the build runs `kdconvert` on the DOS shareware v1.13 files in `keendr13/` and links the result into `KDreams`, which then runs from any directory and ignores external data files. Alternatives (remembered in the CMake cache):

- `-DKDREAMS_DATA_DIR=<dir>`: embed files in the Steam format from `<dir>` instead.
- `-DKDREAMS_EMBED=OFF`: load the files from the current directory at run time (`kdconvert` produces them).

`tools/kdconvert.c` unpacks the headers embedded in the DOS EXE and renders the sounds, so the game itself only knows the Steam formats. The converted data has no CGA files and no credits screens; the game treats both as optional.

Always open data files with `CA_OpenDataFile()`, which handles both embedded and external data and returns an ordinary file descriptor (for embedded data, by way of an unlinked temporary file). The embedding is in `cmake/EmbedData.cmake`.

Useful arguments: `/WINDOWED`, `/NOASPECT`, `/NOGLCARD` (no-shader GL fallback). The `/?` text is out of date; the real options are the `ParmStrings` arrays in `id_vw.c`, `id_in.c` and `id_rf.c`. `/TEDLEVEL` in `id_us.c` has no effect, because `US_TextScreen()` is never called. To reach a level directly, use the debug keys in `DebugKeys()` in `kd_main.c`: hold F10 and press W to warp, G for god mode, I for items.

## Architecture

Three layers, distinguished by filename prefix:

- **`id_*`**: the id Software engine, split into managers whose public functions share a prefix: `MM_` memory, `CA_` asset caching, `VW_` video, `RF_` scrolling refresh and sprites, `IN_` input, `SD_` sound, `US_` UI/menus/config/high scores. `XXL_` prefixes (`RFL_`, `USL_`, ...) are internal to a manager. `*_a.c` / `*_ae.c` files are C replacements for the original assembly.
- **`kd_*`**: the game itself.
- **`soft.c`, `gelib.c`, `jam_io.c`, `lzhuf.c`**: Softdisk library code, used to load the LBM title/credits screens from `KDREAMS.CMP`.

`id_heads.h` pulls in all the managers and defines away DOS keywords (`far`, `huge`, `_seg`); `kd_def.h` adds the game types.

### Control flow

`main` → `InitGame` (starts the managers) → `DemoLoop` (title screens and control panel, `kd_demo.c`) → `GameLoop` (one iteration per level) → `PlayLoop` (one iteration per frame), the last two in `kd_play.c`.

Each `PlayLoop` frame runs: `StateMachine` for active objects → pairwise collision → `ScrollScreen` → `react` callbacks → `RF_Refresh`. `RF_Refresh` also computes `tics`, the elapsed time that drives the next frame's movement.

### Actors

Actors are `objtype` structs in a linked list headed by `player`, with `scoreobj` (the on-screen score box) as another entry. Behaviour is a graph of static `statetype` tables, each holding shapes, duration, movement and three callbacks: `think` (per state step), `contact` (collision) and `react` (drawing, usually placing the sprite). Keen, his projectiles and the score box are in `kd_keen.c`; enemies and bonuses are in `kd_act1.c` and `kd_act2.c`.

Maps have three planes: background tiles, foreground tiles, info. `ScanInfoPlane`/`HandleInfo` in `kd_play.c` turn info-plane values into `Spawn*` calls and mark the sprite lumps each level needs. Adding an actor therefore touches the `classtype` enum, `HandleInfo`, the lump tables, and the save-game mapping below.

Coordinates come in several units: global (1/16 pixel, used by actors), pixels, and tiles (16 pixels). Convert with `G_P_SHIFT`, `G_T_SHIFT`, etc.

### Memory and assets

Graphics are referenced by chunk number (constants in `graphkdr.h`; sounds in `audiokdr.h`) through `grsegs[]`. Chunks must be marked with `CA_MarkGrChunk` and loaded with `CA_CacheMarks` before being drawn. The cache has levels (`CA_UpLevel`/`CA_DownLevel`), so menus can load graphics without losing the current level's marks.

`MM_GetPtr` identifies a block by the address of the caller's pointer variable and may free unlocked purgeable blocks. Pass the original variable, and do not free these blocks with `free()`.

### Video

The game draws into an emulated video memory, `vw_videomem`: linear, one byte per pixel, `linewidth` bytes per row. Offsets (`bufferofs`, `displayofs`, `masterofs`) address pages in it as on EGA hardware. The refresh manager keeps two display pages plus a master page of clean tiles and redraws only the blocks flagged in the `update` arrays.

The buffer is mapped twice back to back (`VW_MMAP_RINGBUFFER`) so scrolling can run off the end and wrap without checks. Its size must be a multiple of the page size (16 KB on Apple Silicon). Asset data is still planar EGA; `id_vw_conv.c` converts it. `id_vw_gl.c` uploads the visible page as a texture and presents it, using legacy OpenGL 2.1 (the newest version macOS offers with the fixed-function pipeline). Code that draws outside the normal refresh must call `VW_GL_UpdateGLBuffer()` and `VW_GL_Present()` itself.

`GRMODE` is always `EGAGR`; the `CGAGR` branches are dead code. The user-selectable CGA mode is the runtime flag `fakecga`, which loads the `.CGA` data files (EGA format with CGA colours).

### Sound

Sound effects are 16-bit PCM in a custom DPCM format, decoded in the SDL audio callback in `id_sd.c`. "PC speaker" and "AdLib" modes just select different recorded sets. Music functions are stubs. The game clock, `TimeCount`, also lives in this manager and is derived from `SDL_GetTicks`. The `sounds/` directory is the standalone tool that packs the sound files; CMake does not build it, but `kdconvert` shares its `jhuff.c`.

### Saves and binary layouts

- Saves and `KDREAMS.CFG` go to `SDL_GetPrefPath("Commander Keen", "Keen Dreams")`, not the game directory.
- Objects are saved field by field in `kd_compat.c`, with pointers converted to 16-bit values. **Any new `statetype` must be added to both `StateToInt` and `IntToState`**, otherwise it is saved as 0 and loaded as NULL.
- `gamestate` and the config fields are written as raw structs, so changing their types or order breaks existing files.
- Structs matching data-file layouts use the `PACKED` macros from `win_utils.h` and fixed-width integers. Do not replace these with `int`.

### Stats and achievements

`kd_stat.c` holds the game-side logic (validity after cheating or loading, per-map scores) and calls a backend. Only the null backend, `kd_stat_null.c`, is included; the Steam one (`kd_stat_steam.cpp`) was not released.
