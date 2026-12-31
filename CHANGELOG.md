# Changelog

## Unreleased

- Lessons 2 to 4 and the lesson 2 exercise: the last "off" event of an app that stops now arrives, so a camera rule no longer stays on after the app is gone. The app also stops about 4 seconds sooner: it no longer undeclares its events at stop, which waits 2 seconds for each one.
- Lessons 2 and 4 (Color and Change): saving several settings at once could make the app stand still for 20 seconds or more, when it saved the learned color, or `NewReference`, while the camera was still sending it the other settings. It now waits until the camera is done.
- Lessons 2 to 4 (Color, Gauge and Change 1.0.4): camera rules work with the events. AXIS OS refuses a rule on an event with more than one data field, so **Color matches**, **Gauge above limit** and **Area changed** (new topics `ColorMatchRule`, `GaugeHighRule`, `AreaChangedRule`) now have only `active`. The old events, topics `ColorMatch`, `GaugeHigh` and `AreaChanged`, are now called **...: details** and are sent as before, with their values: MQTT publication and apps that use them need no change.
- Lessons 1 and 2 have a fill-in-the-TODO exercise (*Build it yourself*): the lesson's app with six pieces taken out, each with a hint, and `check.sh`, which shows where your files differ from the lesson's. Made by `tools/exercises.mjs`, as in the Foundations track.

## 1.0.3

- Lesson apps in this release: Hello 1.0.3, Color 1.0.3, Gauge 1.0.3, Change 1.0.3.
- Every lesson asks the camera for the smallest frame size it offers from 640x360, in 16:9, and logs it, instead of asking for 640x360 itself: asked for a size it doesn't offer, a camera may give a much bigger one, which takes longer to look at, and some devices don't offer 640x360 at all. On an AXIS D6310 the size is 1280x720, and on an AXIS P1465-LE with AXIS OS 11.11, 1920x1080.
- Lessons 2 to 4 point to the Industrial track's control panel page, a stack light and a gauge to show the camera on a phone or tablet, and the hub tests run each lesson on it.
- New exercises: a round area in lesson 2, and saving the threshold picture to see what the gauge reader sees in lesson 3.
- Lessons 2 to 4: the outputs and settings-page pictures retaken on the control panel, on an AXIS P1465-LE.
- Lessons 2 to 4: settings changes show within a second. The apps no longer ask the camera for their settings in the frame loop: right after a settings page saved several settings at once, `ax_parameter_get` took a whole minute to answer, and the app looked at no frames meanwhile. Now the camera calls the app when a setting changes (`ax_parameter_register_callback`), as in Axis's axparameter example. Lesson 2 explains how.
- Every lesson logs plainly when a camera lists no 16:9 size, such as the AXIS Q1961-TE thermal camera, which still gives frames of the size asked for.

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
