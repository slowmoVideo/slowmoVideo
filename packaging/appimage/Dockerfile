# Build image for the slowmoVideo AppImage (spec 002).
#
# Ubuntu 24.04 is the base: the AppImage runs on distributions with glibc >= 2.39
# (Ubuntu 24.04+, Debian 13+, Fedora 40+). Qt comes from the official binaries via
# aqtinstall, because Ubuntu 24.04 ships Qt 6.4 only. OpenCV 4.6 with optflow comes from apt.
#
# Usage (from the repository root):
#   docker build -t slowmovideo-appimage packaging/appimage
#   docker run --rm --user "$(id -u):$(id -g)" \
#     -v "$PWD:/src:ro" -v "$PWD/dist:/out" slowmovideo-appimage

FROM ubuntu:24.04

ENV DEBIAN_FRONTEND=noninteractive \
    LANG=C.UTF-8

# Build tools, OpenCV, and the system libraries the Qt binaries and their xcb plugin need
RUN apt-get update && apt-get install -y --no-install-recommends \
        build-essential cmake ninja-build git pkg-config ca-certificates curl xz-utils file \
        python3 python3-venv \
        libopencv-dev libopencv-contrib-dev \
        libgl-dev libegl-dev libglib2.0-0t64 libfontconfig1 libfreetype6 libdbus-1-3 \
        libxkbcommon0 libxkbcommon-x11-0 libx11-xcb1 libxcb1 libxcb-cursor0 libxcb-icccm4 \
        libxcb-image0 libxcb-keysyms1 libxcb-randr0 libxcb-render-util0 libxcb-shape0 \
        libxcb-sync1 libxcb-xfixes0 libxcb-xinerama0 libxcb-xkb1 libxcb-glx0 \
        libwayland-client0 libwayland-cursor0 libwayland-egl1 \
    && rm -rf /var/lib/apt/lists/*

# Qt from the official binaries. The default package contains qtbase, qtdeclarative (Qml)
# and qttools (LinguistTools).
ARG QT_VERSION=6.10.2
ARG AQT_VERSION=3.3.0
RUN python3 -m venv /opt/aqt \
    && /opt/aqt/bin/pip install --no-cache-dir "aqtinstall==${AQT_VERSION}" \
    && /opt/aqt/bin/aqt install-qt linux desktop "${QT_VERSION}" linux_gcc_64 --outputdir /opt/Qt \
    && rm -rf /opt/aqt
ENV QT_DIR=/opt/Qt/${QT_VERSION}/gcc_64

# Packaging tools, pinned
ARG LINUXDEPLOY_URL=https://github.com/linuxdeploy/linuxdeploy/releases/download/1-alpha-20251107-1/linuxdeploy-x86_64.AppImage
ARG LINUXDEPLOY_SHA256=c20cd71e3a4e3b80c3483cef793cda3f4e990aca14014d23c544ca3ce1270b4d
ARG LINUXDEPLOY_QT_URL=https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/1-alpha-20250213-1/linuxdeploy-plugin-qt-x86_64.AppImage
ARG APPIMAGETOOL_URL=https://github.com/AppImage/appimagetool/releases/download/1.9.1/appimagetool-x86_64.AppImage
ARG APPIMAGETOOL_SHA256=ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0
RUN mkdir -p /opt/tools \
    && curl -fsSL -o /opt/tools/linuxdeploy-x86_64.AppImage "${LINUXDEPLOY_URL}" \
    && echo "${LINUXDEPLOY_SHA256}  /opt/tools/linuxdeploy-x86_64.AppImage" | sha256sum -c - \
    && curl -fsSL -o /opt/tools/linuxdeploy-plugin-qt-x86_64.AppImage "${LINUXDEPLOY_QT_URL}" \
    && curl -fsSL -o /opt/tools/appimagetool-x86_64.AppImage "${APPIMAGETOOL_URL}" \
    && echo "${APPIMAGETOOL_SHA256}  /opt/tools/appimagetool-x86_64.AppImage" | sha256sum -c - \
    && chmod +x /opt/tools/*.AppImage
ENV PATH=/opt/tools:${PATH} \
    APPIMAGE_EXTRACT_AND_RUN=1

# ffmpeg to bundle: static GPL build from FFmpeg-Builds (BtbN), pinned to a monthly autobuild.
# Its source is linked from usr/share/doc/ffmpeg/SOURCE.md in the AppImage.
ARG FFMPEG_RELEASE=autobuild-2026-11-30-12-45
ARG FFMPEG_ARCHIVE=ffmpeg-n8.1.3-1018-g945159fc5b-linux64-gpl-8.1
ARG FFMPEG_SHA256=3bd3f0fbc19de29dc1ab395ca8539cd4f202d6a95be6a7ff7a8e2ddb966f92da
RUN curl -fsSL -o /tmp/ffmpeg.tar.xz \
        "https://github.com/FFmpeg-Builds/FFmpeg-Builds/releases/download/${FFMPEG_RELEASE}/${FFMPEG_ARCHIVE}.tar.xz" \
    && echo "${FFMPEG_SHA256}  /tmp/ffmpeg.tar.xz" | sha256sum -c - \
    && mkdir -p /opt/ffmpeg \
    && tar -xJf /tmp/ffmpeg.tar.xz -C /opt/ffmpeg --strip-components=1 \
    && rm /tmp/ffmpeg.tar.xz \
    && printf '%s\n' "${FFMPEG_RELEASE}" "${FFMPEG_ARCHIVE}" > /opt/ffmpeg/BUILD_INFO

# The build script comes from the mounted source tree, so it matches the version being built.
CMD ["/bin/bash", "/src/packaging/appimage/build-appimage.sh"]
