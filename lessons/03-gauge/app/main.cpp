// OpenCV 3: read a dial gauge, such as a pressure or temperature gauge.
//
// On the settings page you click three points on the gauge: its center, the
// lowest mark and the highest mark. Once a second the app finds the needle
// and turns its angle into a value on the gauge's scale, such as 4.7 bar.
// When the value goes above AlarmAbove, it sends a stateful event, "Gauge
// above limit", which any camera rule can use.
//
// Settings (on the settings page, or with cam.sh set):
//   Center, Min, Max      x,y of the three points, in percent of the picture
//   Clockwise             yes if the needle goes clockwise from Min to Max
//   MinValue, MaxValue    the values at the Min and Max marks
//   AlarmAbove            the event is on while the value is above this
//   Camera                which view to look at: 1, or a view area such as 2

#include <axsdk/axevent.h>
#include <axsdk/axparameter.h>
#include <cmath>
#include <glib.h>
#include <map>
#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <syslog.h>
#include <vdo-buffer.h>
#include <vdo-channel.h>
#include <vdo-error.h>
#include <vdo-map.h>
#include <vdo-stream.h>
#include <vdo-types.h>

#define APP_NAME "ocv_gauge"
#define APP_LABEL "OpenCV 3 Gauge"
#define WIDTH 640
#define HEIGHT 360
#define FPS 5
#define STEADY_SECONDS 2
// The needle is looked for between these parts of the radius: outside the
// hub in the middle, and inside the numbers and marks at the edge.
#define RAY_FROM 0.25
#define RAY_TO 0.65
#define RAY_POINTS 30
// At least this part of the ray must be dark to count as the needle.
#define MIN_DARK 0.7

static volatile sig_atomic_t running = 1;

static void on_signal(int) {
    running = 0;
}

// The settings, as the camera last sent them. Asking the camera each time,
// with ax_parameter_get(), can stall the app: right after a settings page
// saved several settings at once, the camera took a whole minute to answer,
// and no frames were looked at meanwhile. So the app asks once, at the start,
// and the camera calls on_setting() with each new value. The call comes from
// g_main_context_iteration() in the frame loop.
static std::map<std::string, std::string> settings_now;

static void on_setting(const gchar* name, const gchar* value, gpointer) {
    // The name comes as root.<app>.<setting>.
    const char* dot                    = strrchr(name, '.');
    settings_now[dot ? dot + 1 : name] = value ? value : "";
}

static void watch_setting(AXParameter* params, const char* name) {
    gchar* value = NULL;
    if (ax_parameter_get(params, name, &value, NULL)) {
        settings_now[name] = value;
    }
    g_free(value);
    GError* error = NULL;
    if (!ax_parameter_register_callback(params, name, on_setting, NULL, &error)) {
        syslog(LOG_WARNING, "Could not watch the setting %s: %s", name, error->message);
        g_error_free(error);
    }
}

// Like ax_parameter_get(), from settings_now: FALSE if the setting is missing.
static gboolean get_setting(const char* name, gchar** value) {
    auto found = settings_now.find(name);
    if (found == settings_now.end()) {
        return FALSE;
    }
    *value = g_strdup(found->second.c_str());
    return TRUE;
}

// Camera: which view the app looks at. 1 is the camera's first view; with
// view areas set up, the next numbers are the view areas.
static unsigned read_camera() {
    gchar* value    = NULL;
    unsigned camera = 1;
    if (get_setting("Camera", &value)) {
        camera = CLAMP(atoi(value), 1, 8);
    }
    g_free(value);
    return camera;
}

struct Settings {
    cv::Point2d center, min, max;  // in pixels
    bool clockwise;
    double min_value, max_value, alarm_above;
};

// "50,50" (percent) to a point in pixels.
static cv::Point2d parse_point(const char* text, int width, int height) {
    double x = 50, y = 50;
    if (sscanf(text, "%lf,%lf", &x, &y) != 2) {
        syslog(LOG_WARNING, "'%s' is not x,y; using 50,50", text);
    }
    return cv::Point2d(x * width / 100, y * height / 100);
}

static gchar* get(const char* name, const char* fallback) {
    gchar* value = NULL;
    if (!get_setting(name, &value)) {
        value = g_strdup(fallback);
    }
    return value;
}

static void read_settings(int width, int height, Settings* s) {
    g_autofree gchar* center    = get("Center", "50,50");
    g_autofree gchar* min       = get("Min", "35,70");
    g_autofree gchar* max       = get("Max", "65,70");
    g_autofree gchar* clockwise = get("Clockwise", "yes");
    g_autofree gchar* min_value = get("MinValue", "0");
    g_autofree gchar* max_value = get("MaxValue", "100");
    g_autofree gchar* alarm     = get("AlarmAbove", "80");
    s->center                   = parse_point(center, width, height);
    s->min                      = parse_point(min, width, height);
    s->max                      = parse_point(max, width, height);
    s->clockwise                = g_strcmp0(clockwise, "yes") == 0;
    s->min_value                = g_ascii_strtod(min_value, NULL);
    s->max_value                = g_ascii_strtod(max_value, NULL);
    s->alarm_above              = g_ascii_strtod(alarm, NULL);
}

// The direction from `from` to `to`, in degrees: 0 is right, 90 is down
// (the picture's y grows downwards), so the angle grows clockwise.
static double angle_of(cv::Point2d from, cv::Point2d to) {
    return std::atan2(to.y - from.y, to.x - from.x) * 180 / CV_PI;
}

// Find the needle. Returns how far along the scale it points, from 0 (the
// Min mark) to 1 (the Max mark), or -1 if no needle was found. `dark_part`
// tells how much of the best ray was dark.
static double read_gauge(const cv::Mat& gray, const Settings& s, double* dark_part) {
    double radius = (cv::norm(s.min - s.center) + cv::norm(s.max - s.center)) / 2;
    *dark_part    = 0;
    if (radius < 10) {
        return -1;
    }

    // 1. Cut out the gauge, and smooth it a little against noise.
    cv::Rect box(s.center.x - radius, s.center.y - radius, 2 * radius + 1, 2 * radius + 1);
    box &= cv::Rect(0, 0, gray.cols, gray.rows);
    if (box.width < 3 || box.height < 3) {
        return -1;  // the gauge is outside the picture
    }
    cv::Mat gauge;
    cv::GaussianBlur(gray(box), gauge, cv::Size(5, 5), 0);

    // 2. Mark the dark parts: a pixel becomes white (255) when it is darker
    //    than the pixels around it. Comparing with the surroundings, instead
    //    of with one fixed level, keeps working when the light changes.
    int block = MAX(11, (int)(radius / 2) | 1);  // an odd size, bigger than the needle is wide
    cv::Mat dark;
    cv::adaptiveThreshold(gauge, dark, 255, cv::ADAPTIVE_THRESH_MEAN_C, cv::THRESH_BINARY_INV, block,
                          10);

    // 3. Walk from the Min mark to the Max mark, half a degree at a time, and
    //    count the dark points on a ray from the center. The needle is the
    //    ray that is dark nearly all the way.
    cv::Point2d center = s.center - cv::Point2d(box.x, box.y);
    double start       = angle_of(s.center, s.min);
    double direction   = s.clockwise ? 1 : -1;
    double sweep       = std::fmod(direction * (angle_of(s.center, s.max) - start) + 720, 360);
    if (sweep < 1) {
        sweep = 360;
    }
    int best = 0;
    double first_best = 0, last_best = 0;
    bool in_best_run  = false;
    // Look 10 degrees past both ends too, for a needle resting below Min.
    for (double t = -10; t <= sweep + 10; t += 0.5) {
        double a = (start + direction * t) * CV_PI / 180;
        int count = 0;
        for (int i = 0; i < RAY_POINTS; i++) {
            double r = radius * (RAY_FROM + (RAY_TO - RAY_FROM) * i / (RAY_POINTS - 1));
            int x    = cvRound(center.x + r * std::cos(a));
            int y    = cvRound(center.y + r * std::sin(a));
            if (x >= 0 && y >= 0 && x < dark.cols && y < dark.rows && dark.at<uchar>(y, x)) {
                count++;
            }
        }
        // A wide needle gives several best rays side by side: keep the first
        // and last of them, and use the middle.
        if (count > best) {
            best        = count;
            first_best  = last_best = t;
            in_best_run = true;
        } else if (count == best && in_best_run) {
            last_best = t;
        } else {
            in_best_run = false;
        }
    }

    *dark_part = (double)best / RAY_POINTS;
    if (*dark_part < MIN_DARK) {
        return -1;
    }
    return CLAMP((first_best + last_best) / 2 / sweep, 0.0, 1.0);
}

// Declare a stateful event, as in lesson 2. "active" is the state. AXIS OS lets
// a camera rule use only an event with one data field, so the app declares two
// events: one with "active" alone, and one with "value" too, for MQTT and
// other apps.
static guint declare(AXEventHandler* events, const char* name, const char* nice_name,
                     gboolean details) {
    AXEventKeyValueSet* set = ax_event_key_value_set_new();
    gboolean off            = FALSE;
    ax_event_key_value_set_add_key_value(set, "topic0", "tnsaxis", "CameraApplicationPlatform",
                                         AX_VALUE_TYPE_STRING, NULL);
    ax_event_key_value_set_add_key_value(set, "topic1", "tnsaxis", APP_NAME, AX_VALUE_TYPE_STRING,
                                         NULL);
    ax_event_key_value_set_add_nice_names(set, "topic1", "tnsaxis", APP_NAME, APP_LABEL, NULL);
    ax_event_key_value_set_add_key_value(set, "topic2", "tnsaxis", name, AX_VALUE_TYPE_STRING,
                                         NULL);
    ax_event_key_value_set_add_nice_names(set, "topic2", "tnsaxis", name, nice_name, NULL);
    ax_event_key_value_set_add_key_value(set, "active", NULL, &off, AX_VALUE_TYPE_BOOL, NULL);
    ax_event_key_value_set_mark_as_data(set, "active", NULL, NULL);
    if (details) {
        gdouble zero            = 0;
        ax_event_key_value_set_add_key_value(set, "value", NULL, &zero, AX_VALUE_TYPE_DOUBLE, NULL);
        ax_event_key_value_set_mark_as_data(set, "value", NULL, NULL);
    }

    guint id      = 0;
    GError* error = NULL;
    if (!ax_event_handler_declare(events, set, FALSE, &id, NULL, NULL, &error)) {
        syslog(LOG_ERR, "Could not declare the event: %s", error->message);
        exit(EXIT_FAILURE);
    }
    ax_event_key_value_set_free(set);
    return id;
}

// The two events: the same state, without and with the details.
typedef struct {
    guint rule;     // "Gauge above limit": on/off only, for camera rules
    guint details;  // "Gauge above limit: details": with the value
} EventIds;

static EventIds declare_events(AXEventHandler* events) {
    EventIds ids = {declare(events, "GaugeHighRule", "Gauge above limit", FALSE),
                    declare(events, "GaugeHigh", "Gauge above limit: details", TRUE)};
    return ids;
}

static void send_one(AXEventHandler* events, guint id, AXEventKeyValueSet* set) {
    AXEvent* event = ax_event_new2(set, NULL);
    GError* error  = NULL;
    if (!ax_event_handler_send_event(events, id, event, &error)) {
        syslog(LOG_WARNING, "Could not send the event: %s", error->message);
        g_error_free(error);
    }
    ax_event_free(event);
}

static void send_event(AXEventHandler* events, EventIds ids, gboolean active, gdouble value) {
    AXEventKeyValueSet* set = ax_event_key_value_set_new();
    ax_event_key_value_set_add_key_value(set, "active", NULL, &active, AX_VALUE_TYPE_BOOL, NULL);
    send_one(events, ids.rule, set);
    ax_event_key_value_set_add_key_value(set, "value", NULL, &value, AX_VALUE_TYPE_DOUBLE, NULL);
    send_one(events, ids.details, set);
    ax_event_key_value_set_free(set);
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
    openlog(APP_NAME, LOG_PID, LOG_USER);
    signal(SIGTERM, on_signal);
    signal(SIGINT, on_signal);

    g_autoptr(GError) error = NULL;
    AXParameter* params     = ax_parameter_new(APP_NAME, &error);
    if (!params) {
        syslog(LOG_ERR, "Could not open the settings: %s", error->message);
        return EXIT_FAILURE;
    }
    for (const char* name : {"Camera", "Center", "Min", "Max", "Clockwise", "MinValue", "MaxValue", "AlarmAbove"}) {
        watch_setting(params, name);
    }
    AXEventHandler* events = ax_event_handler_new();
    EventIds event_ids     = declare_events(events);

    // Frames, as in lesson 1.
    g_autoptr(VdoMap) settings = vdo_map_new();
    unsigned camera            = read_camera();
    vdo_map_set_uint32(settings, "channel", camera);
    VdoPair32u resolution = choose_size(camera);
    vdo_map_set_uint32(settings, "format", VDO_FORMAT_YUV);
    vdo_map_set_string(settings, "subformat", "NV12");
    vdo_map_set_pair32u(settings, "resolution", resolution);
    vdo_map_set_double(settings, "framerate", FPS);
    g_autoptr(VdoStream) stream = vdo_stream_new(settings, NULL, &error);
    if (!stream) {
        syslog(LOG_ERR, "Could not create the VDO stream: %s", error->message);
        return EXIT_FAILURE;
    }
    g_autoptr(VdoMap) info = vdo_stream_get_info(stream, &error);
    if (!info) {
        syslog(LOG_ERR, "Could not read stream info: %s", error->message);
        return EXIT_FAILURE;
    }
    int width  = vdo_map_get_uint32(info, "width", WIDTH);
    int height = vdo_map_get_uint32(info, "height", HEIGHT);
    int pitch  = vdo_map_get_uint32(info, "pitch", width);
    syslog(LOG_INFO, "Camera %u, frames: %dx%d NV12, row pitch %d", camera, width, height, pitch);

    // Tell the settings page the frame size, so it shows the same picture.
    char frame_size[32];
    snprintf(frame_size, sizeof(frame_size), "%dx%d", width, height);
    ax_parameter_set(params, "FrameSize", frame_size, TRUE, NULL);
    if (!vdo_stream_start(stream, &error)) {
        syslog(LOG_ERR, "Could not start the stream: %s", error->message);
        return EXIT_FAILURE;
    }

    Settings config = {};
    bool high       = false;  // the state the event has
    bool announced  = false;
    int steady      = 0;
    double value    = 0;
    unsigned frame  = 0;

    while (running) {
        g_autoptr(VdoBuffer) buffer = vdo_stream_get_buffer(stream, &error);
        if (!buffer) {
            if (!running) {
                break;
            }
            if (g_error_matches(error, VDO_ERROR, VDO_ERROR_NO_DATA)) {
                g_clear_error(&error);
                continue;
            }
            if (vdo_error_is_expected(&error)) {
                syslog(LOG_INFO, "Video restarted (%s), exiting", error->message);
                break;
            }
            syslog(LOG_ERR, "Could not get a frame: %s", error->message);
            return EXIT_FAILURE;
        }

        // Let GLib finish pending axevent work, as in lesson 2.
        while (g_main_context_iteration(NULL, FALSE)) {
        }

        if (frame++ % FPS == 0) {
            // Another camera view: exit, and the camera starts the app again
            // (runMode respawn), with a stream from the new view.
            if (read_camera() != camera) {
                syslog(LOG_INFO, "Camera changed, restarting");
                break;
            }
            read_settings(width, height, &config);

            // The gauge needs no color: the Y plane is the gray image.
            cv::Mat gray(height, width, CV_8UC1, vdo_buffer_get_data(buffer), pitch);
            double dark_part = 0;
            double fraction  = read_gauge(gray, config, &dark_part);
            if (fraction < 0) {
                syslog(LOG_INFO, "No needle found (best ray %.0f%% dark): check the three points",
                       dark_part * 100);
            } else {
                value = config.min_value + fraction * (config.max_value - config.min_value);
                syslog(LOG_INFO, "Needle at %.1f%% of the scale: value %.2f (alarm above %g)",
                       fraction * 100, value, config.alarm_above);

                // Follow the answer once it has lasted STEADY_SECONDS.
                bool above = value > config.alarm_above;
                steady     = above == high ? 0 : steady + 1;
                if (steady >= STEADY_SECONDS) {
                    high      = above;
                    steady    = 0;
                    announced = true;
                    send_event(events, event_ids, high, value);
                    syslog(LOG_INFO, "Event: the value is %s %g", high ? "above" : "back below",
                           config.alarm_above);
                }
            }
            if (!announced && frame > FPS) {
                announced = true;
                send_event(events, event_ids, high, value);
            }
        }

        if (!vdo_stream_buffer_unref(stream, &buffer, &error)) {
            if (!vdo_error_is_expected(&error)) {
                syslog(LOG_ERR, "Could not return the buffer: %s", error->message);
                return EXIT_FAILURE;
            }
            g_clear_error(&error);
        }
    }

    if (high) {
        send_event(events, event_ids, FALSE, value);
    }
    // The main loop sends the events, so give it a turn for this last one.
    while (g_main_context_iteration(NULL, FALSE)) {
    }
    // The events are not undeclared here, nor the handler freed: with the main
    // loop stopped, those calls wait 2 seconds for each event. The camera
    // removes the events when the app is gone.
    ax_parameter_free(params);
    syslog(LOG_INFO, "Stopped");
    return EXIT_SUCCESS;
}
