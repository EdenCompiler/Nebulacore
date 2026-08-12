#!/usr/bin/env bash
set -euo pipefail

# =============================================================================
# NebulaCore — Windows cross-compiler (Linux → Windows x86_64)
# Usage: bash build-windows.sh
#        Run from the root of the NebulaCore project.
# =============================================================================

SDL3_VERSION="3.4.8"
SDL3_IMAGE_VERSION="3.4.4"

SDL3_URL="https://github.com/libsdl-org/SDL/releases/download/release-${SDL3_VERSION}/SDL3-devel-${SDL3_VERSION}-mingw.tar.gz"
SDL3_IMAGE_URL="https://github.com/libsdl-org/SDL_image/releases/download/release-${SDL3_IMAGE_VERSION}/SDL3_image-devel-${SDL3_IMAGE_VERSION}-mingw.tar.gz"

DEPS_DIR="$(pwd)/.win-deps"
BUILD_DIR="$(pwd)/build-windows"
CROSS="x86_64-w64-mingw32"

# -----------------------------------------------------------------------------
# Helpers
# -----------------------------------------------------------------------------

info()  { echo "[INFO]  $*"; }
error() { echo "[ERROR] $*" >&2; exit 1; }

require() {
    command -v "$1" &>/dev/null || error "'$1' not found. Install it and try again."
}

download() {
    local url="$1"
    local dest="$2"
    info "Downloading $(basename "$dest")..."
    if ! wget -q --show-progress -O "$dest" "$url"; then
        rm -f "$dest"
        error "Download failed: $url"
    fi
}

# -----------------------------------------------------------------------------
# 1. Check required tools
# -----------------------------------------------------------------------------

info "Checking required tools..."
require x86_64-w64-mingw32-gcc
require wget
require tar
require zip

# -----------------------------------------------------------------------------
# 2. Download SDL3 prebuilt MinGW libs (skip if already present)
# -----------------------------------------------------------------------------

mkdir -p "$DEPS_DIR"

SDL3_ARCHIVE="$DEPS_DIR/SDL3-${SDL3_VERSION}-mingw.tar.gz"
SDL3_IMAGE_ARCHIVE="$DEPS_DIR/SDL3_image-${SDL3_IMAGE_VERSION}-mingw.tar.gz"

[ -f "$SDL3_ARCHIVE" ]       && info "SDL3 archive already present, skipping download."       || download "$SDL3_URL"       "$SDL3_ARCHIVE"
[ -f "$SDL3_IMAGE_ARCHIVE" ] && info "SDL3_image archive already present, skipping download." || download "$SDL3_IMAGE_URL" "$SDL3_IMAGE_ARCHIVE"

# -----------------------------------------------------------------------------
# 3. Extract
# -----------------------------------------------------------------------------

info "Extracting SDL3..."
tar -xf "$SDL3_ARCHIVE" -C "$DEPS_DIR"

info "Extracting SDL3_image..."
tar -xf "$SDL3_IMAGE_ARCHIVE" -C "$DEPS_DIR"

SDL3_PREFIX="$DEPS_DIR/SDL3-${SDL3_VERSION}/${CROSS}"
SDL3_IMAGE_PREFIX="$DEPS_DIR/SDL3_image-${SDL3_IMAGE_VERSION}/${CROSS}"

[ -d "$SDL3_PREFIX" ]       || error "SDL3 prefix not found at $SDL3_PREFIX — check the archive structure."
[ -d "$SDL3_IMAGE_PREFIX" ] || error "SDL3_image prefix not found at $SDL3_IMAGE_PREFIX — check the archive structure."

# -----------------------------------------------------------------------------
# 4. Compile
# -----------------------------------------------------------------------------

info "Compiling nebulacore.exe..."
mkdir -p "$BUILD_DIR"

SOURCES="src/main.c src/data.c src/resources.c src/campaign.c src/gameplay.c src/render.c src/audio.c"

x86_64-w64-mingw32-gcc -std=c11 -O2 -Wall -Wextra \
    -I"$SDL3_PREFIX/include" \
    -I"$SDL3_IMAGE_PREFIX/include" \
    -o "$BUILD_DIR/nebulacore.exe" \
    $SOURCES \
    -L"$SDL3_PREFIX/lib" \
    -L"$SDL3_IMAGE_PREFIX/lib" \
    -lSDL3 -lSDL3_image -lm \
    -mwindows

info "Compiled: $BUILD_DIR/nebulacore.exe"

# -----------------------------------------------------------------------------
# 5. Copy DLLs
# -----------------------------------------------------------------------------

info "Copying SDL3 DLLs..."
cp "$SDL3_PREFIX/bin/SDL3.dll"            "$BUILD_DIR/"
cp "$SDL3_IMAGE_PREFIX/bin/SDL3_image.dll" "$BUILD_DIR/"

# -----------------------------------------------------------------------------
# 6. Copy assets
# -----------------------------------------------------------------------------

info "Copying assets..."
rm -rf "$BUILD_DIR/assets"
cp -r assets/. "$BUILD_DIR/assets/"
mkdir -p "$BUILD_DIR/save"

# -----------------------------------------------------------------------------
# 7. Package into zip
# -----------------------------------------------------------------------------

ZIP_NAME="nebulacore-windows-x64.zip"

info "Packaging $ZIP_NAME..."
cd "$BUILD_DIR"
zip -r "../$ZIP_NAME" nebulacore.exe SDL3.dll SDL3_image.dll assets/ save/
cd ..

info "Done! Windows build ready: $(pwd)/$ZIP_NAME"
info "Contents of build-windows/:"
ls -lh "$BUILD_DIR"
