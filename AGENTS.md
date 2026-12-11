# Instructions for AI assistants

This repository is the OpenCV track of a beginner tutorial for ACAP, the app platform of Axis network cameras. Each folder in `lessons/` is one complete app with a lesson text (`README.md`). The reader has done the Foundations lessons (<https://github.com/Mo3he/Axis_ACAP_Tutorials>) but is often new to C, C++ and image processing: explain what you change, keep code simple, and keep the style of the existing lesson code.

Foundations lesson 6 (<https://axis.mohome.net/Axis_ACAP_Tutorials/06-ai/>) explains this file to readers.

## This track

- The apps are **C++** (`main.cpp`), because OpenCV is a C++ library, built with `$CXX`. Keep them C-like, as the lessons are: GLib and the ACAP APIs as in C, OpenCV's `cv::` types and functions, no classes of your own, no exceptions. Use GLib types (`gchar`, `gboolean`, `guint`) only where a GLib or ACAP function asks for them, and `int`, `double` and `bool` elsewhere; never pass a C++ `bool*` where an API wants a `gboolean*`.
- OpenCV 4.11 is built in each lesson's `Dockerfile`, with only the `core` and `imgproc` modules, as a static library, and linked through `pkg-config --static opencv4`. Functions from other modules (`imgcodecs`, `highgui`, `videoio`, `dnn`, ...) aren't available: don't use them without adding the module to `BUILD_LIST` in every lesson's `Dockerfile`. OpenCV's headers are not in `.sdk/`; check functions in the OpenCV 4.11 documentation, <https://docs.opencv.org/4.11.0/>.
- Frames come from VDO as NV12. The lessons wrap the Y plane (`CV_8UC1`) and the UV plane (`CV_8UC2`, at `data + pitch * height`) in `cv::Mat` without copying, with the row pitch as the step, and use `cv::cvtColorTwoPlane()` for color. A `cv::Mat` made from a VDO buffer is only valid until the buffer is given back: copy it (`copyTo`) to keep it.
- Like the computer vision track, the apps run a `while (running)` frame loop instead of a `GMainLoop`, quit through `signal()` handlers, and keep their settings in `settings_now`, filled by `watch_setting()` at the start and by settings callbacks after that; read them with `get_setting()` and save with `save_setting()`. Never call `ax_parameter_get()` in the frame loop: right after several settings are saved at once it can block for a minute, and the app sees no frames meanwhile. They run `g_main_context_iteration(NULL, FALSE)` after each frame, for the settings callbacks and axevent. Don't block the loop for longer than a frame.
- So, in *How the apps are written* below, read `main.cpp` for `main.c`, and skip what is said there about a `GMainLoop`, `g_timeout_add_seconds()`, `g_unix_signal_add()`, settings callbacks and `g_idle_add()`: these apps don't use them.
- Lessons 2 to 4 have a settings page (`app/html/index.html`) that uses only the camera's own APIs: `image.cgi`, `param.cgi` and `systemlog.cgi`. The app has no web server. Positions are saved in percent of the picture. The app saves `FrameSize` itself, and changing `Camera` makes it exit so the camera restarts it.

## How the apps are built

- Apps are cross-compiled inside the ACAP Native SDK container image, `axisecp/acap-native-sdk:12.10.0-<arch>-ubuntu24.04`. Nothing is compiled on the host. Don't suggest installing a compiler, the SDK or libraries on the computer.
- Build a lesson with `./build.sh` in its folder. It runs the lesson's `Dockerfile` with Docker or Podman and leaves the package (`*.eap`) in `build/`. `ARCH=armv7hf ./build.sh` builds for older 32-bit cameras.
- Each `app/` folder has `manifest.json` (schema 2.0.0), `Makefile`, `LICENSE` and the C code. The `Makefile` lists the libraries in `PKGS` and gets their flags from `pkg-config`. Add a library there, by its pkg-config name, when the code needs it.
- The code is compiled with `-Wall -Wextra -Werror`: every warning stops the build. Fix warnings; don't remove the flags.
- When you change a lesson, build it and read the compiler output. A change isn't done until `./build.sh` succeeds.

## The real APIs are in `.sdk/`

- `tools/sdk-headers.sh` copies the SDK's header files into `.sdk/<arch>/include/`. If `.sdk/` is missing, ask the reader to run it.
- **Before you use an ACAP function, look up its declaration in `.sdk/aarch64/include/` and use that exact signature.** Don't guess names or arguments from memory or from other SDK versions: ACAP APIs have changed between versions, and a made-up function only fails when the reader builds.
- Where the APIs used here live. Include them the way the lessons do, for example `#include <axsdk/axparameter.h>`; the table shows where the declarations are:

| API | Header in `.sdk/aarch64/include/` | Used for |
| --- | --- | --- |
| axparameter | `axsdk/ax_parameter/ax_parameter.h` | the app's settings |
| axevent | `axsdk/axevent/` | sending and receiving camera events |
| VDO | `vdo/vdo-stream.h`, `vdo/vdo-buffer.h`, `vdo/vdo-frame.h` | video frames |
| larod | `larod.h` | running models on the AI accelerator |
| Axoverlay 2 | `axoverlay2.h` | drawing overlays on the video (ARTPEC-7, -8, -9 only) |
| bbox | `bbox.h` | drawing boxes on the video |
| GLib, GIO | `glib-2.0/` | main loop, timers, strings, HTTP server |
| Jansson | `jansson.h` | JSON |
| Paho MQTT | `MQTTClient.h` | MQTT (the library itself is built in the lesson's `Dockerfile`) |

- Official documentation: <https://developer.axis.com/acap/>, the API reference at <https://developer.axis.com/acap/api/native-sdk-api/>, the manifest at <https://developer.axis.com/acap/develop/manifest-schemas/>, and the examples at <https://github.com/AxisCommunications/acap-native-sdk-examples>.

## How the apps are written

- One `main.c` per app, plain C with GLib. A `GMainLoop` runs the app; timers use `g_timeout_add_seconds()`; `SIGTERM` and `SIGINT` quit the loop through `g_unix_signal_add()`.
- Logging is `syslog()`. The camera's system log keeps `LOG_INFO` and more important messages, and leaves out `LOG_DEBUG`, even when the app sends it with `setlogmask()` (Foundations lesson 5).
- Settings are declared in `manifest.json` under `paramConfig` and read with axparameter. Never call `ax_parameter_*` from inside a parameter callback: that deadlocks. A callback only logs the change and schedules the real work on the main loop with `g_timeout_add()`, 300 ms later, as lesson 2 does; an `apply_pending` flag makes sure several changes at once are applied together, once.
- Check every return value and every `GError`, log a clear message, and free what you allocate. Long-running work must not block the main loop.
- Leave `version` and `appName` in `manifest.json` as they are, unless the reader asks. The lesson text installs the package by its file name, which contains the version, and a new `appName` installs a second app next to the old one.
- Keep the comments short and for beginners, like the existing ones.

## Keep a change small

The reader is following a lesson, and compares your change with the lesson text.

- Change the app: the files in `app/`, and the `Makefile` or `Dockerfile` when needed. Don't edit `README.md`, the exercises, images or other lessons unless the reader asks.
- Don't change behavior that wasn't asked for, such as how often the app logs, what it logs, thresholds or features. If the request needs such a change, say so.
- Keep the comments that explain the code. Update a comment only where the code it describes has changed.
- Never write example log lines or output you haven't seen. To show the result, ask the reader to run the app and paste its log.

## Running on the camera

- `tools/cam.sh` talks to the camera with curl: `cam.sh install build/*.eap`, `cam.sh start <appName>`, `cam.sh logs <appName>`, `cam.sh set <appName> <setting> <value>`. `cam.sh help` lists everything.
- `cam.sh` reads the camera's address and login from environment variables, which the reader keeps in `~/acap/Axis_ACAP_Tutorials/camera.env`. **Never open, print or copy `camera.env`, and never put a camera password in code, a command or a file.**
- `camera.env` also sets `VENDOR` and `VENDOR_ID`, which `build.sh` writes into the package. In a terminal that hasn't loaded it, `./build.sh` still works, but the package has the placeholder vendorId `0000000000`, and the camera refuses to replace an installed copy (error 27) or, on AXIS OS 13, to install it at all (error 53). So use `./build.sh` to check that the code compiles, and let the reader install with the VS Code task **ACAP: build, install and start this lesson**, which loads `camera.env` first.
- After a change, the check is: build, install, start, then read the log with `cam.sh logs <appName>`. Ask the reader to paste the log lines if you can't run the commands yourself.
- `cam.sh` prints the curl command for each request; the lessons show both.

## Editing the lesson texts

Only when the reader asks for it:

- American English, sentence-case headings, no em dashes, `->` for menu paths such as **System -> Plain config**.
- Say **Axis device** for Axis hardware in general; say *camera* only where a camera is meant (video, or the reader's own test camera). Never rename what real output or a screenshot shows.
- Shell (scripts and shell blocks): `"$FOO"`, not `"${FOO}"`, unless braces are needed (`${FOO:-x}`, `${FOO}_bar`); static strings in single quotes, or none for one plain word; always quote expansions.
- Images are WebP or SVG.
- Test every command you add to a lesson.
