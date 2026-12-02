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

Fixes from the second walkthrough (spec 003):

* Fixed: H.264/HEVC output was encoded as 4:4:4, which many players cannot play; it is now 4:2:0
* Changed: New projects from sources above 60 fps (high-frame-rate footage for slow motion) render at 30 fps
* Fixed: Frames that fall on a source frame (e.g. 12.5 % speed of 200 fps footage at 25 fps) were sometimes interpolated due to rounding, which computed optical flow for nothing

Curve editing and project basics (spec 003, batch 1):

* Added: Undo and redo (Ctrl+Z, Ctrl+Shift+Z or Ctrl+Y) for nodes, handles, curve types, segment speeds, shutter function assignments and tags, in a new Edit menu. One drag is one step, and the modified marker in the title follows the history
* Added: Node dock to view and type the output and source time (seconds or frames) and the speed and curve type of both segments of the selected node; values are limited to what the curve allows (#175)
* Added: Nodes and tags snap to output and source frames, on by default (View → Snap to frames, stored in the project); hold Shift while dragging to place a node freely (#175)
* Added: The speeds of both segments are shown next to a node while it is dragged (#1)
* Added: Preference for the curve type of new segments (linear or Bézier) (#2)
* Added: Image sequences can skip frames that already exist ("Skip existing frames", `slowmoRenderer -skip-existing`) (#47); the render progress shows the rate in frames per second
* Changed: A segment that becomes Bézier gets handles of a third of its length, so they can be dragged without Shift; "Reset handle" restores this
* Changed: Delete, unselect, insert tag and the Select/Move tools are in the Edit menu; render actions and project settings are in the Project menu; the View menu shows readable names and the new Node dock
* Changed: New projects render to `<project name>.mp4` and `<project name>-frames/` next to the project file instead of `~/Videos/rendered.mp4` (#189)
* Changed: Times in project files are stored with 15 significant digits instead of 6, so frame positions survive saving
* Fixed: After Save As, the window title and later saves use the new file (#135)
* Fixed: Axis end labels showed seconds with an "f" (frame) prefix
* Fixed: An invalid frame rate in a project file (e.g. `25` instead of `25/1`) crashed slowmoRenderer; it now gives an error naming the element and value, and exits with code 1
* Fixed: A missing optical flow or an output time outside the curve ended rendering with a crash or an endless loop; it now stops with an error message

Packaging (spec 002):

* Changed: The AppImage is built on Ubuntu 24.04 with Qt 6 and linuxdeploy, and runs on distributions with glibc 2.39 or newer (Ubuntu 24.04+, Debian 13+, Fedora 40+)
* Added: The AppImage bundles ffmpeg (static GPL build from FFmpeg-Builds); it is used unless another ffmpeg is selected in the preferences
* Fixed: The AppImage contains all tools, including the flow editor (#190): `slowmoVideo.AppImage slowmoFlowEdit`
* Changed: The ffmpeg setting is empty by default, meaning automatic (bundled ffmpeg, then the `PATH`); a stale path falls back to automatic
* Added: GitHub Actions builds the AppImage for version tags
* Removed: The Ubuntu 16.04 / linuxdeployqt build files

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
