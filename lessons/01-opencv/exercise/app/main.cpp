// OpenCV 1: look at video frames with the OpenCV library.
//
// The app asks VDO for a small YUV (NV12) stream, as in the computer vision
// track's lesson 1, and hands each frame to OpenCV without copying it. Once a
// second it logs three things that OpenCV measures:
//
//   brightness  average of the gray image, 0 (black) to 255 (white)
//   center      the average color of a small square in the middle
//   edges       how much of the picture is edges (sharp changes), in percent
//
// Hold something colorful in front of the camera, or cover the lens, and
// watch the numbers change in the App log.
//
// OpenCV is a C++ library, so this file is C++. Apart from cv:: in front of
// OpenCV's names, it reads like the C in the other lessons.

#include <cmath>
#include <glib.h>
#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>
#include <signal.h>
#include <syslog.h>
#include <vdo-buffer.h>
#include <vdo-channel.h>
#include <vdo-error.h>
#include <vdo-map.h>
#include <vdo-stream.h>
#include <vdo-types.h>

#define WIDTH 640
#define HEIGHT 360
#define FPS 5

static volatile sig_atomic_t running = 1;

static void on_signal(int) {
    running = 0;
}

// VDO gives the sizes the camera offers. Ask for the smallest one at least
// WIDTH x HEIGHT, in the same 16:9 shape: asked for a size it doesn't offer,
// a camera may give a much bigger one, such as 1920x1080, which takes longer
// to look at. If the camera lists no sizes, ask for WIDTH x HEIGHT.
static VdoPair32u choose_size(unsigned channel) {
    VdoPair32u size          = {.w = WIDTH, .h = HEIGHT};
    g_autoptr(GError) error  = NULL;
    g_autoptr(VdoChannel) ch = vdo_channel_get(channel, &error);
    g_autoptr(VdoMap) filter = vdo_map_new();
    vdo_map_set_uint32(filter, "format", VDO_FORMAT_YUV);
    vdo_map_set_string(filter, "subformat", "NV12");
    vdo_map_set_string(filter, "aspect_ratio", "16:9");
    VdoResolutionSet* set = ch ? vdo_channel_get_resolutions(ch, filter, &error) : NULL;
    if (!set) {
        syslog(LOG_WARNING, "Could not list the camera's sizes (%s); asking for %dx%d", error->message, WIDTH, HEIGHT);
        return size;
    }
    guint best = 0;  // the smallest area that fits, in pixels
    for (gsize i = 0; i < set->count; i++) {
        VdoResolution r = set->resolutions[i];
        if (r.width >= WIDTH && r.height >= HEIGHT && (best == 0 || r.width * r.height < best)) {
            best   = r.width * r.height;
            size.w = r.width;
            size.h = r.height;
        }
    }
    if (best == 0) {
        // Some cameras list no 16:9 sizes, such as the AXIS Q1961-TE thermal
        // camera, but still give frames of the size asked for.
        syslog(LOG_INFO, "The camera lists no 16:9 size from %dx%d; asking for %dx%d", WIDTH, HEIGHT, WIDTH, HEIGHT);
    } else {
        syslog(LOG_INFO, "The camera offers %zu sizes in 16:9; the smallest from %dx%d is %ux%u", set->count, WIDTH,
               HEIGHT, size.w, size.h);
    }
    g_free(set);
    return size;
}

int main() {
    openlog("ocv_hello", LOG_PID, LOG_USER);
    signal(SIGTERM, on_signal);
    signal(SIGINT, on_signal);
    syslog(LOG_INFO, "OpenCV %s", CV_VERSION);

    // 1. Ask VDO for small NV12 frames, five a second.
    g_autoptr(GError) error    = NULL;
    g_autoptr(VdoMap) settings = vdo_map_new();
    VdoPair32u resolution      = choose_size(1);
    vdo_map_set_uint32(settings, "format", VDO_FORMAT_YUV);
    vdo_map_set_string(settings, "subformat", "NV12");
    vdo_map_set_pair32u(settings, "resolution", resolution);
    vdo_map_set_double(settings, "framerate", FPS);

    g_autoptr(VdoStream) stream = vdo_stream_new(settings, NULL, &error);
    if (!stream) {
        syslog(LOG_ERR, "Could not create the VDO stream: %s", error->message);
        return EXIT_FAILURE;
    }
    // VDO may adjust what we asked for, so read back what we actually got.
    g_autoptr(VdoMap) info = vdo_stream_get_info(stream, &error);
    if (!info) {
        syslog(LOG_ERR, "Could not read stream info: %s", error->message);
        return EXIT_FAILURE;
    }
    int width  = vdo_map_get_uint32(info, "width", WIDTH);
    int height = vdo_map_get_uint32(info, "height", HEIGHT);
    int pitch  = vdo_map_get_uint32(info, "pitch", width);
    syslog(LOG_INFO, "Frames: %dx%d NV12, row pitch %d", width, height, pitch);

    if (!vdo_stream_start(stream, &error)) {
        syslog(LOG_ERR, "Could not start the stream: %s", error->message);
        return EXIT_FAILURE;
    }

    unsigned frame = 0;
    while (running) {
        g_autoptr(VdoBuffer) buffer = vdo_stream_get_buffer(stream, &error);
        if (!buffer) {
            // A stop signal interrupts the wait for a frame: just stop.
            if (!running) {
                break;
            }
            if (g_error_matches(error, VDO_ERROR, VDO_ERROR_NO_DATA)) {
                g_clear_error(&error);
                continue;
            }
            // "Expected" errors happen when the camera reconfigures video,
            // for example when someone changes the image rotation.
            if (vdo_error_is_expected(&error)) {
                syslog(LOG_INFO, "Video restarted (%s), exiting", error->message);
                return EXIT_SUCCESS;
            }
            syslog(LOG_ERR, "Could not get a frame: %s", error->message);
            return EXIT_FAILURE;
        }

        // Look at one frame per second and skip the others.
        if (frame++ % FPS == 0) {
            int64 start   = cv::getTickCount();
            uint8_t* data = (uint8_t*)vdo_buffer_get_data(buffer);

            // 2. Wrap the frame in cv::Mat images. A Mat made from a pointer
            //    uses that memory as it is: nothing is copied. NV12 is two
            //    planes, both with the same row pitch:
            //      Y   one byte per pixel, the brightness: a gray image
            //      UV  half as wide and high, two bytes (U, V) per 2x2 pixels
            // TODO 2: Wrap the frame in two cv::Mat without copying it: gray, the Y plane, one
            //    byte per pixel (CV_8UC1); and uv, half as wide and high, two bytes per pixel
            //    (CV_8UC2), starting pitch * height bytes into data. In both, each row is pitch
            //    bytes long.
            cv::Mat gray, uv;

            // 3. Turn the two planes into a color image. OpenCV keeps colors
            //    in the order blue, green, red (BGR).
            cv::Mat bgr;
            // TODO 3: Turn the two planes into one color image in bgr with cv::cvtColorTwoPlane()
            //    and the conversion cv::COLOR_YUV2BGR_NV12.

            // 4. Measure. cv::mean averages every pixel in an image, or in
            //    part of it: bgr(rect) is a view of the rectangle, not a copy.
            // TODO 4: The brightness: the average of the gray image, with cv::mean().
            double brightness = 0;
            // TODO 5: The color in the middle: a cv::Rect of 40 by 40 pixels around the center of
            //    the picture, and cv::mean() of that part of bgr.
            cv::Scalar color;
            for (int i = 0; i < 3; i++) {
                color[i] = std::round(color[i]);  // whole numbers, as in #rrggbb
            }

            // Canny marks the edges, the outlines of things, in white.
            cv::Mat edges;
            // TODO 6: Mark the edges of gray in edges with cv::Canny(), with the thresholds 50 and
            //    150.
            double edge_percent = 100.0 * cv::countNonZero(edges) / (width * height);

            double ms = (cv::getTickCount() - start) * 1000.0 / cv::getTickFrequency();
            syslog(LOG_INFO,
                   "brightness %3.0f   center #%02x%02x%02x (R %3.0f G %3.0f B %3.0f)   "
                   "edges %4.1f%%   [%.1f ms]",
                   brightness,
                   (int)color[2],
                   (int)color[1],
                   (int)color[0],
                   color[2],
                   color[1],
                   color[0],
                   edge_percent,
                   ms);
            // The Mats are freed on their own at the end of this block.
        }

        // Give the buffer back so VDO can fill it with a new frame.
        if (!vdo_stream_buffer_unref(stream, &buffer, &error)) {
            if (!vdo_error_is_expected(&error)) {
                syslog(LOG_ERR, "Could not return the buffer: %s", error->message);
                return EXIT_FAILURE;
            }
            g_clear_error(&error);
        }
    }

    syslog(LOG_INFO, "Stopped");
    return EXIT_SUCCESS;
}
