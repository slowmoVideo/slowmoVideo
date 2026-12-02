#!/bin/bash
#
# Builds the slowmoVideo AppImage. Runs inside the image from packaging/appimage/Dockerfile.
#
#   SRC    source tree (default /src, may be read-only)
#   OUT    output directory for the AppImage (default /out)
#   BUILD  build directory (default /tmp/build)
#
# Needs QT_DIR, linuxdeploy, linuxdeploy-plugin-qt, appimagetool and /opt/ffmpeg (see the Dockerfile).

set -euo pipefail

SRC=${SRC:-/src}
OUT=${OUT:-/out}
BUILD=${BUILD:-/tmp/build}
FFMPEG_DIR=${FFMPEG_DIR:-/opt/ffmpeg}
: "${QT_DIR:?QT_DIR must point to the Qt installation}"

# With docker run --user, HOME may not exist; git needs it for safe.directory.
if [ ! -w "${HOME:-/nonexistent}" ]; then
    export HOME=/tmp
fi
git config --global --add safe.directory "$SRC"
git config --global --add safe.directory "$SRC/src/lib/libsvflow"

VERSION=$(git -C "$SRC" describe --tags --dirty=-dev 2>/dev/null || echo dev)
export VERSION
echo "Building the slowmoVideo AppImage, version $VERSION"

# Build and test
cmake -S "$SRC" -B "$BUILD" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=/usr \
    -DCMAKE_PREFIX_PATH="$QT_DIR"
cmake --build "$BUILD"
QT_QPA_PLATFORM=offscreen ctest --test-dir "$BUILD" --output-on-failure

# Install into the AppDir
APPDIR="$BUILD/AppDir"
rm -rf "$APPDIR"
DESTDIR="$APPDIR" cmake --install "$BUILD"

# Bundle libraries and Qt plugins for every tool (#190), not only slowmoUI
export QMAKE="$QT_DIR/bin/qmake"
export LD_LIBRARY_PATH="$QT_DIR/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
executables=()
for exe in "$APPDIR"/usr/bin/*; do
    executables+=(--executable "$exe")
done
# On linuxdeploy's excludelist, but missing on minimal systems (e.g. a Debian 13 container),
# and needed by bundled libraries (Kerberos via OpenCV/GDAL/curl, libgcrypt).
# --library deploys them anyway.
libraries=()
for lib in libcom_err.so.2 libgpg-error.so.0; do
    libraries+=(--library "/usr/lib/x86_64-linux-gnu/$lib")
done
linuxdeploy-x86_64.AppImage \
    --appdir "$APPDIR" \
    "${executables[@]}" \
    "${libraries[@]}" \
    --desktop-file "$APPDIR/usr/share/applications/slowmoUI.desktop" \
    --icon-file "$APPDIR/usr/share/icons/hicolor/256x256/apps/slowmoUI.png" \
    --custom-apprun "$SRC/packaging/appimage/AppRun" \
    --plugin qt

# Bundled ffmpeg: added after linuxdeploy, which must not touch the static binaries.
# slowmoVideo finds it next to its own executable (AvconvInfo::ffmpegExecutable).
install -m 755 "$FFMPEG_DIR/bin/ffmpeg" "$FFMPEG_DIR/bin/ffprobe" "$APPDIR/usr/bin/"
FFMPEG_DOC="$APPDIR/usr/share/doc/ffmpeg"
mkdir -p "$FFMPEG_DOC"
install -m 644 "$FFMPEG_DIR/LICENSE.txt" "$FFMPEG_DOC/LICENSE.txt"
{
    read -r FFMPEG_RELEASE
    read -r FFMPEG_ARCHIVE
} < "$FFMPEG_DIR/BUILD_INFO"
FFMPEG_VERSION=$("$APPDIR/usr/bin/ffmpeg" -hide_banner -version | head -n 1 | cut -d ' ' -f 3)
FFMPEG_COMMIT=$(sed -n 's/^ffmpeg-n[^-]*-[0-9]*-g\([0-9a-f]*\)-.*/\1/p' <<< "$FFMPEG_ARCHIVE")
cat > "$FFMPEG_DOC/SOURCE.md" <<EOF
# ffmpeg in this AppImage

This AppImage contains \`ffmpeg\` and \`ffprobe\` from FFmpeg-Builds, licensed under the
GNU General Public License version 3 (see LICENSE.txt).

- Version: $FFMPEG_VERSION
- Build: $FFMPEG_ARCHIVE
- Binaries: https://github.com/FFmpeg-Builds/FFmpeg-Builds/releases/tag/$FFMPEG_RELEASE
- FFmpeg source: https://github.com/FFmpeg/FFmpeg/tree/${FFMPEG_COMMIT:-master}
- Build scripts of this build, with the versions of all included libraries (x264, x265, …):
  https://github.com/FFmpeg-Builds/FFmpeg-Builds/tree/$FFMPEG_RELEASE

slowmoVideo uses this ffmpeg unless another one is selected in the preferences.
EOF

# Create the AppImage
mkdir -p "$OUT"
APPIMAGE="$OUT/slowmoVideo-$VERSION-x86_64.AppImage"
appimagetool-x86_64.AppImage "$APPDIR" "$APPIMAGE"
echo "Created $APPIMAGE"
