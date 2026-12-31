---
title: Check a color
summary: Pick an area and its color on the app's own settings page, and send an event when the color changes. A warning light, a colored part, a door left open.
time: 45 to 90 minutes
needs: Lesson 1
code: yes
---

# Lesson 2: Check a color

## What you'll learn

- How to measure the **average color** of an area, and compare colors
- How to build a **settings page** that shows the camera's picture, where you drag a box, using only the camera's own APIs
- How a page can read a **color from the picture**, and how an app **saves a setting itself**
- How to keep an event **steady**, so it doesn't flicker on and off

## The idea

Many checks come down to one question: is this area still the right color? A machine's status light is green, not red. A colored part is on the conveyor. A blue door is closed, so you see the door and not the room behind it.

The app has a settings page with a picture from the camera. You drag a box over the area to check, and choose the color it should have: click a spot in the picture, or pick a color. Once a second the app compares the area's average color with it. While the color matches, a stateful event, **Color matches**, is on. Any camera rule can use it: record video, send a notification, switch an output. The app sends the same state a second time, as **Color matches: details**, which also carries the color that was seen, for MQTT and other apps. Camera rules need the first one: AXIS OS lets a rule use only an event with one data field.

| Setting | What it is |
| --- | --- |
| `Area` | The area: left, top, width and height, in percent of the picture (default 40,40,20,20) |
| `Color` | The target color, such as `#404f3b`. Empty means: take the area's color now. |
| `Tolerance` | How far red, green and blue may each be from the target, 1 to 255 (default 30) |
| `Camera` | Which view to look at: `1`, or a view area such as `2` (default `1`) |
| `FrameSize` | Set by the app: the size of its frames, so the page shows the same picture |

![On the settings page you drag a box and pick a color; it shows a picture from the camera's image.cgi. 1, the page saves the Area, Color and Tolerance settings in the camera. 2, the app, ocv_color, reads them, and gets frames from the video through VDO. Once a second it compares the area's average color with the target. 3, while it matches, for at least two seconds, the Color matches event is on. 4, a camera rule can act on it: record or send a notification.](images/how-it-works.webp)

## Build, install and run

If you opened a new terminal, load `camera.env` first. Then stop lesson 1's app, and build, install and start this one:

<!-- tabs:install -->
### cam.sh

```sh
cam.sh stop ocv_hello
cd ~/acap/Axis_ACAP_Tutorial_OpenCV/lessons/02-color
./build.sh
cam.sh install build/OpenCV_2_Color_1_0_4_aarch64.eap
cam.sh start ocv_color
cam.sh logs ocv_color
```

The last command prints the app's log. The settings page shows the latest log lines too.

### curl

```sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" \
  "http://$CAM/axis-cgi/applications/control.cgi?action=stop&package=ocv_hello"
cd ~/acap/Axis_ACAP_Tutorial_OpenCV/lessons/02-color
./build.sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" -F packfil=@build/OpenCV_2_Color_1_0_4_aarch64.eap \
  "http://$CAM/axis-cgi/applications/upload.cgi"
curl --anyauth -u "$CAM_USER:$CAM_PASS" \
  "http://$CAM/axis-cgi/applications/control.cgi?action=start&package=ocv_color"
```
<!-- /tabs -->

Then open the settings page: in the camera's web page, go to **Apps**, and click **Open** on **OpenCV 2 Color**. Or go straight to `http://<camera address>/local/ocv_color/index.html`.

![The settings page: a picture of the Industrial track's control panel from the camera, with the area over the lit green lamp of its stack light, #57f057 as the target color, and the log saying match](images/page.webp)

Drag a box over something with a clear color. Click a spot in it to take its color, or choose one with the color picker. Then press **Save**.

## What you should see

The page shows the app's latest log lines. On our camera, we showed it the Industrial track's [control panel](https://axis.mohome.net/Axis_ACAP_Tutorial_Industrial/panel/) on a screen. No colorful thing at hand? Show it on a phone or tablet. In the picture above, the color was taken from the middle of the lit green lamp; the whole area is a little different, but well within the tolerance:

```text
Area #50f751, target #57f057, difference 7 (tolerance 30): match
Area #50f851, target #57f057, difference 8 (tolerance 30): match
```

Now put something of another color in the area, or switch the light off, and after two seconds the event goes off. If you tap **Red** on the panel, the green lamp goes dark:

```text
Area #4a7469, target #57f057, difference 124 (tolerance 30): no match
Event: the color no longer matches
```

To try it without changing anything in front of the camera, give the app another target color instead:

<!-- tabs:install -->
### cam.sh

```sh
cam.sh set ocv_color Color '#ff0000'
```

`cam.sh set` sets one setting of the app, here `Color`.

### curl

```sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" --get "http://$CAM/axis-cgi/param.cgi?action=update" \
  --data-urlencode 'root.ocv_color.Color=#ff0000'
```
<!-- /tabs -->

With the green lamp lit again:

```text
Area #50f850, target #ff0000, difference 248 (tolerance 30): no match
Area #50f750, target #ff0000, difference 247 (tolerance 30): no match
Event: the color no longer matches
```

Choose the color again on the page to go back.

To see the event, make a rule in the camera: **System -> Events -> Rules -> Add a rule**, with the condition **Application -> OpenCV 2 Color -> Color matches** (not **Color matches: details**), and an action such as **Send notification** or **Overlay text**, as in [Foundations lesson 3](https://axis.mohome.net/Axis_ACAP_Tutorials/03-events/).

## How the settings page works

Open [`app/html/index.html`](app/html/index.html). In [Foundations lesson 4](https://axis.mohome.net/Axis_ACAP_Tutorials/04-web-ui/), the app ran its own small web server for its page. This page needs none: it talks to the camera's **own APIs**, the same VAPIX requests `cam.sh` sends. You're logged in to the camera, so the page may use them.

| The page wants to | It asks the camera for |
| --- | --- |
| Show a picture | `/axis-cgi/jpg/image.cgi?camera=1&resolution=640x360`, the size of the app's frames |
| Read the settings | `/axis-cgi/param.cgi?action=list&group=root.ocv_color` |
| Save them | `/axis-cgi/param.cgi?action=update&root.ocv_color.Area=...` |
| Show the app's log | `/axis-cgi/admin/systemlog.cgi?appname=ocv_color` |

The manifest makes it the app's page, with an **Open** button:

```json
"settingPage": "index.html",
```

The page asks for the same view (`Camera`) and size (`FrameSize`) as the app's frames, so a box on the page covers the same part of the picture the app looks at. The app saves `FrameSize` when it starts: the smallest size the camera offers from 640x360, as in lesson 1, such as 1920x1080 on some cameras. The page saves the box in **percent** of the picture, so it's right at any size.

**Taking a color.** When you click without dragging, the page draws the picture on a hidden canvas, and averages the pixels around the spot with `getImageData`. A **canvas** is a drawing area in a web page that code can read pixel by pixel. A page may read a picture's pixels only when the picture comes from the same place as the page (the same **origin**: the same address and port); here both come from the camera. The picture is a JPEG made by the camera from the same frames, so its colors are very close to what the app sees: in the example above, 7 or 8 apart.

## How the code works

Open [`app/main.cpp`](app/main.cpp). Frames come in as in lesson 1; settings and events work as in Foundations lessons 2 and 3.

### 1. Only the area, in color

```cpp
cv::Rect a(config.area.x & ~1, config.area.y & ~1, config.area.width & ~1, config.area.height & ~1);
cv::cvtColorTwoPlane(gray(a), uv(cv::Rect(a.x / 2, a.y / 2, a.width / 2, a.height / 2)),
                     area_bgr, cv::COLOR_YUV2BGR_NV12);
cv::Scalar seen = cv::mean(area_bgr);
```

Only the area is turned into color, not the whole picture. Its UV part is the same rectangle at half the size. `& ~1` clears the last bit, so a number is rounded down to an even number, because each U, V pair covers 2x2 pixels.

### 2. Settings arrive when they change

```cpp
for (const char* name : {"Camera", "Area", "Color", "Tolerance"}) {
    watch_setting(params, name);
}
```

`watch_setting()` reads a setting once, at the start, and asks the camera to call `on_setting()` whenever it changes. `on_setting()` keeps the newest values in `settings_now`, and the frame loop reads them from there with `get_setting()`, which costs nothing.

Asking the camera each second with `ax_parameter_get` can stall the app for a long time when many settings change at once, and the app looks at no frames meanwhile. With the callback, a change shows within a second. Axis's [axparameter example](https://github.com/AxisCommunications/acap-native-sdk-examples/tree/main/axparameter) works the same way.

The camera's calls come through GLib's main loop, so the frame loop lets GLib do its work after each frame: see part 6.

### 3. Settings the app saves itself

```cpp
ax_parameter_set(params, "FrameSize", frame_size, TRUE, NULL);
...
if (!config.have_color) {
    if (!save_setting(params, "Color", seen_hex, &perror)) {
```

An app can change its own settings with `ax_parameter_set`, and the camera keeps them. This app does it twice: at the start it saves the size of its frames, for the page. And when `Color` is empty, for example when you set it with `cam.sh set ocv_color Color ""`, it takes the area's current color as the target, and saves it. `save_setting()` also puts the new color in `settings_now` straight away, so the next frame uses it.

The app must not save while the camera is still sending it changes. The camera sends them one by one and waits for the app each time, and `ax_parameter_set` waits for the camera: both would stand still for 20 seconds per setting. So the loop acts on new settings only once `settings_settled()` says that none came for half a second.

### 4. Compare

```cpp
for (int i = 0; i < 3; i++) {
    difference = MAX(difference, (int)std::fabs(seen[i] - config.color[i]));
}
bool match = difference <= config.tolerance;
```

The difference is the biggest of the three: blue, green and red. So a tolerance of 30 means each may be up to 30 away from the target. Light changes colors, more than you'd think: in a room with daylight, you'll need a higher tolerance than under a fixed lamp.

### 5. Keep the event steady

```cpp
steady = match == matching ? 0 : steady + 1;
if (steady >= STEADY_SECONDS) {
    matching = match;
    send_event(events, event_id, matching, seen_hex);
```

The event only follows a new answer once it has lasted `STEADY_SECONDS`, two seconds. A hand waved past the area doesn't switch it off and on again. Each change goes to two events. **Color matches** (topic `ColorMatchRule`) has only `active`, its state, because a camera rule can only use an event with one data field. **Color matches: details** (topic `ColorMatch`) also has `color`, the color that was seen, so MQTT and other apps can show it.

### 6. Events and settings in a frame loop

```cpp
while (g_main_context_iteration(NULL, FALSE)) {
}
```

The axevent library does its work in GLib's main loop, but this app runs its own loop, waiting for frames. So after each frame it lets GLib do whatever is waiting, such as finishing the event declaration, or calling `on_setting()` with a new setting. [Computer vision lesson 4](https://axis.mohome.net/Axis_ACAP_Tutorial_CV/04-act/) uses the same trick.

## Try it yourself

1. **Several areas.** Check two areas, each with its own color and event, such as two status lights.
2. **Brightness only.** Some checks don't need color: is the lamp on? Compare only the brightness of the area, from the gray image.
3. **Hue instead.** Turn the area into HSV with `cv::cvtColor(area_bgr, hsv, cv::COLOR_BGR2HSV)`, and compare only the **hue**, the color itself. It changes much less with the light than red, green and blue do.
4. **Show it on the video.** Put the color that was seen on the video with an overlay text rule.
5. **A round area.** A lamp is round, and the corners of a box around it are something else. Make a mask the size of the area, draw a filled ellipse in it with `cv::ellipse`, and use it with `cv::mean(area_bgr, mask)`. Axis's color checker, below, offers both shapes.

## Build it yourself

Would you rather write the code than read it? The `exercise` folder is this lesson's app with the important pieces taken out, and a `TODO` comment where each one was. Fill them in, with *How the code works* above as your guide, then build and install it as before:

```sh
cd ~/acap/Axis_ACAP_Tutorial_OpenCV/lessons/02-color/exercise
./build.sh
```

<!-- exercise-steps -->

1. `app/main.cpp`: Keep the new value in settings_now, under the setting's short name: the part after the last dot. value can be NULL: then store an empty string.

   <details><summary>Hint</summary>

   strrchr() finds the last dot; the short name starts one character after it. settings_now is a std::map, so settings_now[key] = value adds or replaces.

   </details>

2. `app/main.cpp`: Ask the camera to call on_setting() whenever this setting changes, with ax_parameter_register_callback(). If that fails, log a warning with the error's message and free the error.

   <details><summary>Hint</summary>

   The arguments are params, the setting's name, the callback, user data (NULL: on_setting needs none) and &error.

   </details>

3. `app/main.cpp`: Turn the percentages x, y, w and h into a cv::Rect in pixels, and keep only the part inside the picture.

   <details><summary>Hint</summary>

   x and w are percent of width, y and h of height. For two rectangles, & is the part they share: area &= the whole picture.

   </details>

4. `app/main.cpp`: Turn only the area into color, in area_bgr: make its corners even (& ~1), then cv::cvtColorTwoPlane() of that part of gray and the same part of uv, at half the size.

   <details><summary>Hint</summary>

   Each U, V pair covers 2x2 pixels, so the area must start and end on even pixels, and its UV part is cv::Rect(a.x / 2, a.y / 2, a.width / 2, a.height / 2).

   </details>

5. `app/main.cpp`: The difference is the biggest of the three: blue, green and red, each the distance between seen and config.color.

   <details><summary>Hint</summary>

   std::fabs() gives the distance, whichever is bigger. Loop over i from 0 to 2 and keep the biggest with MAX().

   </details>

6. `app/main.cpp`: Count in steady how many seconds in a row the answer, match, has differed from matching: back to 0 as soon as they agree.

   <details><summary>Hint</summary>

   The code runs once a second, so one more each time is one more second. The if below switches matching once steady reaches STEADY_SECONDS.

   </details>

<!-- /exercise-steps -->

With the TODOs open, the exercise builds, with warnings, such as a warning that `on_setting` is defined but not used. The app runs, and every second logs `Area #000000, target #000000, difference 0 (tolerance 30): match`: until TODO 4 the area is empty, so every color is black. Until TODOs 1 and 2, the settings page's changes don't reach the app. Stuck? Open a step's hint above, or run `./check.sh` in the `exercise` folder: it shows only the lines where your files differ from the lesson's. The finished code is in [`app/`](app/).

## Build it with AI

An AI assistant can explain this app, change it, and help when something breaks. [Foundations lesson 6](https://axis.mohome.net/Axis_ACAP_Tutorials/06-ai/) sets up VS Code with GitHub Copilot for these repositories and shows how to review what it does; the prompts work in other AI assistants too. Try the *Change it* exercise below yourself first, then with the assistant, and compare.

**Understand it.** In **Ask** mode:

```text
Explain how the settings page in lessons/02-color takes a color from the picture, and how the page and the app share the Area and Color settings.
```

**Change it.** This is exercise 3 from *Try it yourself*. In **Agent** mode:

```text
In lessons/02-color/app/main.cpp, compare only the hue of the area with the hue of the target color, using OpenCV's HSV conversion. Keep the Tolerance setting, now in hue steps. Then build the lesson with ./build.sh and fix any errors.
```

**Check its work** before you keep it:

- OpenCV's hue goes from 0 to 179, and it wraps around: 2 and 178 are both red, only 4 apart.
- Gray, black and white have no real hue. A check of a gray area needs the brightness too.

**When it goes wrong**, paste the exact lines, not a description of them:

```text
The app says "no match" although the area hasn't changed:
<paste the app's log lines>
```

> [!NOTE]
> **What we saw.** Copilot compared the hues correctly, wrapping around at red, and limited `Tolerance` to 90. But it kept the default of 30, which now allows a wide range of hues, and it didn't update the settings page, which still says 1 to 255.

## If something goes wrong

<details>
<summary><code>Something went wrong</code> when you save the rule</summary>

The condition is **Color matches: details**. AXIS OS lets a rule use only an event with one data field, and that one has more. Choose **Color matches** instead.

</details>

<details>
<summary>The settings page shows no picture</summary>

The page asks for a picture of the size in `FrameSize`, which the app saves when it starts. The app's log says which size it chose: `the smallest from 640x360 is ...`. Open `http://<camera address>/axis-cgi/jpg/image.cgi?resolution=<that size>` in the browser to see the camera's answer.

</details>

<details>
<summary>It never matches, or always matches</summary>

Look at the log: the difference tells you how far off the color is. Raise `Tolerance` if the light changes a lot, lower it if two colors are close. Take the color again when the area looks right.

</details>

<details>
<summary>The page says <em>Could not save</em></summary>

Only administrators may change settings. Log in to the camera as an administrator.

</details>

## Axis's examples

Axis's own example code for the same thing, to compare with:

- [`using-opencv`](https://github.com/AxisCommunications/acap-native-sdk-examples/tree/main/using-opencv): building OpenCV and filtering frames with it.
- [`opc-ua-colorchecker-acap`](https://github.com/AxisCommunications/opc-ua-colorchecker-acap): a color checker that also shares its result over OPC UA.

## Next

A color is one number. In [lesson 3](../03-gauge/README.md) the app reads a whole dial gauge: it finds the needle, and turns its angle into a value.
