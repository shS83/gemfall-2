#!/usr/bin/env bash

set -Eeuo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="${GEMFALL_BUILD_DIR:-$SCRIPT_DIR/build-linux}"
DIST_DIR="${GEMFALL_DIST_DIR:-$SCRIPT_DIR/dist-linux}"
TEMP_DIR="${TMPDIR:-/tmp}"

for command_name in cmake c++ tar zstd awk uname mktemp cp sha256sum find; do
    if ! command -v "$command_name" >/dev/null 2>&1; then
        printf 'Missing required command: %s\n' "$command_name" >&2
        exit 1
    fi
done

GEMFALL_VERSION="$(awk '$1 == "set(GEMFALL_RELEASE_VERSION" { gsub(/"/, "", $2); sub(/\)$/, "", $2); print $2; exit }' \
    "$SCRIPT_DIR/CMakeLists.txt")"

if [[ -z "$GEMFALL_VERSION" ]]; then
    printf 'Could not read the project version from CMakeLists.txt.\n' >&2
    exit 1
fi

GEMFALL_OS="$(uname -s)"
if [[ "$GEMFALL_OS" != "Linux" ]]; then
    printf 'This script must be run on Linux.\n' >&2
    exit 1
fi

GEMFALL_ARCH="$(uname -m)"
PACKAGE_NAME="gemfall2-${GEMFALL_VERSION}-linux-${GEMFALL_ARCH}"
GZIP_ARCHIVE="$DIST_DIR/${PACKAGE_NAME}.tar.gz"
APPIMAGE_FILE="$DIST_DIR/${PACKAGE_NAME}.AppImage"
PACMAN_PACKAGE=""
MAKEPKG_BIN="$(command -v makepkg || true)"

if [[ -n "$MAKEPKG_BIN" && "$EUID" -eq 0 ]]; then
    printf 'Run this script as a normal user; makepkg refuses to run as root.\n' >&2
    exit 1
fi

LINUXDEPLOY_BIN="${LINUXDEPLOY:-}"
if [[ -z "$LINUXDEPLOY_BIN" ]]; then
    for candidate in "linuxdeploy-${GEMFALL_ARCH}.AppImage" linuxdeploy; do
        if command -v "$candidate" >/dev/null 2>&1; then
            LINUXDEPLOY_BIN="$(command -v "$candidate")"
            break
        fi
    done
fi

APPIMAGETOOL_BIN="${APPIMAGETOOL:-}"
if [[ -z "$APPIMAGETOOL_BIN" ]] && command -v appimagetool >/dev/null 2>&1; then
    APPIMAGETOOL_BIN="$(command -v appimagetool)"
fi

if [[ -z "$LINUXDEPLOY_BIN" || ! -x "$LINUXDEPLOY_BIN" ]]; then
    printf 'linuxdeploy was not found. Set LINUXDEPLOY to its executable path.\n' >&2
    exit 1
fi

if [[ -z "$APPIMAGETOOL_BIN" || ! -x "$APPIMAGETOOL_BIN" ]]; then
    printf 'appimagetool was not found. Set APPIMAGETOOL to its executable path.\n' >&2
    exit 1
fi

mkdir -p "$DIST_DIR"

STAGE_DIR="$(mktemp -d "$TEMP_DIR/gemfall2-package.XXXXXX")"
trap 'rm -rf -- "$STAGE_DIR"' EXIT

printf 'Configuring Gemfall 2 %s for %s...\n' "$GEMFALL_VERSION" "$GEMFALL_ARCH"
cmake -S "$SCRIPT_DIR" -B "$BUILD_DIR" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=/usr

printf 'Building Gemfall 2...\n'
cmake --build "$BUILD_DIR" --target gemfall2 --parallel

printf 'Installing files into the temporary package tree...\n'
cmake --install "$BUILD_DIR" --prefix "$STAGE_DIR/usr"

mkdir -p "$STAGE_DIR/usr/share/doc/gemfall2"
install -Dm644 "$SCRIPT_DIR/LICENSE" \
    "$STAGE_DIR/usr/share/licenses/gemfall2/LICENSE"
cat > "$STAGE_DIR/usr/share/doc/gemfall2/INSTALL-LINUX.txt" <<INSTALL
Gemfall 2 Linux package
=======================

On Arch Linux, install the pacman package with:

    sudo pacman -U "gemfall2-${GEMFALL_VERSION}-1-${GEMFALL_ARCH}.pkg.tar.zst"

For the generic gzip archive, extract the files at the filesystem root:

    sudo tar -xzf "$PACKAGE_NAME.tar.gz" -C /

Run the game with:

    gemfall2

The pacman package declares SDL3 runtime dependencies. The generic gzip archive
does not bundle SDL or other system libraries, so install SDL3, SDL3_image,
SDL3_ttf, and SDL3_mixer from your distribution. A binary built on one
distribution may not run on an older distribution with an incompatible C
library or SDL runtime.
INSTALL

if [[ -n "$MAKEPKG_BIN" ]]; then
    printf 'Creating the Arch pacman package with makepkg...\n'
    PACMAN_BUILD_DIR="$STAGE_DIR/arch-package"
    mkdir -p "$PACMAN_BUILD_DIR"

    tar -cf "$PACMAN_BUILD_DIR/payload.tar" -C "$STAGE_DIR" usr
    PAYLOAD_SHA256="$(sha256sum "$PACMAN_BUILD_DIR/payload.tar" | awk '{ print $1 }')"

    cat > "$PACMAN_BUILD_DIR/PKGBUILD" <<PKGBUILD
pkgname=gemfall2
pkgver=$GEMFALL_VERSION
pkgrel=1
pkgdesc='2.5D gem matching game'
arch=('$GEMFALL_ARCH')
url='https://github.com/shS83/gemfall-2'
license=('MIT')
depends=('gcc-libs' 'sdl3' 'sdl3_image' 'sdl3_ttf' 'sdl3_mixer')
source=('payload.tar')
sha256sums=('$PAYLOAD_SHA256')
noextract=('payload.tar')
options=('!debug')

package() {
    install -d "\$pkgdir"
    tar -xf "\$srcdir/payload.tar" -C "\$pkgdir"
}
PKGBUILD

    PACMAN_PACKAGE_FILENAME="gemfall2-${GEMFALL_VERSION}-1-${GEMFALL_ARCH}.pkg.tar.zst"
    PACMAN_PACKAGE_LIST="$(
        cd "$PACMAN_BUILD_DIR"
        PKGDEST="$PACMAN_BUILD_DIR" PKGEXT='.pkg.tar.zst' \
            "$MAKEPKG_BIN" --packagelist
    )"
    PACMAN_PACKAGE_SOURCE="$(
        printf '%s\n' "$PACMAN_PACKAGE_LIST" |
            awk -v filename="$PACMAN_PACKAGE_FILENAME" '
                $0 == filename ||
                substr($0, length($0) - length(filename)) == "/" filename {
                    print
                    exit
                }
            '
    )"

    if [[ -z "$PACMAN_PACKAGE_SOURCE" ]]; then
        printf 'makepkg did not list the expected package: %s\n' \
            "$PACMAN_PACKAGE_FILENAME" >&2
        exit 1
    fi

    PACMAN_PACKAGE_PATH="$PACMAN_PACKAGE_SOURCE"
    if [[ "$PACMAN_PACKAGE_PATH" != /* ]]; then
        PACMAN_PACKAGE_PATH="$PACMAN_BUILD_DIR/$PACMAN_PACKAGE_PATH"
    fi

    (
        cd "$PACMAN_BUILD_DIR"
        PKGDEST="$PACMAN_BUILD_DIR" PKGEXT='.pkg.tar.zst' \
            "$MAKEPKG_BIN" --force --noconfirm --nodeps
    )

    if [[ ! -f "$PACMAN_PACKAGE_PATH" ]]; then
        PACMAN_PACKAGE_PATH="$(find "$PACMAN_BUILD_DIR" -type f \
            -name "$PACMAN_PACKAGE_FILENAME" -print -quit)"
    fi

    if [[ -z "$PACMAN_PACKAGE_PATH" || ! -f "$PACMAN_PACKAGE_PATH" ]]; then
        printf 'makepkg did not create the expected package: %s\n' \
            "$PACMAN_PACKAGE_FILENAME" >&2
        exit 1
    fi

    PACMAN_PACKAGE="$DIST_DIR/$PACMAN_PACKAGE_FILENAME"
    mv -- "$PACMAN_PACKAGE_PATH" "$PACMAN_PACKAGE"
else
    printf 'makepkg was not found; skipping the Arch pacman package.\n'
fi

printf 'Creating general Linux gzip archive...\n'
tar -czf "$GZIP_ARCHIVE" -C "$STAGE_DIR" .

APPDIR="$STAGE_DIR/${PACKAGE_NAME}.AppDir"
mkdir -p "$APPDIR"
cp -a "$STAGE_DIR/usr" "$APPDIR/usr"

mkdir -p "$APPDIR/usr/share/applications"
cat > "$APPDIR/usr/share/applications/gemfall2.desktop" <<'DESKTOP'
[Desktop Entry]
Type=Application
Name=Gemfall 2
Exec=gemfall2
Icon=gemfall_logo_icon
Categories=Game;
Terminal=false
DESKTOP

printf 'Bundling Linux runtime libraries for AppImage...\n'
# The bundled strip does not understand the .relr.dyn ELF section.
NO_STRIP=true APPIMAGE_EXTRACT_AND_RUN=1 "$LINUXDEPLOY_BIN" \
    --appdir "$APPDIR" \
    --executable "$APPDIR/usr/bin/gemfall2" \
    --desktop-file "$APPDIR/usr/share/applications/gemfall2.desktop" \
    --icon-file "$SCRIPT_DIR/assets/gemfall_logo_icon.png"

printf 'Creating AppImage...\n'
ARCH="$GEMFALL_ARCH" APPIMAGE_EXTRACT_AND_RUN=1 "$APPIMAGETOOL_BIN" \
    "$APPDIR" "$APPIMAGE_FILE"

printf '\nCreated packages:\n'
if [[ -n "$PACMAN_PACKAGE" ]]; then
    printf '  %s\n' "$PACMAN_PACKAGE"
fi
printf '  %s\n  %s\n' "$GZIP_ARCHIVE" "$APPIMAGE_FILE"
