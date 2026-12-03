# OpenCV 1: add the OpenCV library to an app, and look at video frames with it.
# Build it with ./build.sh in this folder, or by hand as in Foundations lesson 1.
ARG ARCH=aarch64
ARG SDK_VERSION=12.10.0
ARG UBUNTU_VERSION=24.04

FROM docker.io/axisecp/acap-native-sdk:${SDK_VERSION}-${ARCH}-ubuntu${UBUNTU_VERSION}
ARG ARCH

# 1. The SDK has no OpenCV, so build it: a fixed version, checked against its
#    checksum, with only the two parts the lessons use (core and imgproc).
#    It's built as a static library, which is linked into the app, and
#    installed in the SDK's sysroot, where pkg-config finds it.
#    Every lesson has this same step, so it's built once and then reused.
RUN apt-get update && \
    apt-get install -y --no-install-recommends cmake && \
    rm -rf /var/lib/apt/lists/*
ARG OPENCV_VERSION=4.11.0
ARG OPENCV_SHA256=9a7c11f924eff5f8d8070e297b322ee68b9227e003fd600d4b8122198091665f
WORKDIR /opt/build
RUN curl -fsSL -o opencv.tar.gz "https://github.com/opencv/opencv/archive/${OPENCV_VERSION}.tar.gz" && \
    echo "${OPENCV_SHA256}  opencv.tar.gz" | sha256sum -c - && \
    tar -xzf opencv.tar.gz && \
    rm opencv.tar.gz
RUN . /opt/axis/acapsdk/environment-setup* && \
    if [ "$ARCH" = armv7hf ]; then \
        toolchain=arm-gnueabi.toolchain.cmake; \
    else \
        toolchain=aarch64-gnu.toolchain.cmake; \
    fi && \
    cmake -S "opencv-${OPENCV_VERSION}" -B opencv-build \
        -D CMAKE_TOOLCHAIN_FILE="$PWD/opencv-${OPENCV_VERSION}/platforms/linux/$toolchain" \
        -D CMAKE_C_COMPILER="${CC%-gcc*}-gcc" -D CMAKE_C_FLAGS="${CC#*-gcc}" \
        -D CMAKE_CXX_COMPILER="${CXX%-g++*}-g++" -D CMAKE_CXX_FLAGS="${CXX#*-g++}" \
        -D CMAKE_INSTALL_PREFIX="$SDKTARGETSYSROOT/usr" -D CMAKE_BUILD_TYPE=Release \
        -D BUILD_LIST=core,imgproc -D BUILD_SHARED_LIBS=OFF -D OPENCV_GENERATE_PKGCONFIG=ON \
        -D BUILD_TESTS=OFF -D BUILD_PERF_TESTS=OFF -D BUILD_EXAMPLES=OFF -D BUILD_opencv_apps=OFF \
        -D WITH_CAROTENE=OFF -D WITH_IPP=OFF -D WITH_ITT=OFF -D WITH_OPENCL=OFF \
        -D WITH_JPEG=OFF -D WITH_PNG=OFF -D WITH_TIFF=OFF -D WITH_WEBP=OFF -D WITH_OPENJPEG=OFF \
        -D WITH_OPENEXR=OFF -D WITH_FFMPEG=OFF -D WITH_GSTREAMER=OFF -D WITH_GTK=OFF \
        -D WITH_V4L=OFF -D WITH_PROTOBUF=OFF -D WITH_ADE=OFF && \
    cmake --build opencv-build -j "$(nproc)" && \
    cmake --install opencv-build

# 2. Build the app, as in every lesson. OpenCV's license goes into the package.
WORKDIR /opt/app
COPY app/ ./
RUN cp "/opt/build/opencv-${OPENCV_VERSION}/LICENSE" LICENSE-opencv.txt
# The manifest has placeholder vendor details. Set your own with
# VENDOR="Your Company" VENDOR_ID=<your Developer Mode vendorId> ./build.sh
ARG VENDOR
ARG VENDOR_ID
RUN if [ -n "$VENDOR" ]; then \
        jq --arg v "$VENDOR" '.acapPackageConf.setup.vendor = $v' manifest.json > m.tmp && mv m.tmp manifest.json; \
    fi && \
    if [ -n "$VENDOR_ID" ]; then \
        jq --arg id "$VENDOR_ID" '.acapPackageConf.setup.vendorId = $id' manifest.json > m.tmp && mv m.tmp manifest.json; \
    fi
RUN . /opt/axis/acapsdk/environment-setup* && acap-build . -a LICENSE-opencv.txt
