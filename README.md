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
build/src/slowmoUI/slowmoVideo
```

### Building the AppImage

The AppImage is built in a Docker container based on Ubuntu 24.04, so it runs on
distributions with glibc 2.39 or newer (Ubuntu 24.04+, Debian 13+, Fedora 40+).
The image contains Qt from the official binaries, linuxdeploy, appimagetool and the
ffmpeg build that is bundled. See [`packaging/appimage`](packaging/appimage).

```bash
git submodule update --init
docker build -t slowmovideo-appimage packaging/appimage
docker run --rm --user "$(id -u):$(id -g)" \
  -v "$PWD:/src:ro" -v "$PWD/dist:/out" slowmovideo-appimage
# → dist/slowmoVideo-<version>-x86_64.AppImage
```

GitHub Actions builds the AppImage for every `v*` tag and on demand
(workflow *AppImage*).

**ffmpeg:** the AppImage contains a static GPL build of ffmpeg from
[FFmpeg-Builds](https://github.com/FFmpeg-Builds/FFmpeg-Builds), which slowmoVideo uses
unless another ffmpeg is selected in the preferences. Its version and links to its
source are in `usr/share/doc/ffmpeg/SOURCE.md` inside the AppImage. Outside the AppImage,
slowmoVideo uses `ffmpeg` from the `PATH`.

slowmoVideo is also available on [Flathub](https://flathub.org/apps/net.granjow.slowmovideo).


### Usage

slowmoVideo is one program. Without a command it starts the GUI:

```bash
slowmoVideo [project.sVproj]           # GUI
slowmoVideo render project.sVproj      # render a project without the GUI
slowmoVideo flowedit [file.sVflow]     # flow editor (also in the GUI: Project → Flow Editor)
slowmoVideo --help
slowmoVideo render --help
```

`render` uses the render settings saved in the project (Project → Render in the GUI)
and extracts the source frames if needed. Options override the settings for this run, e.g.
`--video out.mp4`, `--images <folder>`, `--fps 25`, `--start t:2 --end t:5`. Without a
project, `--input clip.mp4 --speed 0.25 --video out.mp4` renders a video 4× slower.

With the AppImage, use `./slowmoVideo-x86_64.AppImage` in place of `slowmoVideo`.

----

*Content after here is not up-to-date. It may still work, but no guarantee!*


## Translating

Translations are the `.ts` files in `src/tr/`. The `.qm` files are generated during the build
and embedded into slowmoVideo. The Qt tools (`lupdate`, `linguist`) are in `/usr/lib/qt6/bin` on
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
