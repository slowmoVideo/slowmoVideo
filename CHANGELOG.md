# Changelog

## Upcoming

slowmoVideo builds again on current Linux distributions (spec 001).

* Changed: Ported to Qt 6 (≥ 6.5) and CMake ≥ 3.25; requires OpenCV 4 with the `optflow` module (#204, #203, #186)
* Changed: Shutter functions are evaluated with QJSEngine instead of QtScript; existing functions keep working
* Changed: FFmpeg development libraries are no longer needed to build; only the `ffmpeg` program is used at runtime (#205)
* Changed: Translations are compiled during the build
* Removed: macOS (QuickTime) and Windows (MXE) build code; they will return with #170
* Fixed: Video resolution was misread from ffmpeg output (e.g. 320 px read as 20 px), which broke thumbnail extraction
* Fixed: slowmoRenderer read only the first digit of the frame count and used uninitialised OpenCV flow parameters
* Added: CI builds and runs the unit tests in an Ubuntu 26.04 container

First usability fixes from the walkthrough in spec 003:

* Fixed: Rendering reported success when ffmpeg failed or the output folder did not exist. The output folder is now created, and errors (folder not writable, ffmpeg exit code and message) are shown in a dialog; slowmoRenderer exits with code 1
* Fixed: The render progress bar counted twice the number of frames; the progress now shows the frame number and an estimate of the remaining time
* Fixed: The speed shown while hovering the curve was a factor with a percent sign (0.329999 %); it is now a percentage (33.0 %)
* Fixed: Icons and images were missing since the Qt 6 port (resources were not compiled in)
* Changed: ffmpeg is found on the `PATH` on first start instead of asking for it
* Changed: New projects use the frame rate of the source video for rendering instead of 24 fps
* Changed: The rendering dialog opens on its first tab
* Changed: Preferences no longer mark the optional V3D flowBuilder path as an error when it is empty, and explain why OpenCL is unavailable (#193)

## v0.6.2 – 2022-12-19

This release adds support for Dutch, contributed by [Vistaus](https://github.com/Vistaus).

## v0.6.1 – 2022-10-24

This release supports OpenCV 4, which is e.g. shipped with Ubuntu 20.04.

* Added support for OpenCV 4
* Fixed: Do not delete directories anymore when rendering (#130)
* Changed: Log to stdout again by default unless disabled with `--no-stdout`

## v0.6 – 2020-04-12

First release of slowmoVideo as AppImage.

* Changed: Support for Qt5 has been dropped.
