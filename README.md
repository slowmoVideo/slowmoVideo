# slowmoVideo

slowmoVideo is a tool that uses optical flow for generating slow-motion videos.
See [here][demos] for some demo videos.

For the last changes, see the [Changelog](CHANGELOG.md).


## Building

slowmoVideo uses CMake for building. You may also want to build [V3D Flow Builder][v3d]
for fast GPU based rendering.

slowmoVideo needs Qt ≥ 6.5, OpenCV 4 (with the contrib module `optflow`), CMake ≥ 3.25,
and the `ffmpeg` program at runtime.

Packages on Ubuntu 26.04:

    build-essential cmake ninja-build git pkg-config
    qt6-base-dev qt6-base-dev-tools qt6-declarative-dev qt6-tools-dev qt6-tools-dev-tools qt6-l10n-tools libgl-dev
    libopencv-dev libopencv-contrib-dev ffmpeg

### Building for Linux

```bash
git submodule update --init

cmake -S . -B build -G Ninja
cmake --build build

# Run the unit tests
ctest --test-dir build

# Run it
build/src/slowmoUI/slowmoUI
```

### Building AppImage on Ubuntu 16.04

*This section describes the Qt 5 build of v0.6 and is being replaced.*

This guide shows how to build a slowmoVideo AppImage in a Docker container with
[linuxdeployqt release][ldq-r], in this example [version 6][ldq-6].

See [Packaging native binaries][ai] for more information on AppImage packaging.

```bash
# Create the Docker image from the Dockerfile in this directory
# This can take some time as it will build OpenCV from source.
cd docs
docker build . -name sv-appimage-builder
cd ..

# Run the container to build slowmoVideo from the current directory.
#
# This will build the AppImage and copy it to /__build.
# With the volume mount, the AppImage will be available on the host. 
mkdir appimage
docker run -it --rm -v $(pwd):/slowmoVideo -v $(pwd)/appimage:/__build sv-appimage-builder
```

If you want to compile a different version, run the steps manually inside the
container, for example:

```bash
docker run -it --rm -v $(pwd)/sv-appimage:/__build sv-appimage-builder bash
cd slowmoVideo
git checkout v0.6
cd /
./docker-build-appimage.sh
exit
```

[ldq-r]: https://github.com/probonopd/linuxdeployqt/releases
[ldq-6]: https://github.com/probonopd/linuxdeployqt/releases/download/6/linuxdeployqt-6-x86_64.AppImage
[ai]: https://docs.appimage.org/packaging-guide/from-source/native-binaries.html


----

*Content after here is not up-to-date. It may still work, but no guarantee!*


## Translating

Translations are the `.ts` files in `src/tr/`. The `.qm` files are generated during the build
and embedded into slowmoUI. The Qt tools (`lupdate`, `linguist`) are in `/usr/lib/qt6/bin` on
Ubuntu (packages `qt6-tools-dev-tools` and `qt6-l10n-tools`).

### Adding your language

To add your language xx (like fr, it), create the .ts file:

    /usr/lib/qt6/bin/lupdate src/ -ts src/tr/slowmoVideo_xx.ts

and add it to the `TS_FILES` list in `src/slowmoUI/CMakeLists.txt`.

### Translation

First update the .ts files with the newest strings from the code (otherwise you might be
translating something that does not exist anymore):

    cmake --build build --target update_translations

Then translate the .ts file, preferably with Qt Linguist:

    /usr/lib/qt6/bin/linguist src/tr/slowmoVideo_xx.ts

Rebuild to see your translation in action, and commit the `.ts` file.


[demos]: http://slowmovideo.granjow.net/videos.html
[v3d]: https://github.com/slowmoVideo/v3d-flow-builder
