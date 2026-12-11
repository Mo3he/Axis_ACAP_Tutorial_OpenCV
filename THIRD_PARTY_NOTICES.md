# Third-party notices

The lesson packages (`.eap`) contain code from this repository and the OpenCV library. They link at run time against libraries that are part of AXIS OS (GLib, GIO, the C++ standard library, VDO, axevent, axparameter), which are not distributed here.

## Linked into every package

Downloaded by each lesson's `Dockerfile` at a pinned version, checked against its SHA-256, built from source and linked statically. Its copyright, its license and zlib's license are added to the package's `LICENSE`, which the camera shows.

| Component | License |
| --- | --- |
| [OpenCV](https://github.com/opencv/opencv) 4.11.0, modules `core` and `imgproc` | Apache-2.0 |
| [zlib](https://zlib.net/), as bundled and built by OpenCV | zlib License |

## Used to build the lessons

| Component | License | Use |
| --- | --- | --- |
| [AXIS ACAP Native SDK](https://github.com/AxisCommunications/acap-native-sdk) container image | Axis license terms | Compiler, libraries and `acap-build`, downloaded at build time |
| [CMake](https://cmake.org/), from Ubuntu | BSD 3-Clause | Builds OpenCV, installed in the build container |

## Used to build the website (development only, not distributed)

| Component | License |
| --- | --- |
| [marked](https://github.com/markedjs/marked) | MIT |
| [Playwright](https://github.com/microsoft/playwright) | Apache-2.0 |
| [sharp](https://github.com/lovell/sharp) | Apache-2.0 |

## References

The lesson code was written for this tutorial. The OpenCV build follows the [ACAP Native SDK examples](https://github.com/AxisCommunications/acap-native-sdk-examples) (Apache-2.0). The gauge reader in lesson 3 finds the needle with its own ray search; the idea of reading gauges on Axis devices with video using OpenCV comes from Axis's [opc-ua-gaugereader-acap](https://github.com/AxisCommunications/opc-ua-gaugereader-acap) (Apache-2.0), which uses contours instead.
