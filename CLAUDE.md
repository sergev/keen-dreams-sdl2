# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

SDL2/OpenGL port (the Steam release, pre-Nightdive) of the DOS game *Commander Keen in Keen Dreams*. GPLv2+ C (`gnu99`).

## Build and run

Needs SDL2, OpenGL and GLEW. The target platform is x86 Linux.

```sh
mkdir build && cd build
cmake -DCMAKE_POLICY_VERSION_MINIMUM=3.5 ..   # flag is required with CMake >= 4
make
```

There are no tests and no linter.

The game must be run from a directory containing the Steam version's data files (`KDREAMS.EGA`, `KDREAMS.MAP`, `EGAHEAD.KDR`, ...; full list in README.md). They are opened by relative path, are not in this repository, and differ from the DOS versions' files. Without them only `./KDreams /VER` and `./KDreams /?` work.

Useful arguments: `/WINDOWED`, `/NOASPECT`, `/NOGLCARD` (no-shader GL fallback), `/TEDLEVEL <n>` (start directly in level n). The `/?` text is out of date; the real options are the `ParmStrings` arrays in `id_vw.c`, `id_in.c`, `id_rf.c` and `id_us.c`. In-game debug keys (god mode, items, warp, sprite viewer) are in `DebugKeys()` in `kd_main.c`.

### Known build obstacles

- Many functions are called without a prototype (e.g. `WriteU16`, `STAT_*`, `VW_GL_SetFullscreen`). Compilers that treat implicit declarations as errors (recent Clang, GCC 14+) reject this.
- `IntToObj`/`IntToState` are among them and return pointers, so with an implicit `int` return they are truncated on 64-bit. Fix this by adding prototypes, not by silencing the diagnostic.
- macOS does not build: besides the above, `CMakeLists.txt` links `GL` rather than the framework, and `id_vw_ae.c` uses `<x86intrin.h>` and `/dev/shm`.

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

The buffer is mapped twice back to back (`VW_MMAP_RINGBUFFER`) so scrolling can run off the end and wrap without checks. Asset data is still planar EGA; `id_vw_conv.c` converts it. `id_vw_gl.c` uploads the visible page as a texture and presents it. Code that draws outside the normal refresh must call `VW_GL_UpdateGLBuffer()` and `VW_GL_Present()` itself.

`GRMODE` is always `EGAGR`; the `CGAGR` branches are dead code. The user-selectable CGA mode is the runtime flag `fakecga`, which loads the `.CGA` data files (EGA format with CGA colours).

### Sound

Sound effects are 16-bit PCM in a custom DPCM format, decoded in the SDL audio callback in `id_sd.c`. "PC speaker" and "AdLib" modes just select different recorded sets. Music functions are stubs. The game clock, `TimeCount`, also lives in this manager and is derived from `SDL_GetTicks`. The `sounds/` directory is the standalone tool that packs the sound files; CMake does not build it.

### Saves and binary layouts

- Saves and `KDREAMS.CFG` go to `SDL_GetPrefPath("Commander Keen", "Keen Dreams")`, not the game directory.
- Objects are saved field by field in `kd_compat.c`, with pointers converted to 16-bit values. **Any new `statetype` must be added to both `StateToInt` and `IntToState`**, otherwise it is saved as 0 and loaded as NULL.
- `gamestate` and the config fields are written as raw structs, so changing their types or order breaks existing files.
- Structs matching data-file layouts use the `PACKED` macros from `win_utils.h` and fixed-width integers. Do not replace these with `int`.

### Stats and achievements

`kd_stat.c` holds the game-side logic (validity after cheating or loading, per-map scores) and calls a backend. Only the null backend, `kd_stat_null.c`, is included; the Steam one (`kd_stat_steam.cpp`) was not released.
