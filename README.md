# Gemfall 2 v1.0b

## a 2.5D gem matching game. A second release in its series.

The old Gemfall was written with Python and had a major slowdown issue
when moving to 4k resolutions so had to convert to C++ to keep
up the fps.

## Special crystals

Matching exactly four gems creates a bomb crystal with a pulsing orange glow
and a fiery ring. Click it once (or press Space/Enter with the cursor on it)
to explode the bomb and the eight surrounding cells. At the edges, only cells
inside the board are affected. Bomb blasts and their cascades do not create
new special crystals.

Clearing more than four gems in one match wave creates one rainbow crystal.
Its color and glow cycle continuously. Swap it with an adjacent colored gem
to send lightning from the rainbow to every gem of that color, then explode
them all. The rainbow is consumed, and neither this clear nor its resulting
cascades create new special crystals.

Press **F3** for a bomb or **F4** for a rainbow while the board is idle to turn
one random ordinary gem into that special crystal for testing. To disable both
debug keys and their on-screen hints, set `DebugKeysEnabled` to `false` near
the top of `src/main.cpp`, then rebuild. The key handlers are in `Game::events()`
under the `DEBUG KEYS` comment.

## Graphics detail

On first launch, choose Low, Medium, or High with the arrow keys and confirm
with Enter or Space. The choice is saved in the user's Gemfall 2 settings.
Low and Medium disable the fluid fire and smoke simulation. Low emits 48
particles per gem. Medium emits 115 particles and adds a soft smoke puff based
on Gemfall's original poof effect. High emits 216 particles and runs the fluid
simulation at 60 steps per second.

The explosion frames are the `exp_1.png` to `exp_32.png` sequence from
DarkVoid2 and are installed with the game.

## Linux packages

Run `./compile-linux.sh` on Linux to build the game and create a `.tar.gz` and
`.AppImage` in `dist-linux/`. When `makepkg` is available, it also creates an
Arch package named `gemfall2-1.0b-1-<arch>.pkg.tar.zst`, which can be installed
with `sudo pacman -U <package-file>`. The Arch package declares the SDL3 runtime
dependencies. The generic gzip archive does not bundle SDL runtime libraries,
so its target system needs SDL3, SDL3_image, SDL3_ttf, and SDL3_mixer installed.
The AppImage bundles the available non-system runtime libraries. The build host
needs CMake, a C++23 compiler, zstd, `linuxdeploy`, `appimagetool`, the SDL3
development packages, and `makepkg` to produce the Arch package.

On Windows, run `compile-windows.bat` with MSYS2 UCRT64 and Inno Setup 6
installed. The UCRT64 environment needs CMake, Ninja, GCC, SDL3 development
libraries, and binutils. The scripts create `.zip`, `.tar.gz`, and Inno Setup
`.exe` installer packages in `dist-windows/`, and bundle the required UCRT64
runtime DLLs. If `ISCC.exe` is not on `PATH` or in a standard Inno Setup 6
location, set `INNO_SETUP_COMPILER` to its full path.

Audio is license free music from following creators:

- Leberch
- Morgan
- Sub Clair
- Velariomusic

Thank you for your contribution.
