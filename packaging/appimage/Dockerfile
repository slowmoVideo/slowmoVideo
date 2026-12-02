# Build image for the slowmoVideo AppImage (spec 002).
#
# Ubuntu 24.04 is the base: the AppImage runs on distributions with glibc >= 2.39
# (Ubuntu 24.04+, Debian 13+, Fedora 40+). Qt comes from the official binaries via
# aqtinstall, because Ubuntu 24.04 ships Qt 6.4 only. OpenCV is built from source with only
# the modules slowmoVideo needs; Ubuntu's build pulls in GDAL, poppler, HDF5, database clients
# etc. (about 115 MB more in the AppImage).
#
# Usage (from the repository root):
#   docker build -t slowmovideo-appimage packaging/appimage
#   docker run --rm --user "$(id -u):$(id -g)" \
#     -v "$PWD:/src:ro" -v "$PWD/dist:/out" slowmovideo-appimage

FROM ubuntu:24.04

ENV DEBIAN_FRONTEND=noninteractive \
    LANG=C.UTF-8

# Build tools, OpenCV's dependencies, and the system libraries the Qt binaries and their xcb
# plugin need
RUN apt-get update && apt-get install -y --no-install-recommends \
        build-essential cmake ninja-build git pkg-config ca-certificates curl xz-utils file \
        python3 python3-venv \
        libpng-dev libjpeg-turbo8-dev zlib1g-dev libtbb-dev \
        libgl-dev libegl-dev libglib2.0-0t64 libfontconfig1 libfreetype6 libdbus-1-3 \
        libxkbcommon0 libxkbcommon-x11-0 libx11-xcb1 libxcb1 libxcb-cursor0 libxcb-icccm4 \
        libxcb-image0 libxcb-keysyms1 libxcb-randr0 libxcb-render-util0 libxcb-shape0 \
        libxcb-sync1 libxcb-xfixes0 libxcb-xinerama0 libxcb-xkb1 libxcb-glx0 \
        libwayland-client0 libwayland-cursor0 libwayland-egl1 \
    && rm -rf /var/lib/apt/lists/*

# OpenCV with the modules slowmoVideo uses (core, imgproc, imgcodecs, video, optflow) and their
# dependencies. imgcodecs reads what Qt reads (PNG, JPEG, BMP, PNM): image-sequence projects pass
# the original files to cv::imread. TBB as parallel framework (pthreads was 3 % slower).
ARG OPENCV_VERSION=4.14.0
ARG OPENCV_SHA256=ee8fb9b30eb60850431b4656447080e3737b56e45719c92b67f245950609f86e
ARG OPENCV_CONTRIB_SHA256=4f17abd1bc7f88e19c3380c8de7cbf2d863aced5b5ee8d8934cc7902b67d42c9
RUN cd /tmp \
    && curl -fsSL -o opencv.tar.gz "https://github.com/opencv/opencv/archive/refs/tags/${OPENCV_VERSION}.tar.gz" \
    && curl -fsSL -o opencv_contrib.tar.gz "https://github.com/opencv/opencv_contrib/archive/refs/tags/${OPENCV_VERSION}.tar.gz" \
    && echo "${OPENCV_SHA256}  opencv.tar.gz" | sha256sum -c - \
    && echo "${OPENCV_CONTRIB_SHA256}  opencv_contrib.tar.gz" | sha256sum -c - \
    && tar -xzf opencv.tar.gz && tar -xzf opencv_contrib.tar.gz \
    && cmake -S "opencv-${OPENCV_VERSION}" -B opencv-build -G Ninja \
        -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr/local \
        -DOPENCV_EXTRA_MODULES_PATH="/tmp/opencv_contrib-${OPENCV_VERSION}/modules" \
        -DBUILD_LIST=core,imgproc,imgcodecs,video,calib3d,features2d,flann,ximgproc,optflow \
        -DBUILD_TESTS=OFF -DBUILD_PERF_TESTS=OFF -DBUILD_EXAMPLES=OFF -DBUILD_opencv_apps=OFF \
        -DBUILD_DOCS=OFF -DBUILD_JAVA=OFF -DBUILD_opencv_python3=OFF -DOPENCV_GENERATE_PKGCONFIG=OFF \
        -DWITH_PNG=ON -DBUILD_PNG=OFF -DWITH_JPEG=ON -DBUILD_JPEG=OFF -DWITH_IMGCODEC_PXM=ON \
        -DWITH_TIFF=OFF -DWITH_WEBP=OFF -DWITH_OPENJPEG=OFF -DWITH_JASPER=OFF -DWITH_OPENEXR=OFF \
        -DWITH_IMGCODEC_HDR=OFF -DWITH_IMGCODEC_SUNRASTER=OFF -DWITH_IMGCODEC_PFM=OFF \
        -DWITH_AVIF=OFF -DWITH_JPEGXL=OFF -DWITH_SPNG=OFF \
        -DWITH_GDAL=OFF -DWITH_GDCM=OFF -DWITH_FFMPEG=OFF -DWITH_GSTREAMER=OFF -DWITH_V4L=OFF \
        -DWITH_GTK=OFF -DWITH_QT=OFF -DWITH_VTK=OFF -DWITH_OPENGL=OFF -DWITH_PROTOBUF=OFF \
        -DWITH_EIGEN=OFF -DWITH_LAPACK=OFF -DWITH_OPENMP=OFF -DWITH_VA=OFF -DWITH_VA_INTEL=OFF \
        -DWITH_1394=OFF -DWITH_CUDA=OFF -DWITH_TBB=ON -DWITH_IPP=ON -DWITH_OPENCL=ON \
    && cmake --build opencv-build && cmake --install opencv-build && ldconfig \
    && rm -rf /tmp/opencv*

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
