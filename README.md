# Gemfall 2 v1.0b

## a 2.5D gem matching game. A second release in its series.

The old Gemfall was written with Python and had a major slowdown issue
when moving to 4k resolutions so had to convert to C++ to keep
up the fps.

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
