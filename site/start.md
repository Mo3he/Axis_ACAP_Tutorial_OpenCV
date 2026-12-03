---
title: OpenCV
---

## What you'll build

Four small apps that see without an AI model:

1. **Add OpenCV.** Build the OpenCV library for the camera, and measure brightness, color and edges in live video.
2. **Check a color.** Pick an area and its color on the app's own settings page, and get an event when the color changes.
3. **Read a gauge.** Click a dial gauge's center and scale; the app finds the needle and turns it into a value.
4. **Notice a change.** Save what an area normally looks like, and get an event when it looks different.

## Before you start

Do [Foundations lessons](https://axis.mohome.net/Axis_ACAP_Tutorials/) 0 to 3 first (lesson 5, debugging, and lesson 6, coding with an AI assistant, are recommended too). This track uses the same computer setup, `build.sh`, `cam.sh` and `camera.env`, and builds on settings and events.

Any Axis camera with video and AXIS OS 11.11 up to 13 works. If your camera only accepts HTTPS, as new AXIS OS 13 cameras do, use `https://` and `-k` in the `curl` commands, as [Foundations lesson 0](https://axis.mohome.net/Axis_ACAP_Tutorials/00-setup/) explains.

## OpenCV or an AI model?

| | OpenCV (this track) | AI model ([computer vision track](https://axis.mohome.net/Axis_ACAP_Tutorial_CV/)) |
| --- | --- | --- |
| Good for | Fixed questions about a known spot: a color, a needle, a change | Recognizing things anywhere in the picture: people, cars, products |
| You write | The rules: thresholds, colors, angles | Little; the model learned it from examples |
| Runs on | The camera's main processor, a few milliseconds per check | The camera's AI accelerator, where it has one |
| Breaks when | The light or the view changes a lot | It sees something unlike its training pictures |

Many real jobs need both: a cheap OpenCV check that runs all the time, and a model that only looks when something changed.
