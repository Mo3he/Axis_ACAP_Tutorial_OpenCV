# ACAP Tutorials: OpenCV

[![Build](https://github.com/Mo3he/Axis_ACAP_Tutorial_OpenCV/actions/workflows/build.yml/badge.svg)](https://github.com/Mo3he/Axis_ACAP_Tutorial_OpenCV/actions/workflows/build.yml)
[![License](https://img.shields.io/github/license/Mo3he/Axis_ACAP_Tutorial_OpenCV?style=flat)](LICENSE)
[![Super-Linter](https://github.com/Mo3he/Axis_ACAP_Tutorial_OpenCV/actions/workflows/super-linter.yml/badge.svg)](https://github.com/Mo3he/Axis_ACAP_Tutorial_OpenCV/actions/workflows/super-linter.yml)
[![Sponsor](https://img.shields.io/badge/Sponsor%20My%20Work-EA4AAA?style=flat&logo=github&logoColor=white)](https://github.com/sponsors/Mo3he)
[![Buy Me A Coffee](https://img.shields.io/badge/Buy%20Me%20A%20Coffee-FFDD00?style=flat&logo=buy-me-a-coffee&logoColor=black)](https://www.buymeacoffee.com/mo3he)

Hands-on tutorials for computer vision without AI on Axis devices with video, using [ACAP](https://developer.axis.com/acap/) and [OpenCV](https://opencv.org/): check a color, read a dial gauge, and notice when an area changes. Every lesson is a small app, with a settings page where you pick what to watch on the camera's picture.

**[Read the tutorials](https://axis.mohome.net/Axis_ACAP_Tutorial_OpenCV/)**

-----
> **Disclaimer:** Independent, community-developed tutorials. Not an official
> Axis product and not affiliated with, endorsed by, or supported by Axis
> Communications AB. Use at your own risk.

## Overview

This is the OpenCV track of the [ACAP tutorials](https://github.com/Mo3he/Axis_ACAP_Tutorials). Do the Foundations lessons there first: this track uses the same setup, `build.sh`, `cam.sh` and `camera.env`.

| Lesson | You learn to |
| --- | --- |
| [1. Add OpenCV](lessons/01-opencv/README.md) | Build OpenCV for the camera, and use it on live video frames without copying them |
| [2. Check a color](lessons/02-color/README.md) | Pick an area and its color on a settings page, and send an event when the color changes |
| [3. Read a gauge](lessons/03-gauge/README.md) | Find a dial gauge's needle, turn its angle into a value, and send an event when it's too high |
| [4. Notice a change](lessons/04-change/README.md) | Compare an area with a saved reference, and send an event when it looks different |

## Compatibility

| | |
| --- | --- |
| AXIS OS | 11.11 up to 13. AXIS OS 13 needs [Developer Mode](https://axis.mohome.net/Axis_ACAP_Tutorials/00-setup/) for apps you build yourself. |
| Devices | Any Axis device with video. |
| Architectures | `aarch64` (default) and `armv7hf` (`ARCH=armv7hf ./build.sh`). Every release includes `armv7hf` packages, but every camera in "Tested on" is `aarch64`. |
| Tested on | AXIS P3288-LV (ARTPEC-9) with AXIS OS 12.11, AXIS P3265-LVE (ARTPEC-8) with AXIS OS 12.11, and AXIS P1465-LE (ARTPEC-8) with AXIS OS 11.11 |
| Your computer | Windows 10/11 (WSL 2), Linux, macOS (Intel and Apple silicon), with Docker or Podman |

## Installation

Set up your computer and camera with [Foundations lesson 0](https://axis.mohome.net/Axis_ACAP_Tutorials/00-setup/), then build any lesson:

```sh
cd ~/acap
git clone https://github.com/Mo3he/Axis_ACAP_Tutorial_OpenCV.git
cd Axis_ACAP_Tutorial_OpenCV/lessons/01-opencv
./build.sh
cam.sh install build/OpenCV_1_Hello_1_0_3_aarch64.eap
cam.sh start ocv_hello
```

The first build downloads and compiles OpenCV, which takes a few minutes; later builds of every lesson reuse it. Signed, ready-to-install packages of every lesson are published on the [releases page](https://github.com/Mo3he/Axis_ACAP_Tutorial_OpenCV/releases).

### With an AI assistant

The repository is set up for VS Code and AI coding assistants such as GitHub Copilot: [`AGENTS.md`](AGENTS.md) tells an assistant how the lessons build and run, `tools/sdk-headers.sh` copies the SDK's header files into `.sdk/` for code completion, and `.vscode/` has tasks to build, install and read the log. Every lesson ends with a *Build it with AI* section. [Foundations lesson 6](https://axis.mohome.net/Axis_ACAP_Tutorials/06-ai/) explains it all; run `tools/sdk-headers.sh` once in this repository too.

## Configuration

Lessons 2 to 4 are configured on their own settings page (**Apps -> (app) -> Open**), in the camera's web interface (**Apps -> (app) -> Settings**) or with `cam.sh set`. The lesson pages describe every setting. The tools read the same environment variables as in the [Foundations repository](https://github.com/Mo3he/Axis_ACAP_Tutorials#configuration).

## Ports & security

- The apps open **no network ports** and connect to nothing: everything they do happens on the camera.
- The settings pages of lessons 2 to 4 use only the camera's own APIs (pictures, settings and the log), with the login of the person viewing them. Changing settings needs an administrator.
- Lesson 4 keeps its reference picture in the app's own `localdata` folder on the camera.
- All apps run as the camera's unprivileged app user, never as root.

## How it works

```text
Axis_ACAP_Tutorial_OpenCV/
├── build-all.sh          maintainers: build every lesson into ./out (releases, CI)
├── lessons/NN-name/      one self-contained app per lesson
│   ├── README.md         the lesson text (also rendered on the website)
│   ├── build.sh          builds this lesson into ./build (identical in every lesson)
│   ├── Dockerfile        builds OpenCV, then the app
│   ├── app/              manifest.json, LICENSE, Makefile, C++ code (lessons 2 to 4: html/ too)
│   └── images/           SVG diagrams and WebP images used by the lesson
├── tools/
│   ├── cam.sh            install, start, stop, logs and settings over VAPIX
│   ├── devtest.sh        installs every lesson on real cameras and checks it works
│   └── build-site.mjs    builds the website in docs/ from the lesson READMEs
├── site/                 website config, start page and styles
└── docs/                 the generated website (served at axis.mohome.net)
```

## Build from source

```sh
lessons/02-color/build.sh                    # one lesson, into lessons/02-color/build
./build-all.sh                               # every lesson, both architectures, into ./out
RUNTIME=podman ./build-all.sh                # force Podman
```

### Website

```sh
npm ci
npm run site
```

Commit the regenerated `docs/` together with the change.

### Releases

```sh
VENDOR='<maintainer vendor>' VENDOR_ID=<maintainer vendorId> ./build-all.sh
tools/devtest.sh out 'user:password@camera1'
```

The packages and `out/device-tests.json` go on a draft GitHub release, which the maintainer's signing tools sign and publish. See [CONTRIBUTING.md](CONTRIBUTING.md) to add a lesson.

## Links

- Tutorials website: <https://axis.mohome.net/Axis_ACAP_Tutorial_OpenCV/>
- Foundations: <https://axis.mohome.net/Axis_ACAP_Tutorials/>
- OpenCV documentation: <https://docs.opencv.org/4.11.0/>
- ACAP documentation: <https://developer.axis.com/acap/>
- ACAP Native SDK examples: <https://github.com/AxisCommunications/acap-native-sdk-examples>
- More Axis projects: <https://axis.mohome.net/>
- Axis Communications: <https://www.axis.com/>

## License

The code and text in this repository are licensed under BSD 3-Clause (see [LICENSE](LICENSE)). Every lesson links OpenCV, under the Apache License 2.0, downloaded at build time. See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
