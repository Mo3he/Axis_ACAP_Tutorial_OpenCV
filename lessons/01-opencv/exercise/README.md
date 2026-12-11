# Exercise: 01-opencv

This is the lesson's app with 6 pieces taken out. Fill in each TODO, then build and install it as in the lesson. The [lesson](../README.md#build-it-yourself) explains each step; the finished code is in [../app](../app).

1. `app/Makefile`: Link OpenCV: add $(shell pkg-config --static --libs opencv4) before the other libraries. --static asks for everything a static OpenCV needs.

   <details><summary>Hint</summary>

   CXXFLAGS above already asks pkg-config for OpenCV's headers (--cflags opencv4). The libraries come from --libs, and the order matters: OpenCV first, then what it needs.

   </details>

2. `app/main.cpp`: Wrap the frame in two cv::Mat without copying it: gray, the Y plane, one byte per pixel (CV_8UC1); and uv, half as wide and high, two bytes per pixel (CV_8UC2), starting pitch * height bytes into data. In both, each row is pitch bytes long.

   <details><summary>Hint</summary>

   cv::Mat(rows, cols, type, data, step): rows come first, and step is the row pitch in bytes. Cast to size_t before multiplying pitch by height.

   </details>

3. `app/main.cpp`: Turn the two planes into one color image in bgr with cv::cvtColorTwoPlane() and the conversion cv::COLOR_YUV2BGR_NV12.

   <details><summary>Hint</summary>

   The arguments are the Y plane, the UV plane, the result and the conversion. OpenCV makes bgr the right size itself.

   </details>

4. `app/main.cpp`: The brightness: the average of the gray image, with cv::mean().

   <details><summary>Hint</summary>

   cv::mean() returns a cv::Scalar, one average per channel. gray has one channel: [0].

   </details>

5. `app/main.cpp`: The color in the middle: a cv::Rect of 40 by 40 pixels around the center of the picture, and cv::mean() of that part of bgr.

   <details><summary>Hint</summary>

   cv::Rect(x, y, width, height) starts at its top-left corner. bgr(rect) is a view of that part of the image, not a copy.

   </details>

6. `app/main.cpp`: Mark the edges of gray in edges with cv::Canny(), with the thresholds 50 and 150.

   <details><summary>Hint</summary>

   Canny works on a gray image and writes white (255) where it finds an edge; cv::countNonZero() on the next line counts them.

   </details>

To compare your files with the lesson's, run `./check.sh` in this folder. It shows only the lines that differ.

This folder is generated from the lesson by `tools/exercises.mjs`; change the lesson and `exercise.json`, not these files.
