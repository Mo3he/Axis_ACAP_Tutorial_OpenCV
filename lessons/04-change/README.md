---
title: Notice a change
summary: Save what an area normally looks like, and send an event when it looks different. A parked car, an open door, an empty shelf, with a few lines of OpenCV.
time: 45 to 90 minutes
needs: Lesson 2
code: yes
---

# Lesson 4: Notice a change

## What you'll learn

- How to compare a picture with a **reference**: the difference, a threshold, and a count
- How an app **keeps a file** on the camera, in its own folder
- How a page can tell an app to do something once, with a setting
- What makes **light** the hardest part of simple vision

## The idea

Lesson 2 checked one color. Often you want to know something broader: does this area look as it normally does? Is the parking space empty, the emergency exit clear, the shelf full, the gate closed?

You drag a box over the area on the settings page, and press **This is normal** while it looks as it should. The app saves that view as its **reference**. Once a second it compares the area with the reference, and counts how much of it is different. When that's at least `MinChange` percent, for two seconds, a stateful event, **Area changed**, turns on. Camera rules use that one. The app also sends it as **Area changed: details**, with the percent, for MQTT and other apps: AXIS OS lets a rule use only an event with one data field.

| Setting | What it is |
| --- | --- |
| `Area` | The area to watch: left, top, width and height, in percent of the picture |
| `MinChange` | How much of the area must differ for the event, in percent |
| `NewReference` | `yes` saves the current view as the reference; the app sets it back to `no` |
| `Camera` | Which view to look at: `1`, or a view area such as `2` |
| `FrameSize` | Set by the app: the size of its frames, so the page shows the same picture |

![1, on the settings page you press This is normal, which sets NewReference to yes. 2, the app, ocv_change, reads its settings and sets NewReference back to no. 3, it saves the current frame from VDO as its reference, a gray picture in a file in its localdata folder, and loads it again when it starts. Once a second it compares the area with the reference. 4, when at least MinChange percent of the area differs for two seconds, the Area changed event is on, and a camera rule can act on it.](images/how-it-works.webp)

## Build, install and run

If you opened a new terminal, load `camera.env` first. Then stop the previous app, and build, install and start this one:

<!-- tabs:install -->
### cam.sh

```sh
cam.sh stop ocv_gauge
cd ~/acap/Axis_ACAP_Tutorial_OpenCV/lessons/04-change
./build.sh
cam.sh install build/OpenCV_4_Change_1_0_4_aarch64.eap
cam.sh start ocv_change
cam.sh logs ocv_change
```

The last command prints the app's log. The settings page shows the latest log lines too.

### curl

```sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" \
  "http://$CAM/axis-cgi/applications/control.cgi?action=stop&package=ocv_gauge"
cd ~/acap/Axis_ACAP_Tutorial_OpenCV/lessons/04-change
./build.sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" -F packfil=@build/OpenCV_4_Change_1_0_4_aarch64.eap \
  "http://$CAM/axis-cgi/applications/upload.cgi"
curl --anyauth -u "$CAM_USER:$CAM_PASS" \
  "http://$CAM/axis-cgi/applications/control.cgi?action=start&package=ocv_change"
```
<!-- /tabs -->

Open the settings page (**Apps -> OpenCV 4 Change -> Open**), drag a box over an area, such as a table or a chair, and press **Save**. Make sure the area looks as it should, and press **This is normal**.

![The settings page: a picture of the Industrial track's control panel from the camera, with the area drawn around its gauge, the event at 20%, the Save and This is normal buttons, and the log saying 0% of the area differs](images/page.webp)

## What you should see

On our camera, we showed it the Industrial track's [control panel](https://axis.mohome.net/Axis_ACAP_Tutorial_Industrial/panel/) on a screen, with the area around its gauge, as in the picture above. After **This is normal**:

```text
Saved this view as the reference
0% of the area differs from the reference (event at 20%)
0% of the area differs from the reference (event at 20%)
```

Now put something in the area, take something away, or switch off a lamp that lights it. If you show the panel on a phone or tablet, you can move the needle from 5 to 8.5 and see only a little of the area change:

```text
1% of the area differs from the reference (event at 20%)
```

Taking the gauge away (**Stack light** in the panel's controls) changed much more. After two seconds:

```text
40% of the area differs from the reference (event at 20%)
Event: the area changed
40% of the area differs from the reference (event at 20%)
```

Not 100%: the area also covers some of the gray panel around the gauge, which stayed the same. And with the gauge back:

```text
0% of the area differs from the reference (event at 20%)
Event: the area is back to normal
```

Restart the app (`cam.sh stop ocv_change`, then `cam.sh start ocv_change`): it says `Loaded the reference`, and carries on with the same reference.

## How the code works

Open [`app/main.cpp`](app/main.cpp).

### 1. Smooth, then compare

```cpp
cv::GaussianBlur(gray, now, cv::Size(5, 5), 0);
...
cv::absdiff(now(config.area), reference(config.area), difference);
cv::threshold(difference, different, PIXEL_DIFFERENCE, 255, cv::THRESH_BINARY);
percent = 100 * cv::countNonZero(different) / (int)config.area.area();
```

Three steps, each one OpenCV call:

1. **`absdiff`**: for each pixel, how much brighter or darker it is than in the reference.
2. **`threshold`**: white where that's more than `PIXEL_DIFFERENCE` (30 of 255), black elsewhere. Small differences, from camera noise, don't count.
3. **`countNonZero`**: how many pixels are white, as a percentage of the area (`area()` is the number of pixels in the rectangle).

Both pictures are blurred first, so single noisy pixels don't count either.

### 2. Keep the reference in a file

```cpp
g_autofree gchar* reference_file =
    g_strdup_printf(LOCALDATA "/reference-%u-%dx%d.gray", camera, width, height);
...
g_file_set_contents(path, (const gchar*)reference.data, reference.total(), &error)
```

Every app has its own folder on the camera, `localdata`, where it may keep files. The camera keeps it when the app is upgraded, and removes it with the app. The reference is the whole gray picture, one byte per pixel, saved as it is: 640x360 bytes on a camera that offers that size, 1920x1080 on some cameras. So you can move the area later without a new reference.

The file name has the camera view and the frame size in it, such as `reference-1-640x360.gray`: a reference of another view or size is no use. When you change `Camera`, the app looks for that view's own reference, or takes a new one. `g_file_set_contents()` from GLib writes the whole file in one go, and `g_file_get_contents()` reads it back.

### 3. "Do this once" with a setting

```cpp
if (config.new_reference || !have_reference) {
    now.copyTo(reference);
    save_reference(reference_file, reference);
    if (config.new_reference) {
        save_setting(params, "NewReference", "no", NULL);
    }
```

The page's **This is normal** button sets `NewReference` to `yes`. The app takes the reference, and sets it back to `no`. The page needs no server in the app, as in lesson 2, and `cam.sh set ocv_change NewReference yes` does the same.

`copyTo` copies the picture. A plain `reference = now` would only share it: OpenCV images share their pixels until you copy them.

### 4. Light

This method sees every change in brightness, so light counts as a change too: a cloud, a lamp switched on, the camera switching to night mode. To see it, change the picture's brightness for a moment, in the camera's **Video -> Image** settings: the whole area changes.

That's the limit of comparing pixels with a fixed reference. It works well indoors, with steady light. Outdoors, take a new reference now and then, or see *Try it yourself*.

## Try it yourself

1. **Ignore the light.** Before comparing, make both areas equally bright: subtract each area's average brightness (`cv::mean`) from it. A cloud then changes little, a parked car still a lot.
2. **Learn slowly.** Instead of a fixed reference, let it follow the picture slowly with `cv::accumulateWeighted`. Slow changes, like daylight, then fade into the reference; fast ones, like a car, don't. It is called as `cv::accumulateWeighted(now, average, 0.05)`: `now` is the new picture, `average` is a `CV_32FC1` image of the same size that you make first (`cv::Mat::zeros(height, width, CV_32FC1)`), and the last number is how much of the new picture goes in each time, here 5%.
3. **Where?** Find the changed part with `cv::boundingRect(different)`, and log where it is. It returns a `cv::Rect`, the smallest box around all the white pixels. `different` is the picture of the area only, so the box is counted from the area's top-left corner, not from the picture's.
4. **Only for long changes.** Turn the event on only when the area has been different for a minute: a parked car, not one driving past.

## Build it with AI

An AI assistant can explain this app, change it, and help when something breaks. [Foundations lesson 6](https://axis.mohome.net/Axis_ACAP_Tutorials/06-ai/) sets up VS Code with GitHub Copilot for these repositories and shows how to review what it does; the prompts work in other AI assistants too. Try the *Change it* exercise below yourself first, then with the assistant, and compare.

**Understand it.** In **Ask** mode:

```text
Explain how lessons/04-change/app/main.cpp decides that the area has changed, and where it keeps the reference.
```

**Change it.** This is exercise 1 from *Try it yourself*. In **Agent** mode:

```text
In lessons/04-change/app/main.cpp, make the comparison ignore changes of the overall light: before comparing, subtract each area's own average brightness. Then build the lesson with ./build.sh and fix any errors.
```

**Check its work** before you keep it:

- Subtracting can go below 0, which an 8-bit image can't hold. The images must be converted to a signed or floating-point type first, or use `cv::absdiff` with the averages.
- The saved reference file stays the same: a plain gray picture.

**When it goes wrong**, paste the exact lines, not a description of them:

```text
After the change, the app always says 0% although I put a box in the area:
<paste the app's log lines>
```

> [!NOTE]
> **What we saw.** Copilot converted both areas to floating point before subtracting, so negative values work. On our camera, raising the image brightness from 50 to 95 made the area 100% different before the change, and 1 to 2% after it.

## If something goes wrong

<details>
<summary><code>Something went wrong</code> when you save the rule</summary>

The condition is **Area changed: details**. AXIS OS lets a rule use only an event with one data field, and that one has more. Choose **Area changed** instead.

</details>

<details>
<summary>The event goes on and off with the light</summary>

That's this method's limit: see *Light* above. Press **This is normal** again, raise `MinChange`, or do exercise 1.

</details>

<details>
<summary><code>Could not save localdata/reference-1-640x360.gray</code></summary>

The app couldn't write its file. Reinstall the app: the camera makes its `localdata` folder when the app is installed.

</details>

<details>
<summary>Always 100% after the camera restarted</summary>

The camera's view moved, or it switched between day and night mode. Press **This is normal** again.

</details>

## Axis's examples

Axis's own example code for the same thing, to compare with:

- [`using-opencv`](https://github.com/AxisCommunications/acap-native-sdk-examples/tree/main/using-opencv): building OpenCV and filtering frames with it.

## Next

That's the track. You've built OpenCV for a camera, and made three real tools with it. Combine them with what you know: show a gauge's value on the video with the [overlays track](https://axis.mohome.net/Axis_ACAP_Tutorial_Overlays/), send changes to Home Assistant with the [IoT track](https://axis.mohome.net/Axis_ACAP_Tutorial_IoT/), or use an AI model where rules aren't enough, with the [computer vision track](https://axis.mohome.net/Axis_ACAP_Tutorial_CV/).
