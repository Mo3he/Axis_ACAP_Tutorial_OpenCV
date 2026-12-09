# Changelog

## 1.0.2

- Lesson apps in this release: Hello 1.0.2, Color 1.0.2, Gauge 1.0.2, Change 1.0.2.
- The lesson apps declare AXIS OS 11.11 as their minimum (`compatibleOsVersions`), as the README already said; they declared 12.10.68. AXIS OS before 12.10 ignores the field.
- Lesson 2: a note that the first settings change after the app starts can take up to a minute to show.

## 1.0.1

- Every lesson (1.0.1): the package's `LICENSE`, which the camera shows, now also has OpenCV's copyright and license and the license of the zlib it bundles, with where their source is. Before, they were a separate file that the camera didn't show.

## 1.0.0

- OpenCV lessons 1 to 4: build OpenCV for the camera and use it on video frames, check the color of an area, read a dial gauge, and notice when an area looks different from a saved reference.
- Lessons 2 to 4 have a settings page that shows the camera's picture, where you drag an area or click points, using only the camera's own APIs. A `Camera` setting picks the view or view area to watch.
- Every lesson ends with a *Build it with AI* section, and `AGENTS.md`, `tools/sdk-headers.sh` and `.vscode/` are set up as in the other tracks.
- `tools/devtest.sh` checks every lesson on real cameras before a release. Tested on ARTPEC-9 and ARTPEC-8 cameras with AXIS OS 12.11, and on ARTPEC-8 with AXIS OS 11.11. The gauge reader was also tested on drawn gauges, and on a gauge on a screen in front of the camera.
