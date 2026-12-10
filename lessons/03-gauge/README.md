---
title: Read a gauge
summary: Turn a camera into a meter reader. Click the gauge's center and scale on the settings page; the app finds the needle with OpenCV and sends its value, and an event when it's too high.
time: 45 to 90 minutes
needs: Lesson 2
code: yes
---

# Lesson 3: Read a gauge

## What you'll learn

- How to find a **needle** in a picture: thresholds, and a ray search
- How to turn an **angle** into a value on a scale, such as 4.7 bar
- Why comparing a pixel with its **surroundings** works better than a fixed level
- How to test vision code with **drawn pictures**, without a camera

## The idea

Factories, boiler rooms and pump stations are full of dial gauges: pressure, temperature, level. Many are never read, because someone has to walk there. A camera can read them all day.

On the settings page you click three points on the gauge: its **center**, the **lowest** mark and the **highest** mark. You type the values those marks stand for, such as 0 and 10 bar. Once a second the app finds the needle, and turns its angle into a value. When the value goes above a limit, a stateful event, **Gauge above limit**, turns on, with the value.

| Setting | What it is |
| --- | --- |
| `Center`, `Min`, `Max` | The three points, as x,y in percent of the picture |
| `Clockwise` | `yes` if the needle goes clockwise from the lowest to the highest mark |
| `MinValue`, `MaxValue` | The values at the lowest and highest marks |
| `AlarmAbove` | The event is on while the value is above this |
| `Camera` | Which view to look at: `1`, or a view area such as `2` |
| `FrameSize` | Set by the app: the size of its frames, so the page shows the same picture |

## Build, install and run

If you opened a new terminal, load `camera.env` first. Then stop lesson 2's app, and build, install and start this one:

<!-- tabs:install -->
### cam.sh

```sh
cam.sh stop ocv_color
cd ~/acap/Axis_ACAP_Tutorial_OpenCV/lessons/03-gauge
./build.sh
cam.sh install build/OpenCV_3_Gauge_1_0_3_aarch64.eap
cam.sh start ocv_gauge
```

### curl

```sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" \
  "http://$CAM/axis-cgi/applications/control.cgi?action=stop&package=ocv_color"
cd ~/acap/Axis_ACAP_Tutorial_OpenCV/lessons/03-gauge
./build.sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" -F packfil=@build/OpenCV_3_Gauge_1_0_3_aarch64.eap \
  "http://$CAM/axis-cgi/applications/upload.cgi"
curl --anyauth -u "$CAM_USER:$CAM_PASS" \
  "http://$CAM/axis-cgi/applications/control.cgi?action=start&package=ocv_gauge"
```
<!-- /tabs -->

Point the camera at a gauge. No gauge at hand? Show the Industrial track's [control panel](https://axis.mohome.net/Axis_ACAP_Tutorial_Industrial/panel/) on a phone or tablet: its gauge reads 0 to 10 bar, and its controls move the needle. Or search for a picture of a pressure gauge, or draw one. A plain gauge with a dark needle on a light dial works best, and it should fill at least a third of the picture's height. If it's small in the picture, make a **view area** around it in the camera (**Video -> View areas**), and set `Camera` to that view area's number, such as `2`: the app and the page then use the zoomed-in view.

Open the settings page (**Apps** -> **OpenCV 3 Gauge** -> **Open**), click the center, the lowest mark and the highest mark, fill in the values, and press **Save**.

![The settings page: the three points, Center, Min and Max, clicked on the gauge of the Industrial track's control panel, shown on a screen in front of the camera, with the values 0, 10 and 8, and the log reading 1.93](images/page.webp)

## What you should see

We tested it with the gauge of the control panel, 0 to 10 bar, on a screen in front of an AXIS P1465-LE, with `MinValue` 0, `MaxValue` 10 and `AlarmAbove` 8. With the needle at 2, as in the picture above, then at 8.5:

```text
Needle at 19.3% of the scale: value 1.93 (alarm above 8)
Needle at 19.3% of the scale: value 1.93 (alarm above 8)
Needle at 85.9% of the scale: value 8.59 (alarm above 8)
Event: the value is above 8
Needle at 85.9% of the scale: value 8.59 (alarm above 8)
```

At 5 it read 5.11. If no needle is found, the log says so, with how dark the best ray was. With the gauge taken off the panel (**Stack light** in its controls):

```text
No needle found (best ray 0% dark): check the three points
```

> [!NOTE]
> The app reads its settings once a second. Right after it starts, the first change can take a minute or more to reach it; after that, changes show within a few seconds. Restart the app to have it read them at once.

## How the code works

Open [`app/main.cpp`](app/main.cpp). The settings page, settings and the event work as in lesson 2. The new part is `read_gauge()`.

![How the app finds the needle: 1, it cuts out the gauge and blurs it; 2, adaptiveThreshold marks the parts darker than their surroundings; 3, it counts the dark points on a ray from the center for each angle, and the darkest ray is the needle](images/how-it-works.webp)

### 1. Cut out the gauge

```cpp
double radius = (cv::norm(s.min - s.center) + cv::norm(s.max - s.center)) / 2;
cv::Rect box(s.center.x - radius, s.center.y - radius, 2 * radius + 1, 2 * radius + 1);
cv::GaussianBlur(gray(box), gauge, cv::Size(5, 5), 0);
```

The radius is the distance from the center to the marks. The app only looks at a square around the gauge, and blurs it a little, so single noisy pixels don't count. The needle needs no color, so the gray Y plane is enough.

### 2. Mark the dark parts

```cpp
cv::adaptiveThreshold(gauge, dark, 255, cv::ADAPTIVE_THRESH_MEAN_C, cv::THRESH_BINARY_INV, block, 10);
```

A **threshold** turns a gray picture into black and white. Here, a pixel becomes white when it is darker than the average of the pixels around it, by at least 10. Comparing with the surroundings, instead of with one fixed level, keeps working when part of the gauge is in shadow, or the light changes during the day. `block` is the size of "around": bigger than the needle is wide, or the middle of a thick needle would not count as dark.

### 3. Find the needle with rays

```cpp
for (double t = -10; t <= sweep + 10; t += 0.5) {
    double a = (start + direction * t) * CV_PI / 180;
    for (int i = 0; i < RAY_POINTS; i++) {
        double r = radius * (RAY_FROM + (RAY_TO - RAY_FROM) * i / (RAY_POINTS - 1));
        ...
        if (... dark.at<uchar>(y, x)) {
            count++;
```

The app walks from the lowest mark to the highest, half a degree at a time. For each angle, it looks at 30 points on a **ray** from the center, and counts how many are dark. The needle is the ray that is dark nearly all the way.

The ray runs from a quarter of the radius to about two thirds: outside the hub in the middle, which is dark in every direction, and inside the marks and numbers at the edge. If even the best ray is less than 70% dark, the app says it found no needle, instead of guessing.

### 4. From an angle to a value

```cpp
double fraction = (first_best + last_best) / 2 / sweep;
value = config.min_value + fraction * (config.max_value - config.min_value);
```

A thick needle gives several best rays side by side; the app takes the middle one. Its angle, as part of the whole scale, is the fraction: 0 at the lowest mark, 1 at the highest. On a gauge from 0 to 10 bar, a fraction of 0.47 is 4.7 bar.

`atan2` gives the angles. In a picture, y grows downwards, so the angles grow **clockwise**, unlike in school maths.

### How we tested it

A real gauge isn't always at hand, so we tested `read_gauge()` on drawn gauges too: OpenCV can draw circles, lines and text. A small test program drew 126 gauges with the needle at known angles: scales of 270, 180 and 90 degrees, both directions, with noise and uneven light. The reading was never more than 0.6% off, and a gauge without a needle gave no reading. That's a good way to test any vision code: make pictures where you know the right answer.

## Try it yourself

1. **Smoother.** Average the last five readings before you log and compare the value.
2. **Light needle.** Some gauges have a light needle on a dark dial. Add a setting that uses `THRESH_BINARY` instead of `THRESH_BINARY_INV`.
3. **Too low, too.** Add an `AlarmBelow` setting, and a second event.
4. **Send it.** The event carries the value. Send it to an MQTT broker with the camera's MQTT client, as in [IoT lesson 1](https://axis.mohome.net/Axis_ACAP_Tutorial_IoT/01-events-mqtt/).
5. **See what the app sees.** When no needle is found, it helps to look at the `dark` picture from step 2. Add the `imgcodecs` module to `BUILD_LIST` in the Dockerfile, with `WITH_WEBP=ON`, and save it with `cv::imwrite("/usr/local/packages/ocv_gauge/html/dark.webp", dark)` now and then. The camera serves the app's `html` folder, so the picture is at `http://<camera address>/local/ocv_gauge/dark.webp`. Axis's gauge reader, below, saves its steps for the same reason.

## Build it with AI

An AI assistant can explain this app, change it, and help when something breaks. [Foundations lesson 6](https://axis.mohome.net/Axis_ACAP_Tutorials/06-ai/) sets up VS Code with GitHub Copilot for these repositories and shows how to review what it does; the prompts work in other AI assistants too. Do the exercise yourself first, then try it with the assistant and compare.

**Understand it.** In **Ask** mode:

```text
Explain step by step how read_gauge() in lessons/03-gauge/app/main.cpp finds the needle, and why it uses adaptiveThreshold.
```

**Change it.** This is exercise 1 from *Try it yourself*. In **Agent** mode:

```text
In lessons/03-gauge/app/main.cpp, average the last five gauge readings, and use the average for the log and the event. Readings where no needle was found don't count. Then build the lesson with ./build.sh and fix any errors.
```

**Check its work** before you keep it:

- A reading without a needle (`fraction < 0`) must not go into the average.
- After the settings change, old readings from the previous points shouldn't stay in the average for long.

**When it goes wrong**, paste the exact lines, not a description of them:

```text
The app says "No needle found" although the gauge is in view:
<paste the app's log lines>
```

> [!NOTE]
> **What we saw.** Copilot averaged the readings correctly and skipped the ones without a needle. It also replaced the `Needle at` log line with `Average of 5 readings`, so the log no longer shows each single reading. It doesn't clear the readings when the settings change; old ones are gone after five seconds.

## If something goes wrong

<details>
<summary><code>No needle found (best ray 40% dark)</code></summary>

Check the three points on the settings page: the center must be the needle's pivot. The gauge should fill at least a third of the picture's height; zoom in, or move the camera closer. A light needle on a dark dial isn't found: see *Try it yourself*.

</details>

<details>
<summary>The value is wrong, or jumps</summary>

Check `Clockwise`, and that `Min` and `Max` are on the lowest and highest marks. Reflections on the glass can look like a second needle: light the gauge from the side, not from the camera's direction.

</details>

## Axis's examples

Axis's own example code for the same thing, to compare with:

- [`using-opencv`](https://github.com/AxisCommunications/acap-native-sdk-examples/tree/main/using-opencv): building OpenCV and filtering frames with it.
- [`opc-ua-gaugereader-acap`](https://github.com/AxisCommunications/opc-ua-gaugereader-acap): a gauge reader that finds the needle with contours instead of rays, and shares the value over OPC UA.

## Next

In [lesson 4](../04-change/README.md) the app watches an area and notices when it looks different from normal: a parked car, an open door, an empty shelf.
