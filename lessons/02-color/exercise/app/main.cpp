// OpenCV 2: check the color of an area, and send an event when it matches.
//
// On the app's settings page you pick an area of the picture, and the color
// it should have. Once a second the app checks: is the area's average color
// within Tolerance of that color?
// The answer is a stateful event, "Color matches", which any camera rule can
// use: a warning light that is red instead of green, a missing colored part
// on a conveyor, a door left open.
//
// Settings (on the settings page, or with cam.sh set):
//   Area       left,top,width,height of the area, in percent of the picture
//   Color      the target color as #rrggbb; empty means "take the area's
//              color now"
//   Tolerance  how far each of red, green and blue may be from the target
//   Camera     which view to look at: 1, or a view area such as 2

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

#define APP_NAME "ocv_color"
#define APP_LABEL "OpenCV 2 Color"
#define WIDTH 640
#define HEIGHT 360
#define FPS 5
// A new answer must last this many seconds before the event follows it, so a
// hand waved past the area doesn't switch it off and on again.
#define STEADY_SECONDS 2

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
static gint64 last_setting = 0;  // when the camera last sent one, in microseconds

static void on_setting(const gchar* name, const gchar* value, gpointer) {
    // The name comes as root.<app>.<setting>.
    // TODO 1: Keep the new value in settings_now, under the setting's short name: the part after
    //    the last dot. value can be NULL: then store an empty string.
    last_setting                       = g_get_monotonic_time();
}

// A settings page can save several settings at once, and the camera sends them
// one by one, waiting for the app each time. If the app saves a setting of its
// own in between, it waits for the camera while the camera waits for the app:
// 20 seconds for each setting still to come. So the app first lets the camera
// finish: true once no setting came for half a second.
static bool settings_settled() {
    return g_get_monotonic_time() - last_setting > G_USEC_PER_SEC / 2;
}

static void watch_setting(AXParameter* params, const char* name) {
    gchar* value = NULL;
    if (ax_parameter_get(params, name, &value, NULL)) {
        settings_now[name] = value;
    }
    g_free(value);
    GError* error = NULL;
    // TODO 2: Ask the camera to call on_setting() whenever this setting changes, with
    //    ax_parameter_register_callback(). If that fails, log a warning with the error's message
    //    and free the error.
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

// Saves a setting, and keeps settings_now in step until the camera's call.
static gboolean save_setting(AXParameter* params, const char* name, const char* value, GError** error) {
    settings_now[name] = value;
    return ax_parameter_set(params, name, value, TRUE, error);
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

// The settings the frame loop works with, from settings_now.
struct Settings {
    cv::Rect area;     // in pixels
    bool have_color;   // false: learn the color now
    cv::Scalar color;  // blue, green, red: the order OpenCV keeps colors in
    int tolerance;
};

// "40,40,20,20" (percent) to a rectangle in pixels, inside the picture.
static cv::Rect parse_area(const char* text, int width, int height) {
    double x = 40, y = 40, w = 20, h = 20;
    if (sscanf(text, "%lf,%lf,%lf,%lf", &x, &y, &w, &h) != 4) {
        syslog(LOG_WARNING, "Area '%s' is not left,top,width,height; using 40,40,20,20", text);
        x = y = 40;
        w = h = 20;
    }
    // TODO 3: Turn the percentages x, y, w and h into a cv::Rect in pixels, and keep only the part
    //    inside the picture.
    cv::Rect area;
    if (area.width < 2 || area.height < 2) {
        area = cv::Rect(width / 2 - 10, height / 2 - 10, 20, 20);
    }
    return area;
}

static void read_settings(int width, int height, Settings* settings) {
    gchar* value = NULL;
    if (get_setting("Area", &value)) {
        settings->area = parse_area(value, width, height);
    }
    g_free(value);

    unsigned r = 0, g = 0, b = 0;
    value                = NULL;
    settings->have_color = get_setting("Color", &value) && sscanf(value, "#%02x%02x%02x", &r, &g, &b) == 3;
    settings->color      = cv::Scalar(b, g, r);
    g_free(value);

    value               = NULL;
    settings->tolerance = 30;
    if (get_setting("Tolerance", &value)) {
        settings->tolerance = CLAMP(atoi(value), 1, 255);
    }
    g_free(value);
}

static void to_hex(const cv::Scalar& bgr, char hex[8]) {
    snprintf(hex, 8, "#%02x%02x%02x", (int)bgr[2], (int)bgr[1], (int)bgr[0]);
}

// Declare a stateful event, as in Foundations lesson 3. "active" is the state.
// AXIS OS lets a camera rule use only an event with one data field, so the app
// declares two events: one with "active" alone, and one with "color" too, which
// tells MQTT and other apps the color that was seen.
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
        ax_event_key_value_set_add_key_value(set, "color", NULL, "", AX_VALUE_TYPE_STRING, NULL);
        ax_event_key_value_set_mark_as_data(set, "color", NULL, NULL);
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
    guint rule;     // "Color matches": on/off only, for camera rules
    guint details;  // "Color matches: details": with the color seen
} EventIds;

static EventIds declare_events(AXEventHandler* events) {
    EventIds ids = {declare(events, "ColorMatchRule", "Color matches", FALSE),
                    declare(events, "ColorMatch", "Color matches: details", TRUE)};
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

static void send_event(AXEventHandler* events, EventIds ids, gboolean active, const char* color) {
    AXEventKeyValueSet* set = ax_event_key_value_set_new();
    ax_event_key_value_set_add_key_value(set, "active", NULL, &active, AX_VALUE_TYPE_BOOL, NULL);
    send_one(events, ids.rule, set);
    ax_event_key_value_set_add_key_value(set, "color", NULL, color, AX_VALUE_TYPE_STRING, NULL);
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
    for (const char* name : {"Camera", "Area", "Color", "Tolerance"}) {
        watch_setting(params, name);
    }
    AXEventHandler* events = ax_event_handler_new();
    EventIds event_ids     = declare_events(events);

    // 1. Frames, as in lesson 1.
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

    Settings config = {cv::Rect(), false, cv::Scalar(), 30};
    bool matching   = false;  // the state the event has
    bool announced  = false;
    int steady      = 0;  // seconds the other answer has lasted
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

        // axevent works through GLib's main loop, which this app doesn't run
        // (it waits for frames instead). Let GLib handle whatever is pending,
        // such as finishing the event declaration, after each frame.
        while (g_main_context_iteration(NULL, FALSE)) {
        }

        if (frame++ % FPS == 0 && settings_settled()) {
            // Another camera view: exit, and the camera starts the app again
            // (runMode respawn), with a stream from the new view.
            if (read_camera() != camera) {
                syslog(LOG_INFO, "Camera changed, restarting");
                break;
            }
            read_settings(width, height, &config);

            // 2. The area's average color. Only the area is turned into
            //    color. Its corners are made even (& ~1), because each U, V
            //    pair covers 2x2 pixels.
            uint8_t* data = (uint8_t*)vdo_buffer_get_data(buffer);
            cv::Mat gray(height, width, CV_8UC1, data, pitch);
            cv::Mat uv(height / 2, width / 2, CV_8UC2, data + (size_t)pitch * height, pitch);
            // TODO 4: Turn only the area into color, in area_bgr: make its corners even (& ~1),
            //    then cv::cvtColorTwoPlane() of that part of gray and the same part of uv, at half
            //    the size.
            cv::Mat area_bgr;
            cv::Scalar seen = cv::mean(area_bgr);
            for (int i = 0; i < 3; i++) {
                seen[i] = std::round(seen[i]);  // whole numbers, as in #rrggbb
            }
            char seen_hex[8];
            to_hex(seen, seen_hex);

            // 3. No target color yet: learn this one, and save it.
            if (!config.have_color) {
                GError* perror = NULL;
                if (!save_setting(params, "Color", seen_hex, &perror)) {
                    syslog(LOG_WARNING, "Could not save the color: %s", perror->message);
                    g_error_free(perror);
                }
                config.color      = seen;
                config.have_color = true;
                syslog(LOG_INFO, "Learned the target color %s", seen_hex);
            }

            // 4. Compare: the biggest difference of blue, green and red.
            int difference = 0;
            // TODO 5: The difference is the biggest of the three: blue, green and red, each the
            //    distance between seen and config.color.
            bool match = difference <= config.tolerance;
            char target_hex[8];
            to_hex(config.color, target_hex);
            syslog(LOG_INFO, "Area %s, target %s, difference %d (tolerance %d): %s", seen_hex,
                   target_hex, difference, config.tolerance, match ? "match" : "no match");

            // 5. Follow the answer once it has lasted STEADY_SECONDS.
            // TODO 6: Count in steady how many seconds in a row the answer, match, has differed
            //    from matching: back to 0 as soon as they agree.
            if (steady >= STEADY_SECONDS) {
                matching  = match;
                steady    = 0;
                announced = true;
                send_event(events, event_ids, matching, seen_hex);
                syslog(LOG_INFO, "Event: the color %s", matching ? "matches" : "no longer matches");
            } else if (!announced && frame > FPS) {
                // Tell the camera the starting state once the declaration is
                // in place, a second after the start.
                announced = true;
                send_event(events, event_ids, matching, seen_hex);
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

    if (matching) {
        send_event(events, event_ids, FALSE, "");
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
