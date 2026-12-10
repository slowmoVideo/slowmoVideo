# Changelog

## Upcoming

slowmoVideo builds again on current Linux distributions (spec 001).

* Changed: Ported to Qt 6 (≥ 6.5) and CMake ≥ 3.25; requires OpenCV 4 (#204, #203, #186)
* Changed: Shutter functions are evaluated with QJSEngine instead of QtScript; existing functions keep working
* Changed: FFmpeg development libraries are no longer needed to build; only the `ffmpeg` program is used at runtime (#205)
* Changed: Translations are compiled during the build
* Removed: macOS (QuickTime) and Windows (MXE) build code; they will return with #170
* Fixed: Video resolution was misread from ffmpeg output (e.g. 320 px read as 20 px), which broke thumbnail extraction
* Fixed: The command-line renderer read only the first digit of the frame count and used uninitialised OpenCV flow parameters
* Added: CI builds and runs the unit tests in an Ubuntu 26.04 container

First usability fixes from the walkthrough in spec 003:

* Fixed: Rendering reported success when ffmpeg failed or the output folder did not exist. The output folder is now created, and errors (folder not writable, ffmpeg exit code and message) are shown in a dialog; `slowmoVideo render` exits with code 1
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
* Added: Image sequences can skip frames that already exist ("Skip existing frames", `slowmoVideo render --skip-existing`) (#47); the render progress shows the rate in frames per second
* Changed: A segment that becomes Bézier gets handles of a third of its length, so they can be dragged without Shift; "Reset handle" restores this
* Changed: Delete, unselect, insert tag and the Select/Move tools are in the Edit menu; render actions and project settings are in the Project menu; the View menu shows readable names and the new Node dock
* Changed: New projects render to `<project name>.mp4` and `<project name>-frames/` next to the project file instead of `~/Videos/rendered.mp4` (#189)
* Changed: Times in project files are stored with 15 significant digits instead of 6, so frame positions survive saving
* Fixed: After Save As, the window title and later saves use the new file (#135)
* Fixed: Axis end labels showed seconds with an "f" (frame) prefix
* Fixed: An invalid frame rate in a project file (e.g. `25` instead of `25/1`) crashed the command-line renderer; it now gives an error naming the element and value, and exits with code 1
* Fixed: A missing optical flow or an output time outside the curve ended rendering with a crash or an endless loop; it now stops with an error message

One application (spec 003, batch 1b):

* Changed: slowmoVideo is one program, `slowmoVideo` (#181). Without arguments it starts the GUI; `slowmoVideo render <project>` renders on the command line and `slowmoVideo flowedit [file]` opens the flow editor. `--help` lists the commands and options (#174)
* Removed: `slowmoUI`, `slowmoRenderer`, `slowmoFlowEdit`, `slowmoInterpolate`, `slowmoVideoInfo`, `slowmoVisualizeFlow` and `flowScripts/buildSlowmo.py`, without compatibility names
* Changed: `slowmoVideo render` uses the render settings saved in the project, like Project → Render in the GUI; options such as `--video`, `--images`, `--fps`, `--start`/`--end` and `--interpolation` override them for one run. The old single-dash options (`-target`, `-slowfactor`, …) are gone; `--input <video> --speed <factor>` renders a video without a project
* Fixed: Rendering a project on the command line extracts the source frames first, as the GUI does when it opens a project; before, it failed with "Could not write the frame" unless `-input` was given
* Changed: Ctrl+C stops a command-line render after the current frame (exit code 1); invalid arguments exit with code 2
* Added: Project → Flow Editor … opens the flow editor in its own window, so it can be placed on another screen (#190); File → Open starts in the project's cache folder
* Fixed: The flow editor loads the file given on the command line; its tool names are no longer cut off ("Smooth", "Pick vector", "Fill", with tooltips), and no "TextLabel" placeholder is shown
* Changed: The GUI language is chosen with `--language de` instead of `--de`; window titles end in "slowmoVideo"

Optical flow (spec 006, Step 0):

* Changed: Optical flow is computed with OpenCV's DIS (Dense Inverse Search). In a comparison on 200 fps footage it gave the best in-between frames and computes a 1080p flow in about 80 ms, 7× faster than Farneback and several hundred times faster than TV-L1
* Removed: The flow algorithms Farneback and Dual TV-L1, their settings, and the flow method choice in the preferences (including the OpenCL option, which was unavailable since OpenCV 4, #193)
* Removed: The external V3D flowBuilder (#166), its settings, `--v3d-lambda`, and `flowScripts/`. It was 14× slower than DIS and not better
* Changed: OpenCV's contrib module `optflow` is no longer needed to build
* Changed: Flow cached by earlier versions is not reused (new file names); it is computed again with DIS

Project ID and cache location (spec 005, batch 5a):

* Changed: Frames, flow and motion blur frames are no longer stored in `frames/`, `cache/` and `rendered/` next to the project file, but in `~/.cache/slowmoVideo`. Each project has an ID, so two projects in one folder never use each other's data (#189), and projects on the same video share its extracted frames. Moving a project file keeps its cache
* Added: Project settings → "Keep the cache next to the project file" puts the project's flow and motion blur frames in `<project name>.sVcache/`, for moving projects between machines; the existing cache is moved
* Changed: Save As gives the copy its own ID and a copy of the cache, so editing flow in the copy does not change the original
* Added: When a project folder still has `frames/`, `cache/` or `rendered/` from an older version, slowmoVideo says so once, shows their size and offers to delete them. Old caches are not reused
* Changed: Frames written for encoding a video are deleted after the video is encoded
* Changed: Project files are version 2.8

Decoding with libav (spec 004, batch 4a):

* Changed: Videos are decoded with the FFmpeg libraries (libavformat, libavcodec, libswscale) instead of extracting every frame as PNG with the `ffmpeg` program (#205, #118). Opening GX010353 (32 s at 200 fps) took several minutes and wrote gigabytes of PNG files; now the project is usable at once and nothing is extracted
* Added: While a project is open, a small preview video (proxy) of the source is made in the background, with progress in the status bar; frames that are not ready yet show "Preparing preview …". Image sequences get a proxy too. Index and proxy are kept in `~/.cache/slowmoVideo/sources/` and shared by all projects on the same source
* Changed: Building needs the FFmpeg development libraries ≥ 6.1 (`libavformat-dev`, `libavcodec-dev`, `libavutil-dev`, `libswscale-dev`)
* Added: Sources with a variable frame rate are detected; slowmoVideo says once per project that it uses their frames one after the other at the average rate
* Added: The rotation stored in phone videos is applied
* Changed: Rendering at original size decodes the frames it needs; frames that fall on a source frame are identical to the frames the `ffmpeg` program decodes
* Changed: A video that cannot be opened or decoded (damaged, truncated, not a video) gives a message naming the file and the libav error; `render` exits with code 1
* Added: CI builds and tests also with the oldest supported libraries (Ubuntu 24.04: ffmpeg 6.1, Qt 6.5)

Encoding with libav (spec 004, batch 4b):

* Changed: Videos are encoded with the FFmpeg libraries; slowmoVideo no longer runs the `ffmpeg` program and does not need it on the `PATH` (#205). Rendered frames go straight to the encoder instead of being written as PNG files first
* Added: Codec presets in the render dialog and `render --codec`: H.264 (default, CRF 18), HEVC (CRF 20), ProRes 422 HQ (10 bit) and FFV1 (lossless). H.264 and HEVC are 4:2:0, so they play everywhere; HEVC in MP4 plays on Apple devices (`hvc1`). Choosing a codec adapts the file extension (.mp4, .mov, .mkv)
* Added: Expert encoder options on top of a preset (e.g. `crf=16:preset=slow`), in the render dialog and as `render --codec-options`; invalid options are reported with the file and the FFmpeg error before rendering starts
* Changed: The output frame rate is exact (e.g. 30000/1001), and videos are tagged as BT.709
* Changed: A stopped or failed render leaves a playable video of the frames rendered so far
* Changed: Projects store the codec preset and options (`<videoCodec codec="h264" options=""/>`); codec names of older projects (`libx264`, `libx265`, `prores_ks`) are mapped to the presets, others become H.264
* Removed: The ffmpeg setting in the preferences and the "ffmpeg not found" question on the first start
* Changed: The AppImage contains the FFmpeg libraries of a shared FFmpeg-Builds build instead of the static `ffmpeg` program; `slowmoVideo` is its only program

Cache budgets and edited flow (spec 005, batch 5b):

* Changed: Decoded frames and optical flow are kept in a memory cache, by default 25 % of the RAM. Computed optical flow is no longer written to disk (a 1080p flow took 16.6 MB per frame pair; computing it again takes about 80 ms)
* Added: The disk cache (previews, frame indexes, motion blur frames, edited flow) has a budget, by default 20 GiB. When it is exceeded, the data of the least recently used other projects and sources is removed first; edited optical flow is never removed automatically (#169)
* Added: Project → Cache … shows the space used by the project, its source, all projects and the memory cache, with "Clear this project's cache" and "Clear all"; edited flow is only deleted after a separate question
* Added: Both budgets can be set in the preferences
* Added: Right-click on the curve → "Edit optical flow of source frames …" opens the flow of that frame pair in the flow editor. Saved edits are used for rendering at the frame size the flow was opened for, and are kept with the project
* Changed: Flow files (`.sVflow`) are written in version 2: half-precision values (half the size, at most 1/64 px difference), with a size and checksum header, written to a temporary file and then renamed. Version 1 files can still be read
* Fixed: A damaged or truncated flow file no longer stops rendering; slowmoVideo reports it with its frame pair, renames it to `.damaged` and uses the computed flow (#176)
* Changed: The H.264 preset uses 8 encoder threads; on many cores x264's default used about 1 GB more memory without rendering faster. `threads=…` in the encoder options overrides it

New interpolation core (spec 006, batch 6a):

* Changed: Three interpolation modes instead of seven: **Fast (optical flow)**, **Blend** and **Nearest frame**. Fast warps both frames along the optical flow (DIS) with OpenCV in floating point instead of pixel by pixel; rendering at 1080p with 8 output frames per source frame pair is 5.4× faster (3.5 → 18.6 frames/s on 16 cores). When each output frame needs a new frame pair (e.g. 12.5 % of 200 fps footage at 30 fps), computing the flow dominates and rendering is 2.4× faster
* Removed: the Forward, Forward (accurate), Two-way (fast), Two-way (accurate) and Bézier modes. Projects that use them render with Fast, "Linear" with Blend; project files store the mode by name (version 2.9)
* Changed: `render --interpolation` takes `fast`, `blend` or `nearest` (breaking)
* Changed: The interpolation code is a library without Qt (`src/interpolation`), for use in other programs later (#173)

Parallel rendering and motion blur (spec 006, batch 6b):

* Changed: Frames are rendered by several worker threads, by default one per CPU thread, and written in order; the output is the same, bit for bit, as with one worker (#184). `render --threads <n>` sets the number of workers. On 8 cores (16 threads) rendering 1080p at 12.5 % of 200 fps footage is 1.4–1.7× faster than with one worker, because the optical flow already used all cores before
* Changed: Motion blur (stacking) averages the interpolated frames in memory in floating point instead of writing and reading 8-bit frames in the cache; on the jump test clip it looks the same and is about 10× faster. No motion blur files are written to the disk cache any more
* Removed: The "Convolution" motion blur: it showed doubled, ghosted edges on fast motion. Projects that use it render with stacking; `render --motion-blur convolve` is no longer accepted
* Changed: Stopping a render no longer waits for the frames in progress: workers stop before computing more optical flow, and rendering ends within about 0.3 s (H.264 then takes up to 1 s more to encode the frames the encoder holds)
* Fixed: Stacked motion blur near the end of the source could ask for a position after the last frame and stop the render with an error

16 bit from source to output (spec 006, batch 6c):

* Changed: Frames stay at 16 bit per channel from decoding to the output; 10- and 12-bit sources keep their precision. A 10-bit gradient rendered to ProRes keeps its 877 luma levels instead of 256 (no new banding), also in interpolated frames (#188)
* Added: "HEVC/H.265 10 bit" video preset (`--codec hevc10`)
* Added: Image sequences can be written as 16-bit PNG or TIFF ("16 bit per channel" in the render dialog, `render --depth 16`); other formats stay 8 bit
* Fixed: Image sequences with a `.tif` pattern failed where Qt has no TIFF plugin; TIFF is now written with OpenCV
* Changed: Image sequence sources are read with OpenCV, so 16-bit PNG and TIFF sources keep their 16 bit
* Changed: Decoded frames take 1.5× the memory in the cache (16 instead of 8 bit per channel; the cache budget is unchanged)

Usability, batch 2 (spec 003):

* Fixed: Rendering an old project file (without a project ID) with `slowmoVideo render` used a new cache folder every time; until the project is saved, its ID is now derived from the path of the project file
* Fixed: The render preview no longer writes `/tmp/renderPreview.jpg`
* Changed: Cache sizes use binary units (MiB, GiB) everywhere; the disk budget in the preferences has one decimal
* Fixed: The shutter function dialog counted the last node as a segment ("Used: 4 times" for 3 segments); it now says "Used by 3 segments" and shows nothing for `<None>`
* Changed: A finished render says where the output was written; cancelling the render dialog no longer shows "Aborted by user"
* Added: The New Project dialog shows the duration of the video
* Fixed: When several render workers read the same damaged edited flow file, the warning appeared several times and the renamed `.damaged` file could be deleted
* Added: Shutter presets: Off, Film look (180°), Long exposure (360°) and Trail, each with a short description and a plot; the JavaScript editor is under "Advanced". Presets are stored as shutter functions, so older versions can open the projects
* Changed: The shutter function help says what the value means (times the render frame rate it is the blur length in source frames); the plot uses the project's frame rates instead of 24 fps
* Fixed: The shutter function plot could crash or hang the dialog
* Changed: The render dialog explains every option and marks the recommended ones; the Optical Flow tab is removed (nothing to set; the cache is under Project → Cache); "16 bit" is only enabled for PNG and TIFF patterns
* Changed: Preferences and project settings explain their options and defaults
* Added: Timeline preview (#177): Space or the Play button plays the curve from the playhead in real time at the render frame rate, with a playhead line on the canvas; clicking or dragging below the curve moves it. The source position of each frame is the same as when rendering
* Added: "Smooth preview" plays interpolated preview frames (Fast interpolation on the proxies, computed ahead in a background thread); frames that are not ready in time are shown without interpolation
* Fixed: A new or opened project clears the input, curve and render preview monitors, and a render preview of the previous project no longer appears or crashes
* Added: Video renders can be continued (#47). MP4 and MOV are written in fragments while rendering, so a crash or power loss leaves a file that plays up to the last two seconds; when the render ends (or is stopped) the file is copied into a regular MP4/MOV with the index at the start. If the curve and settings are unchanged, the render dialog offers to continue an interrupted render, and `slowmoVideo render --resume` does the same
* Changed: H.264 and HEVC renders have a keyframe at least every 2 s (closed groups of pictures), so that an interrupted render can be continued
* Fixed: A custom render section set in the render dialog was ignored; the whole curve was rendered
* Changed: libsvflow and the flow tools print nothing; filling gaps in a flow no longer prints two lines per pixel

Fixes from the first host test (spec 007):

* Fixed: `make appimage` failed in the unit tests (`libswresample.so.6` not found); the FFmpeg library path is now set before the tests run
* Fixed: The AppImage could not write TIFF image sequences (its OpenCV was built without TIFF)
* Fixed: Moving the mouse over the canvas no longer lags or blocks the window (#177). The monitors load their frames in a background thread, and only the newest frame under the mouse is loaded; the last 64 frames are kept in memory. Playback reads ahead in the same way
* Changed: Preview videos have a keyframe in every frame and an index per segment, so any frame is shown within a few milliseconds; they are about 1.7 times as large. Existing previews are built again once (cache folder `proxy2`)
* Fixed: "Preparing preview …" was small, showed no progress and stayed after the preview was ready. The monitors now show it at twice the font size with the progress in percent, and show the frame as soon as its part of the preview is ready, without moving the mouse; playback does the same
* Changed: Without a video, the monitors say "No video loaded. Create a new project to get started." instead of "Preparing preview …"
* Fixed: The help overlay on the canvas turned orange after moving the playhead
* Added: Shift+Space (View → Play from start, also in the toolbar) plays the curve from its first node; during playback it starts again from there
* Changed: The New Project dialog groups the project folder and file name under "Project" and the choice between video file and images under "Image Source"
* Added: File → Open Recent lists the last 10 projects, newest first (opened, saved or saved under a new name). Projects that no longer exist are marked and removed when chosen; "Clear Recent Projects" empties the list
* Changed: The translation files contain all new texts (to be translated)

Packaging (spec 002):

* Changed: The AppImage is built on Ubuntu 24.04 with Qt 6 and linuxdeploy, and runs on distributions with glibc 2.39 or newer (Ubuntu 24.04+, Debian 13+, Fedora 40+)
* Added: The AppImage bundles ffmpeg (static GPL build from FFmpeg-Builds); it is used unless another ffmpeg is selected in the preferences
* Fixed: The AppImage contains the flow editor (#190): `slowmoVideo.AppImage flowedit`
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
