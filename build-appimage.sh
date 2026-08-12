#!/usr/bin/env bash
set -euo pipefail

# =============================================================================
# NebulaCore — AppImage builder (Linux x86_64)
# Usage: bash build-appimage.sh
#        Run from the root of the NebulaCore project.
# =============================================================================

LINUXDEPLOY_URL="https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-x86_64.AppImage"
APPIMAGETOOL_URL="https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-x86_64.AppImage"

TOOLS_DIR="$(pwd)/.appimage-tools"
APPDIR="$(pwd)/.AppDir"
OUTPUT="NebulaCore-x86_64.AppImage"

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
    chmod +x "$dest"
}

# -----------------------------------------------------------------------------
# 1. Check required tools
# -----------------------------------------------------------------------------

info "Checking required tools..."
require gcc
require make
require pkg-config
require wget
require python3

pkg-config --exists sdl3        || error "SDL3 not found via pkg-config. Install libsdl3-dev (or build SDL3 from source)."
pkg-config --exists sdl3-image  || error "SDL3_image not found via pkg-config. Install libsdl3-image-dev."

# -----------------------------------------------------------------------------
# 2. Build the Linux binary
# -----------------------------------------------------------------------------

info "Building nebulacore (Linux)..."
make build/nebulacore

# -----------------------------------------------------------------------------
# 3. Download linuxdeploy and appimagetool (skip if already present)
# -----------------------------------------------------------------------------

mkdir -p "$TOOLS_DIR"

LINUXDEPLOY="$TOOLS_DIR/linuxdeploy-x86_64.AppImage"
APPIMAGETOOL="$TOOLS_DIR/appimagetool-x86_64.AppImage"

[ -f "$LINUXDEPLOY" ]   && info "linuxdeploy already present, skipping download."   || download "$LINUXDEPLOY_URL"   "$LINUXDEPLOY"
[ -f "$APPIMAGETOOL" ]  && info "appimagetool already present, skipping download."  || download "$APPIMAGETOOL_URL"  "$APPIMAGETOOL"

# -----------------------------------------------------------------------------
# 4. Create AppDir structure
# -----------------------------------------------------------------------------

info "Creating AppDir..."
rm -rf "$APPDIR"
mkdir -p "$APPDIR/usr/bin"
mkdir -p "$APPDIR/usr/lib"
mkdir -p "$APPDIR/usr/share/applications"
mkdir -p "$APPDIR/usr/share/icons/hicolor/256x256/apps"

# Binary
cp build/nebulacore "$APPDIR/usr/bin/nebulacore"

# Assets live at the AppDir root so the AppRun wrapper can expose them
# next to the binary in a writable temp dir at launch time
cp -r assets "$APPDIR/assets"

# -----------------------------------------------------------------------------
# 5. Generate a simple icon using Python
# -----------------------------------------------------------------------------

info "Generating icon..."
python3 - << 'PYEOF'
import struct, zlib, os

def png_chunk(chunk_type, data):
    c = chunk_type + data
    return struct.pack('>I', len(data)) + c + struct.pack('>I', zlib.crc32(c) & 0xFFFFFFFF)

def make_png(size):
    # Deep violet background with a cyan diamond in the center
    pixels = []
    half = size // 2
    for y in range(size):
        row = []
        for x in range(size):
            dx = abs(x - half)
            dy = abs(y - half)
            # Diamond / rhombus shape
            if dx + dy < half * 0.55:
                # Cyan-white core glow
                t = 1.0 - (dx + dy) / (half * 0.55)
                r = int(80  + 175 * t)
                g = int(200 + 55  * t)
                b = int(220 + 35  * t)
            elif dx + dy < half * 0.62:
                # Bright ring
                r, g, b = 100, 230, 255
            else:
                # Dark violet background
                dist = ((x - half)**2 + (y - half)**2) ** 0.5 / half
                glow = max(0.0, 1.0 - dist)
                r = int(30  + 60  * glow)
                g = int(10  + 20  * glow)
                b = int(60  + 100 * glow)
            row += [r, g, b, 255]
        pixels.append(row)

    raw = b''
    for row in pixels:
        raw += b'\x00' + bytes(row)

    compressed = zlib.compress(raw, 9)

    png  = b'\x89PNG\r\n\x1a\n'
    png += png_chunk(b'IHDR', struct.pack('>IIBBBBB', size, size, 8, 6, 0, 0, 0))
    png += png_chunk(b'IDAT', compressed)
    png += png_chunk(b'IEND', b'')
    return png

appdir = os.environ.get('APPDIR', '.AppDir')
icon_dir = f"{appdir}/usr/share/icons/hicolor/256x256/apps"
os.makedirs(icon_dir, exist_ok=True)

with open(f"{icon_dir}/nebulacore.png", 'wb') as f:
    f.write(make_png(256))

# Also copy to AppDir root (required by appimagetool)
with open(f"{appdir}/nebulacore.png", 'wb') as f:
    f.write(make_png(256))

print("Icon written.")
PYEOF

export APPDIR

# -----------------------------------------------------------------------------
# 6. .desktop file
# -----------------------------------------------------------------------------

info "Creating .desktop file..."
cat > "$APPDIR/nebulacore.desktop" << 'DESKTOP'
[Desktop Entry]
Name=NebulaCore
Comment=Frenetic vertical shoot'em up with roguelite upgrades
Exec=nebulacore
Icon=nebulacore
Type=Application
Categories=Game;ArcadeGame;
Keywords=shmup;shooter;roguelite;arcade;
DESKTOP

cp "$APPDIR/nebulacore.desktop" "$APPDIR/usr/share/applications/"

# -----------------------------------------------------------------------------
# 7. AppRun wrapper — handles saves and library path
#
#    SDL_GetBasePath() returns the directory of the running binary.
#    Inside an AppImage the squashfs is mounted read-only, so we can't
#    write save files next to the binary. The wrapper copies the binary
#    to a writable temp dir, symlinks assets (read-only is fine) and
#    symlinks the save dir to ~/.local/share/nebulacore/save (writable).
# -----------------------------------------------------------------------------

info "Creating AppRun wrapper..."
cat > "$APPDIR/AppRun" << 'APPRUN'
#!/usr/bin/env bash
set -euo pipefail

APPDIR="$(dirname "$(readlink -f "$0")")"

# Persistent save location
SAVE_HOME="$HOME/.local/share/nebulacore"
mkdir -p "$SAVE_HOME/save"

# Temp working dir — SDL_GetBasePath() will return this path
GAME_TMP="$(mktemp -d)"
trap 'rm -rf "$GAME_TMP"' EXIT

# Binary must live in the temp dir so SDL_GetBasePath() resolves to it
cp "$APPDIR/usr/bin/nebulacore" "$GAME_TMP/nebulacore"
chmod +x "$GAME_TMP/nebulacore"

# Assets are read-only — symlink is fine
ln -s "$APPDIR/assets" "$GAME_TMP/assets"

# Save dir must be writable — symlink to persistent location
ln -s "$SAVE_HOME/save" "$GAME_TMP/save"

# Bundled libraries
export LD_LIBRARY_PATH="$APPDIR/usr/lib:${LD_LIBRARY_PATH:-}"

cd "$GAME_TMP"
exec ./nebulacore "$@"
APPRUN

chmod +x "$APPDIR/AppRun"

# -----------------------------------------------------------------------------
# 8. Bundle shared libraries with linuxdeploy
# -----------------------------------------------------------------------------

info "Bundling shared libraries with linuxdeploy..."

# linuxdeploy is itself an AppImage — needs FUSE or --appimage-extract-and-run
export APPIMAGE_EXTRACT_AND_RUN=1

"$LINUXDEPLOY" \
    --appdir "$APPDIR" \
    --executable "$APPDIR/usr/bin/nebulacore" \
    --desktop-file "$APPDIR/usr/share/applications/nebulacore.desktop" \
    --icon-file "$APPDIR/usr/share/icons/hicolor/256x256/apps/nebulacore.png"

# -----------------------------------------------------------------------------
# 9. Build the AppImage
# -----------------------------------------------------------------------------

info "Building AppImage..."

"$APPIMAGETOOL" \
    "$APPDIR" \
    "$OUTPUT"

info "Done! AppImage ready: $(pwd)/$OUTPUT"
info "Size: $(du -sh "$OUTPUT" | cut -f1)"
info ""
info "To run:"
info "  chmod +x $OUTPUT"
info "  ./$OUTPUT"
info ""
info "Save files will be stored in: \$HOME/.local/share/nebulacore/save/"
