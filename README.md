# Commander Keen in Keen Dreams

A port of the 1992 DOS game *Commander Keen in Keen Dreams* to modern Linux and macOS (Intel and ARM), using SDL2 and OpenGL.

The data files of the DOS shareware release v1.13 are included and get linked into the executable, so the result is a single self-contained program.

![Keen meets a carrot on Horseradish Hill](docs/screenshot.png)

# Building

You need a C compiler, CMake, [SDL 2](https://libsdl.org), OpenGL and [GLEW](https://glew.sourceforge.net/).

On macOS:

	brew install cmake sdl2 glew

On Debian or Ubuntu:

	sudo apt install build-essential cmake libsdl2-dev libglew-dev

Then:

	make
	./build/KDreams

To install the game to `/usr/local/bin`, use `make install`. For a debug build:

	make clean; make debug; make

# Playing

Default keys:

| Key | Action |
| --- | --- |
| Arrows, Home, End, PgUp, PgDn | Move in eight directions |
| Ctrl | Jump |
| Alt | Throw |
| Space | Status window |
| Pause | Pause |
| F1 | Help |
| F2 | Sound settings |
| F3 | Keyboard settings |
| F5 | New game |
| F6 | Load or save |
| F7 | Graphics settings |
| Esc | Control panel, to quit the game |

The movement, jump and throw keys can be changed in the control panel. Joysticks and game controllers are supported too.

The game starts in full screen. Command-line options:

| Option | Effect |
| --- | --- |
| `/WINDOWED` | Run in a window |
| `/NOASPECT` | Do not correct the aspect ratio |
| `/NOGLCARD` | Do not use shaders; try this if the picture is wrong |
| `/NOJOYS` | Ignore joysticks and game controllers |
| `/NOMOUSE` | Ignore the mouse |
| `/NORIGHTSTICK` | Ignore the right stick of a game controller |
| `/NODPAD` | Ignore the D-pad of a game controller |

Saved games, settings and high scores are kept in:

* macOS: `~/Library/Application Support/Commander Keen/Keen Dreams/`
* Linux: `~/.local/share/Commander Keen/Keen Dreams/`

# Game data

During the build, the `kdconvert` tool converts the DOS files from `keendr13/` to the format the game uses. It also extracts the data embedded in `KDREAMS.EXE`, and renders the PC speaker and AdLib sound effects as PCM. Only version 1.13 of the DOS shareware release is supported. The CGA graphics mode is not available with this data.

To experiment with modified data, convert the files into a directory and build a game that loads them at run time from the current directory:

	mkdir data
	./build/kdconvert keendr13 data
	cmake -Bbuild -DKDREAMS_EMBED=OFF
	make
	cd data
	../build/KDreams

CMake remembers this setting: use `-DKDREAMS_EMBED=ON` or `make clean` to go back to embedded data.

# License

The source code is released under the GNU GPL, version 2 or later: see [LICENSE](LICENSE).

The game data in `keendr13/` is **not** covered by the GPL. It has its own terms, which restrict redistribution and modification: see [keendr13/license.doc](keendr13/license.doc). Since the default build embeds this data, check those terms before distributing the executable.

The sound conversion uses the Nuked OPL3 emulator by Nuke.YKT, under the GNU LGPL, version 2.1 or later: see [tools/NUKEDOPL3-LICENSE](tools/NUKEDOPL3-LICENSE).

# Credits

Keen Dreams was originally developed by id Software for Softdisk Publishing.

The SDL2 port was largely done by David Gow, with additional code by Emma Krantz and Braden Obrzut.

Thanks to NY00123, author of [RefKeen](https://github.com/NY00123/refkeen), to Ryan C. Gordon, and to everyone who worked on [Omnispeak](https://davidgow.net/keen/omnispeak.html), particularly NY00123 and lemm.

Copyright for Keen Dreams is held by Javier M. Chavez. Copyright for this port is held by its contributors. Commander Keen is a registered trademark of id Software, LLC (a ZeniMax company).

The original Keen Dreams source release was made possible by a crowdfunding effort. It was brought to you by Javier M. Chavez and Chuck Naaden, with additional support from:

* Dave Allen
* Kirill Illenseer
* Michael Jurich
* Tom Laermans
* Jeremy Newman
* Braden Obrzut
* Evan Ramos
* Sam Schultz
* Matt Stath
* Ian Williams
* Steven Zakulec
* et al
