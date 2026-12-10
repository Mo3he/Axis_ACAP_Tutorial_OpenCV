# Exercise: 02-color

This is the lesson's app with 6 pieces taken out. Fill in each TODO, then build and install it as in the lesson. The [lesson](../README.md#build-it-yourself) explains each step; the finished code is in [../app](../app).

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


To compare your files with the lesson's, run `./check.sh` in this folder. It shows only the lines that differ.

This folder is generated from the lesson by `tools/exercises.mjs`; change the lesson and `exercise.json`, not these files.
