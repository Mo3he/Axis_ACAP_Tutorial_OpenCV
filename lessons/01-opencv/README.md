---
title: Add OpenCV
summary: Build the OpenCV library for the camera, link it into an app, and use it on live video frames. Everything after this builds on it.
time: 30 to 60 minutes
needs: Foundations lessons 0 to 3
code: yes
---

# Lesson 1: Add OpenCV

## What you'll learn

- How to build **OpenCV** for the camera, and link it into your app
- How to hand a video frame to OpenCV **without copying** it
- What the first OpenCV tools are: color conversion, averages and edges
- What **C++** you need to use OpenCV

## The idea

[OpenCV](https://opencv.org/) is the most widely used library for computer vision. It has thousands of ready-made tools: color conversion, filters, edges, shapes, measurements. With it, a camera can check a warning light, read a dial or watch a shelf, all without an AI model, in a few milliseconds per frame on the camera's own processor.

The SDK doesn't include OpenCV, so this lesson builds it. Then the app reads small video frames, five a second, and once a second logs what OpenCV measures:

| Number | What it is |
| --- | --- |
| **brightness** | The average of the gray picture: 0 is black, 255 is white |
| **center** | The average color of a small square in the middle of the picture |
| **edges** | How much of the picture is edges: the outlines of things |

![Inside the camera: 1, once a second the app, ocv_hello, takes one of the 640x360 NV12 frames VDO sends five times a second, and wraps it in cv::Mat images without copying it: gray from the Y plane and uv from the UV plane. 2, OpenCV measures the brightness with cv::mean of the gray image, the color of the middle square after cvtColorTwoPlane, and the edges with cv::Canny. 3, the app writes the three numbers to the app log.](images/how-it-works.webp)

## Build, install and run

This track builds on the [ACAP Foundations](https://axis.mohome.net/Axis_ACAP_Tutorials/): do lessons 0 to 3 there first. They set up Docker or Podman, `camera.env` and `cam.sh`, and teach settings and events. The frames come from VDO, the camera's video API; [computer vision lesson 1](https://axis.mohome.net/Axis_ACAP_Tutorial_CV/01-frames/) explains VDO in detail, but you don't need it for this track.

Open a terminal and load your camera settings, so `cam.sh` works. This is the `camera.env` you made in Foundations lesson 0; change the path if you keep it somewhere else:

```sh
. ~/acap/Axis_ACAP_Tutorials/camera.env
```

Then get this track's code next to the Foundations, in `~/acap`, and build the lesson:

<!-- tabs:install -->
### cam.sh

```sh
cd ~/acap
git clone https://github.com/Mo3he/Axis_ACAP_Tutorial_OpenCV.git
cd Axis_ACAP_Tutorial_OpenCV/lessons/01-opencv
./build.sh
cam.sh install build/OpenCV_1_Hello_1_0_3_aarch64.eap
cam.sh start ocv_hello
cam.sh follow ocv_hello
```

`cam.sh follow` keeps printing new log lines until you press Ctrl+C.

### curl

```sh
cd ~/acap
git clone https://github.com/Mo3he/Axis_ACAP_Tutorial_OpenCV.git
cd Axis_ACAP_Tutorial_OpenCV/lessons/01-opencv
./build.sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" -F packfil=@build/OpenCV_1_Hello_1_0_3_aarch64.eap \
  "http://$CAM/axis-cgi/applications/upload.cgi"
curl --anyauth -u "$CAM_USER:$CAM_PASS" \
  "http://$CAM/axis-cgi/applications/control.cgi?action=start&package=ocv_hello"
# cam.sh follow repeats this every 2 seconds and prints only new lines
curl -s --anyauth -u "$CAM_USER:$CAM_PASS" \
  "http://$CAM/axis-cgi/admin/systemlog.cgi" | grep -i ocv_hello
```
<!-- /tabs -->

The first build takes a few minutes longer than usual: it downloads and compiles OpenCV. Later builds, of every lesson in this track, reuse that step.

## What you should see

```text
ocv_hello[1193875]: OpenCV 4.11.0
ocv_hello[1193875]: The camera lists no 16:9 size from 640x360; asking for 640x360
ocv_hello[1193875]: Frames: 640x360 NV12, row pitch 640
ocv_hello[1193875]: brightness  77   center #bb007f (R 187 G   0 B 127)   edges  2.2%   [8.4 ms]
ocv_hello[1193875]: brightness  77   center #bb007e (R 187 G   0 B 126)   edges  2.2%   [4.8 ms]
```

Hold something colorful in front of the middle of the picture: the center color changes. Cover the lens: brightness and edges drop to almost 0. The time in brackets is how long OpenCV took for all three measurements: a few milliseconds. The app asks for the smallest frame size the camera offers from 640x360, in 16:9. If the camera lists no 16:9 size, as in the log above, it asks for 640x360 itself. Some cameras offer nothing smaller than 1920x1080, and there the measurements take longer, about 40 ms.

## How the build works: adding OpenCV

Open the [`Dockerfile`](Dockerfile). Like [IoT lesson 2](https://axis.mohome.net/Axis_ACAP_Tutorial_IoT/02-mqtt-client/), it has two parts: the library, then the app as usual. If you've done that lesson, this will look familiar. The snippets below are shortened: `...` marks lines left out.

### 1. Get the source, and check it

```dockerfile
ARG OPENCV_VERSION=4.11.0
ARG OPENCV_SHA256=9a7c11f924eff5f8d8070e297b322ee68b9227e003fd600d4b8122198091665f
RUN curl -fsSL -o opencv.tar.gz "https://github.com/opencv/opencv/archive/$OPENCV_VERSION.tar.gz" && \
    echo "$OPENCV_SHA256  opencv.tar.gz" | sha256sum -c - && \
    ...
```

A fixed version, and its **checksum**: `sha256sum -c` stops the build if the download isn't exactly the file it should be.

### 2. Build it for the camera

```dockerfile
cmake -S "opencv-$OPENCV_VERSION" -B opencv-build \
    -D CMAKE_TOOLCHAIN_FILE=".../platforms/linux/$toolchain" \
    -D CMAKE_C_COMPILER="${CC%-gcc*}-gcc" -D CMAKE_C_FLAGS="${CC#*-gcc}" \
    -D CMAKE_CXX_COMPILER="${CXX%-g++*}-g++" -D CMAKE_CXX_FLAGS="${CXX#*-g++}" \
    -D CMAKE_INSTALL_PREFIX="$SDKTARGETSYSROOT/usr" \
    -D BUILD_LIST=core,imgproc -D BUILD_SHARED_LIBS=OFF -D OPENCV_GENERATE_PKGCONFIG=ON \
    ...
```

You don't need to change this. Read it to see what the build does.

- The SDK's compiler builds OpenCV for the camera's processor (**cross-compiling**), and the **toolchain file**, which comes with OpenCV, tells it which processor: `aarch64` or `armv7hf`.
- `BUILD_LIST=core,imgproc` builds only the two parts the lessons use: the image type and image processing. All of OpenCV takes much longer to build and is much bigger.
- `BUILD_SHARED_LIBS=OFF` builds **static** libraries. They're copied into the app when it's linked, so the app is one file, and nothing extra goes onto the camera.
- The `WITH_...=OFF` lines leave out what a camera app doesn't need: reading image files, video files, windows, and so on.
- OpenCV is installed into the SDK's **sysroot**, the copy of the camera's files the compiler builds against, with a `pkg-config` file. So the app finds it just like the SDK's own libraries.

### 3. Use it

The app's [`Makefile`](app/Makefile):

```make
CXXFLAGS += -Wall -Wextra -Werror $(shell pkg-config --cflags opencv4 $(PKGS))
LDLIBS += $(shell pkg-config --static --libs opencv4) $(shell pkg-config --libs $(PKGS))
```

OpenCV is a C++ library, so the app is C++ (`main.cpp`), built with the C++ compiler, `$CXX`. `pkg-config --static` lists everything a static OpenCV needs to link.

### 4. Ship its license

```dockerfile
RUN src="/opt/build/opencv-$OPENCV_VERSION" && \
    { cat LICENSE; \
      printf '\n\n==== Third-party software in this package ====\n\n'; \
      ...
      cat "$src/COPYRIGHT"; echo; cat "$src/LICENSE"; \
      ...
      cat "$src/3rdparty/zlib/LICENSE"; } > LICENSE.full && \
    mv LICENSE.full LICENSE
```

OpenCV is free to use under the Apache 2.0 license, which must go along with it, with OpenCV's copyright lines. OpenCV also built a small compression library, zlib, into the app, which has its own license.

The camera shows one license per app: the package's `LICENSE` file, under **Apps -> (app) -> About**. So the build adds a "third-party software" part to it, after your own license: what's included, where its source is, and the full license texts, read from the source that was built. Your `app/LICENSE` stays as it is. Do the same for every library or model you put in a package.

## How the code works

Open [`app/main.cpp`](app/main.cpp). Getting frames from VDO is the same as in C. Four C++ things are new:

- OpenCV's names start with `cv::`, such as `cv::Mat` and `cv::mean`.
- **Images free themselves.** A `cv::Mat` releases its memory when it goes out of scope, at the closing `}` of its block. There's no `free()` to forget.
- `cv::Scalar` holds up to four numbers, such as the blue, green and red of a color.
- C++ has its own `bool`, with `true` and `false`. The lessons use it, and `int` and `double`, like OpenCV does. They use GLib's types, such as `gchar` and `gboolean`, only where a GLib or ACAP function asks for them. The two booleans aren't the same: `gboolean` is a whole `int`, and C++'s `bool` a single byte.

**Which size.** `choose_size()` asks VDO which frame sizes the camera offers, in NV12 and 16:9, and takes the smallest from 640x360. Asked for a size it doesn't offer, a camera may give a much bigger one, which takes longer to look at. The other lessons in this track do the same.

### 1. A frame as an OpenCV image

```cpp
cv::Mat gray(height, width, CV_8UC1, data, pitch);
cv::Mat uv(height / 2, width / 2, CV_8UC2, data + (size_t)pitch * height, pitch);
```

`cv::Mat` is OpenCV's image. Made from a pointer, it uses that memory as it is: **nothing is copied**. An NV12 frame is two parts, called **planes**, one after the other, each with the same **row pitch** (the bytes from the start of one row to the next):

| Plane | Size | Holds | Mat type |
| --- | --- | --- | --- |
| **Y** | width x height | Brightness, one byte per pixel: a gray picture | `CV_8UC1`: 8 bits, 1 channel |
| **UV** | half the width and height | Color: a U and a V byte for each 2x2 block of pixels | `CV_8UC2`: 8 bits, 2 channels |

So the Y plane alone is already a gray image, which is all many vision tasks need.

### 2. Color

```cpp
cv::Mat bgr;
cv::cvtColorTwoPlane(gray, uv, bgr, cv::COLOR_YUV2BGR_NV12);
```

`cvtColorTwoPlane` turns the two planes into a color image, with three bytes per pixel. OpenCV keeps the colors in the order **blue, green, red** (BGR), so `color[2]` is red.

### 3. Measure

```cpp
double brightness = cv::mean(gray)[0];
cv::Rect middle(width / 2 - 20, height / 2 - 20, 40, 40);
cv::Scalar color = cv::mean(bgr(middle));
```

`cv::mean` averages every pixel. `bgr(middle)` is a **view** of a rectangle of the image, again without copying, so `cv::mean` only looks at that part.

```cpp
cv::Canny(gray, edges, 50, 150);
double edge_percent = 100.0 * cv::countNonZero(edges) / (width * height);
```

**Canny** finds edges: it makes a new image that is white where the brightness changes sharply, and black elsewhere. `countNonZero` counts the white pixels. A blurry, dark or covered picture has few edges; a sharp, busy one has many.

## Try it yourself

1. **Every frame.** Measure all five frames a second instead of one, and log only once a second. How long does it take per frame?
2. **Sharper or not.** Change Canny's two thresholds, `50` and `150`. Lower numbers find weaker edges. Point the camera at something plain, then something busy.
3. **Gray is enough.** Log the brightness of the middle square from `gray` too. Compare it with the color.
4. **Bigger.** Ask for 1280x720 frames. How does the time in brackets change?

## Build it yourself

Would you rather write the code than read it? The `exercise` folder is this lesson's app with the important pieces taken out, and a `TODO` comment where each one was. Fill them in, with *How the code works* above as your guide, then build and install it as before:

```sh
cd ~/acap/Axis_ACAP_Tutorial_OpenCV/lessons/01-opencv/exercise
./build.sh
```

<!-- exercise-steps -->

1. `app/Makefile`: Link OpenCV: add $(shell pkg-config --static --libs opencv4) before the other libraries. --static asks for everything a static OpenCV needs.

   <details><summary>Hint</summary>

   CXXFLAGS above already asks pkg-config for OpenCV's headers (--cflags opencv4). The libraries come from --libs, and the order matters: OpenCV first, then what it needs.

   </details>

2. `app/main.cpp`: Wrap the frame in two cv::Mat without copying it: gray, the Y plane, one byte per pixel (CV_8UC1); and uv, half as wide and high, two bytes per pixel (CV_8UC2), starting pitch * height bytes into data. In both, each row is pitch bytes long.

   <details><summary>Hint</summary>

   cv::Mat(rows, cols, type, data, step): rows come first, and step is the row pitch in bytes. Cast to size_t before multiplying pitch by height.

   </details>

3. `app/main.cpp`: Turn the two planes into one color image in bgr with cv::cvtColorTwoPlane() and the conversion cv::COLOR_YUV2BGR_NV12.

   <details><summary>Hint</summary>

   The arguments are the Y plane, the UV plane, the result and the conversion. OpenCV makes bgr the right size itself.

   </details>

4. `app/main.cpp`: The brightness: the average of the gray image, with cv::mean().

   <details><summary>Hint</summary>

   cv::mean() returns a cv::Scalar, one average per channel. gray has one channel: [0].

   </details>

5. `app/main.cpp`: The color in the middle: a cv::Rect of 40 by 40 pixels around the center of the picture, and cv::mean() of that part of bgr.

   <details><summary>Hint</summary>

   cv::Rect(x, y, width, height) starts at its top-left corner. bgr(rect) is a view of that part of the image, not a copy.

   </details>

6. `app/main.cpp`: Mark the edges of gray in edges with cv::Canny(), with the thresholds 50 and 150.

   <details><summary>Hint</summary>

   Canny works on a gray image and writes white (255) where it finds an edge; cv::countNonZero() on the next line counts them.

   </details>

<!-- /exercise-steps -->

TODO 1 is in the Makefile. Until it's done, the build ends with `undefined reference` errors for OpenCV, such as `cv::Mat::~Mat()`. After that the app runs, but every line reads brightness 0, center #000000 and edges 0.0%. Until TODOs 2 to 6 are done, OpenCV gets empty images and measures nothing. Stuck? Open a step's hint above, or run `./check.sh` in the `exercise` folder: it shows only the lines where your files differ from the lesson's. The finished code is in [`app/`](app/).

## Build it with AI

An AI assistant can explain this app, change it, and help when something breaks. [Foundations lesson 6](https://axis.mohome.net/Axis_ACAP_Tutorials/06-ai/) sets up VS Code with GitHub Copilot for these repositories and shows how to review what it does; the prompts work in other AI assistants too. Try the *Change it* exercise below yourself first, then with the assistant, and compare.

**Understand it.** In **Ask** mode:

```text
Explain how lessons/01-opencv/app/main.cpp turns a VDO frame into OpenCV images without copying it, and what cvtColorTwoPlane does.
```

**Change it.** This is exercise 3 from *Try it yourself*. In **Agent** mode:

```text
In lessons/01-opencv, also log the average brightness of the middle square, measured on the gray image. Then build the lesson with ./build.sh and fix any errors.
```

**Check its work** before you keep it:

- It measures `gray(middle)`, a view of the gray image, without copying or converting anything new.
- The new number is close to the average of the center's red, green and blue.

**When it goes wrong**, paste the exact lines, not a description of them:

```text
The build fails with this error:
<paste the error lines>
```

> [!NOTE]
> **What we saw.** Copilot measured `gray(middle)` as asked, logged it next to the center color, and the build passed. It also renamed *center* to *middle* in the comment at the top of the file, which nobody asked for.

## If something goes wrong

<details>
<summary>The build fails while compiling OpenCV</summary>

The download may have failed, or the checksum didn't match: check your internet connection and try again. If you changed `OPENCV_VERSION`, change `OPENCV_SHA256` to that version's checksum too.

</details>

<details>
<summary><code>Could not create the VDO stream</code></summary>

Check that the manifest asks for the `video` group: without it, the app isn't allowed to read video.

</details>

## Axis's examples

Axis's own example code for the same thing, to compare with:

- [`using-opencv`](https://github.com/AxisCommunications/acap-native-sdk-examples/tree/main/using-opencv): building OpenCV and filtering frames with it.

## Next

The app sees colors. In [lesson 2](../02-color/README.md) it checks the color of an area you pick on its own settings page, and sends an event when it changes.
