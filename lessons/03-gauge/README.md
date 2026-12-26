---
title: Read a gauge
summary: Turn a camera into a meter reader. Click the gauge's center and scale on the settings page; the app finds the needle with OpenCV and sends its value, and an event when it's too high.
time: 45 to 90 minutes
needs: Lesson 2
code: yes
---

# Lesson 3: Read a gauge

## What you'll learn

- What a **ray search** is, and how to find a **needle** in a picture with thresholds and rays
- How to turn an **angle** into a value on a scale, such as 4.7 bar
- Why comparing a pixel with its **surroundings** works better than a fixed level

## The idea

Factories, boiler rooms and pump stations are full of dial gauges: pressure, temperature, level. Many are never read, because someone has to walk there. A camera can read them all day.

On the settings page you click three points on the gauge: its **center**, the **lowest** mark and the **highest** mark. You type the values those marks stand for, such as 0 and 10 bar. Once a second the app finds the needle, and turns its angle into a value. When the value goes above a limit, a stateful event, **Gauge above limit**, turns on. Camera rules use that one. The app also sends it as **Gauge above limit: details**, with the value, for MQTT and other apps: AXIS OS lets a rule use only an event with one data field.

| Setting | What it is |
| --- | --- |
| `Center`, `Min`, `Max` | The three points, as x,y in percent of the picture (defaults 50,50, 35,70 and 65,70) |
| `Clockwise` | `yes` if the needle goes clockwise from the lowest to the highest mark (default `yes`) |
| `MinValue`, `MaxValue` | The values at the lowest and highest marks (defaults 0 and 100) |
| `AlarmAbove` | The event is on while the value is above this (default 80) |
| `Camera` | Which view to look at: `1`, or a view area such as `2` |
| `FrameSize` | Set by the app: the size of its frames, so the page shows the same picture |

![How the app finds the needle: 1, it cuts out the gauge and blurs it; 2, adaptiveThreshold marks the parts darker than their surroundings; 3, it counts the dark points on a ray from the center for each angle, and the darkest ray is the needle](images/how-it-works.webp)

## Build, install and run

If you opened a new terminal, load `camera.env` first. Then stop lesson 2's app, and build, install and start this one:

<!-- tabs:install -->
### cam.sh

```sh
cam.sh stop ocv_color
cd ~/acap/Axis_ACAP_Tutorial_OpenCV/lessons/03-gauge
./build.sh
cam.sh install build/OpenCV_3_Gauge_1_0_4_aarch64.eap
cam.sh start ocv_gauge
cam.sh logs ocv_gauge
```

The last command prints the app's log. The settings page shows the latest log lines too.

### curl

```sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" \
  "http://$CAM/axis-cgi/applications/control.cgi?action=stop&package=ocv_color"
cd ~/acap/Axis_ACAP_Tutorial_OpenCV/lessons/03-gauge
./build.sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" -F packfil=@build/OpenCV_3_Gauge_1_0_4_aarch64.eap \
  "http://$CAM/axis-cgi/applications/upload.cgi"
curl --anyauth -u "$CAM_USER:$CAM_PASS" \
  "http://$CAM/axis-cgi/applications/control.cgi?action=start&package=ocv_gauge"
```
<!-- /tabs -->

Point the camera at a gauge. A plain gauge with a dark needle on a light dial works best, and it should fill at least a third of the picture's height. No gauge at hand? You can use:

- the Industrial track's [control panel](https://axis.mohome.net/Axis_ACAP_Tutorial_Industrial/panel/) on a phone or tablet: its gauge reads 0 to 10 bar, and its controls move the needle
- a picture of a pressure gauge from a web search
- a drawing of one

If the gauge is small in the picture, make a **view area** around it in the camera (**Video -> View areas**). Then set `Camera` to that view area's number, such as `2`. The app and the page then use the zoomed-in view.

Open the settings page (**Apps -> OpenCV 3 Gauge -> Open**), click the center, the lowest mark and the highest mark, fill in the values, and press **Save**.

![The settings page: the three points, Center, Min and Max, clicked on the gauge of the Industrial track's control panel, shown on a screen in front of the camera, with the values 0, 10 and 8, and the log reading 1.93](images/page.webp)

## What you should see

On our camera, we showed it the gauge of the control panel, 0 to 10 bar, on a screen, with `MinValue` 0, `MaxValue` 10 and `AlarmAbove` 8. With the needle at 2, then at 8.5:

```text
Needle at 20.2% of the scale: value 2.02 (alarm above 8)
Needle at 20.1% of the scale: value 2.01 (alarm above 8)
Needle at 85.1% of the scale: value 8.51 (alarm above 8)
Needle at 85.2% of the scale: value 8.52 (alarm above 8)
Event: the value is above 8
Needle at 85.2% of the scale: value 8.52 (alarm above 8)
```

At 5 it read 5.05, and then the log said `Event: the value is back below 8`. If no needle is found, the log says so, with how dark the best ray was. With the gauge taken off the panel (**Stack light** in its controls):

```text
No needle found (best ray 0% dark): check the three points
```

## How the code works

Open [`app/main.cpp`](app/main.cpp). The settings page, settings and the event work as in lesson 2: the camera tells the app when a setting changes. The new part is `read_gauge()`.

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

A **threshold** turns a gray picture into black and white. Here, a pixel becomes white when it is darker than the average of the pixels around it, by at least 10. Comparing with the surroundings, instead of with one fixed level, keeps working when part of the gauge is in shadow, or the light changes during the day. `block` is the size of "around", in pixels. The app sets it with this line:

```cpp
int block = MAX(11, (int)(radius / 2) | 1);
```

It is half the radius, but at least 11, and `| 1` makes it an odd number, which `adaptiveThreshold` needs. It is bigger than the needle is wide: if it were smaller, the middle of a thick needle would not count as dark.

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

Before the loop, the app works out the angle of the lowest mark, `start`, and `sweep`, how many degrees the needle turns from the lowest mark to the highest:

```cpp
double start       = angle_of(s.center, s.min);
double direction   = s.clockwise ? 1 : -1;
double sweep       = std::fmod(direction * (angle_of(s.center, s.max) - start) + 720, 360);
```

`direction` is 1 for a needle that goes clockwise, and -1 for one that goes the other way. `std::fmod(..., 360)` keeps `sweep` between 0 and 360, and the `+ 720` keeps it from going below 0. In the loop, `t` is the number of degrees from the lowest mark.

The app walks from the lowest mark to the highest, half a degree at a time. For each angle, it looks at 30 points on a **ray** from the center, and counts how many are dark. The needle is the ray that is dark nearly all the way.

The ray runs from a quarter of the radius to 65% of the radius: outside the hub in the middle, which is dark in every direction, and inside the marks and numbers at the edge. If even the best ray is less than 70% dark, the app says it found no needle, instead of guessing.

### 4. From an angle to a value

```cpp
return CLAMP((first_best + last_best) / 2 / sweep, 0.0, 1.0);
...
value = config.min_value + fraction * (config.max_value - config.min_value);
```

A thick needle gives several best rays side by side. While the loop runs, it remembers the best count so far, and the first and last angles that reached it:

```cpp
if (count > best) {
    best        = count;
    first_best  = last_best = t;
    in_best_run = true;
} else if (count == best && in_best_run) {
    last_best = t;
}
```

`first_best` and `last_best` are the two edges of the needle, in degrees from the lowest mark. The app takes the middle one, `(first_best + last_best) / 2`. Divided by `sweep`, it is the fraction: 0 at the lowest mark, 1 at the highest. On a gauge from 0 to 10 bar, a fraction of 0.47 is 4.7 bar.

The angles come from `atan2`, in the app's `angle_of()`:

```cpp
static double angle_of(cv::Point2d from, cv::Point2d to) {
    return std::atan2(to.y - from.y, to.x - from.x) * 180 / CV_PI;
}
```

`std::atan2(dy, dx)` gives the direction from one point to another, in radians; times 180 and divided by pi it is in degrees. 0 is to the right. In a picture, y grows downward, so the angles grow **clockwise**, unlike in school math.

## Try it yourself

1. **Smoother.** Average the last five readings before you log and compare the value.
2. **Light needle.** Some gauges have a light needle on a dark dial. Add a setting that uses `THRESH_BINARY` instead of `THRESH_BINARY_INV`.
3. **Too low, too.** Add an `AlarmBelow` setting, and a second event.
4. **Send it.** **Gauge above limit: details** carries the value. Send it to an MQTT broker with the camera's MQTT client, as in [IoT lesson 1](https://axis.mohome.net/Axis_ACAP_Tutorial_IoT/01-events-mqtt/).
5. **See what the app sees.** When no needle is found, it helps to look at the `dark` picture from step 2. Add the `imgcodecs` module to `BUILD_LIST` in the Dockerfile, with `WITH_WEBP=ON`, and save it with `cv::imwrite("/usr/local/packages/ocv_gauge/html/dark.webp", dark)` now and then. The camera serves the app's `html` folder, so the picture is at `http://<camera address>/local/ocv_gauge/dark.webp`. Axis's gauge reader, below, saves its steps for the same reason.

## Build it with AI

An AI assistant can explain this app, change it, and help when something breaks. [Foundations lesson 6](https://axis.mohome.net/Axis_ACAP_Tutorials/06-ai/) sets up VS Code with GitHub Copilot for these repositories and shows how to review what it does; the prompts work in other AI assistants too. Try the *Change it* exercise below yourself first, then with the assistant, and compare.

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
<summary><code>Something went wrong</code> when you save the rule</summary>

The condition is **Gauge above limit: details**. AXIS OS lets a rule use only an event with one data field, and that one has more. Choose **Gauge above limit** instead.

</details>

<details>
<summary><code>No needle found (best ray 40% dark)</code></summary>

Check the three points on the settings page, and that `Clockwise` matches the way the needle turns: the center must be the needle's pivot. The gauge should fill at least a third of the picture's height; zoom in, or move the camera closer. A light needle on a dark dial isn't found: see *Try it yourself*.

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
