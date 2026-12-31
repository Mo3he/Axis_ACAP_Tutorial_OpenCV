// OpenCV 4: notice when an area looks different from normal.
//
// You pick an area on the settings page, and press "This is normal" while it
// looks as it should: an empty parking space, a closed door, a full shelf.
// The app saves that view as its reference. Once a second it compares the
// area with the reference, and counts how much of it is different. When
// that is at least MinChange percent, it sends a stateful event, "Area
// changed", which any camera rule can use.
//
// Settings (on the settings page, or with cam.sh set):
//   Area          left,top,width,height of the area, in percent of the picture
//   MinChange     how much of the area must differ, in percent, for the event
//   NewReference  yes: save the current view as the reference (the app sets
//                 it back to no)
//   Camera        which view to look at: 1, or a view area such as 2

#include <axsdk/axevent.h>
#include <axsdk/axparameter.h>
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

#define APP_NAME "ocv_change"
#define APP_LABEL "OpenCV 4 Change"
#define WIDTH 640
#define HEIGHT 360
#define FPS 5
#define STEADY_SECONDS 2
// A pixel counts as different when its brightness differs this much.
#define PIXEL_DIFFERENCE 30
// The app's own folder for files it keeps. The camera keeps it when the app
// is upgraded, and removes it when the app is removed.
#define LOCALDATA "localdata"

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
    const char* dot                    = strrchr(name, '.');
    settings_now[dot ? dot + 1 : name] = value ? value : "";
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

struct Settings {
    cv::Rect area;  // in pixels
    int min_change;
    bool new_reference;
};

// "30,30,40,40" (percent) to a rectangle in pixels, as in lesson 2.
static cv::Rect parse_area(const char* text, int width, int height) {
    double x = 30, y = 30, w = 40, h = 40;
    if (sscanf(text, "%lf,%lf,%lf,%lf", &x, &y, &w, &h) != 4) {
        syslog(LOG_WARNING, "Area '%s' is not left,top,width,height; using 30,30,40,40", text);
        x = y = 30;
        w = h = 40;
    }
    cv::Rect area(x * width / 100, y * height / 100, w * width / 100, h * height / 100);
    area &= cv::Rect(0, 0, width, height);
    if (area.width < 2 || area.height < 2) {
        area = cv::Rect(width / 2 - 10, height / 2 - 10, 20, 20);
    }
    return area;
}

static void read_settings(int width, int height, Settings* s) {
    gchar* value = NULL;
    if (get_setting("Area", &value)) {
        s->area = parse_area(value, width, height);
    }
    g_free(value);
    value         = NULL;
    s->min_change = 20;
    if (get_setting("MinChange", &value)) {
        s->min_change = CLAMP(atoi(value), 1, 100);
    }
    g_free(value);
    value            = NULL;
    s->new_reference = get_setting("NewReference", &value) && g_strcmp0(value, "yes") == 0;
    g_free(value);
}

// The reference is the whole gray picture, so you can move the area later
// without taking a new one. It's saved as raw bytes, width x height pixels,
// in a file named after the camera view and the size, such as
// localdata/reference-1-640x360.gray: another view needs its own reference.
static bool load_reference(const char* path, cv::Mat& reference) {
    gchar* contents = NULL;
    gsize size      = 0;
    if (!g_file_get_contents(path, &contents, &size, NULL)) {
        return false;
    }
    bool ok = size == reference.total();
    if (ok) {
        memcpy(reference.data, contents, size);
    }
    g_free(contents);
    return ok;
}

static void save_reference(const char* path, const cv::Mat& reference) {
    GError* error = NULL;
    if (!g_file_set_contents(path, (const gchar*)reference.data, reference.total(), &error)) {
        syslog(LOG_WARNING, "Could not save %s: %s", path, error->message);
        g_error_free(error);
    }
}

// Declare a stateful event, as in lesson 2. "active" is the state. AXIS OS lets
// a camera rule use only an event with one data field, so the app declares two
// events: one with "active" alone, and one with "percent" too, for MQTT and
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
        gint zero = 0;
        ax_event_key_value_set_add_key_value(set, "percent", NULL, &zero, AX_VALUE_TYPE_INT, NULL);
        ax_event_key_value_set_mark_as_data(set, "percent", NULL, NULL);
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
    guint rule;     // "Area changed": on/off only, for camera rules
    guint details;  // "Area changed: details": with the percent that differs
} EventIds;

static EventIds declare_events(AXEventHandler* events) {
    EventIds ids = {declare(events, "AreaChangedRule", "Area changed", FALSE),
                    declare(events, "AreaChanged", "Area changed: details", TRUE)};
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

static void send_event(AXEventHandler* events, EventIds ids, gboolean active, gint percent) {
    AXEventKeyValueSet* set = ax_event_key_value_set_new();
    ax_event_key_value_set_add_key_value(set, "active", NULL, &active, AX_VALUE_TYPE_BOOL, NULL);
    send_one(events, ids.rule, set);
    ax_event_key_value_set_add_key_value(set, "percent", NULL, &percent, AX_VALUE_TYPE_INT, NULL);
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
    for (const char* name : {"Camera", "Area", "MinChange", "NewReference"}) {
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

    // 1. Load the saved reference. Without one, the first frame becomes it.
    g_autofree gchar* reference_file =
        g_strdup_printf(LOCALDATA "/reference-%u-%dx%d.gray", camera, width, height);
    cv::Mat reference(height, width, CV_8UC1);
    bool have_reference = load_reference(reference_file, reference);
    syslog(LOG_INFO, have_reference ? "Loaded the reference" : "No reference yet");

    Settings config = {cv::Rect(), 20, false};
    bool changed    = false;  // the state the event has
    bool announced  = false;
    int steady      = 0;
    int percent     = 0;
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

        if (frame++ % FPS == 0 && settings_settled()) {
            // Another camera view: exit, and the camera starts the app again
            // (runMode respawn), with a stream from the new view.
            if (read_camera() != camera) {
                syslog(LOG_INFO, "Camera changed, restarting");
                break;
            }
            read_settings(width, height, &config);

            // 2. Smooth the gray picture, so camera noise doesn't count as a
            //    change.
            cv::Mat gray(height, width, CV_8UC1, vdo_buffer_get_data(buffer), pitch);
            cv::Mat now;
            cv::GaussianBlur(gray, now, cv::Size(5, 5), 0);

            // 3. Take a new reference when asked, or when there is none.
            if (config.new_reference || !have_reference) {
                now.copyTo(reference);
                save_reference(reference_file, reference);
                have_reference = true;
                if (config.new_reference) {
                    save_setting(params, "NewReference", "no", NULL);
                }
                syslog(LOG_INFO, "Saved this view as the reference");
            }

            // 4. Compare inside the area: the difference of each pixel, then
            //    white (255) where it's more than PIXEL_DIFFERENCE, and count.
            cv::Mat difference, different;
            cv::absdiff(now(config.area), reference(config.area), difference);
            cv::threshold(difference, different, PIXEL_DIFFERENCE, 255, cv::THRESH_BINARY);
            percent = 100 * cv::countNonZero(different) / (int)config.area.area();
            bool is_changed = percent >= config.min_change;
            syslog(LOG_INFO, "%d%% of the area differs from the reference (event at %d%%)",
                   percent, config.min_change);

            // 5. Follow the answer once it has lasted STEADY_SECONDS.
            steady = is_changed == changed ? 0 : steady + 1;
            if (steady >= STEADY_SECONDS) {
                changed   = is_changed;
                steady    = 0;
                announced = true;
                send_event(events, event_ids, changed, percent);
                syslog(LOG_INFO, "Event: the area %s", changed ? "changed" : "is back to normal");
            } else if (!announced && frame > FPS) {
                announced = true;
                send_event(events, event_ids, changed, percent);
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

    if (changed) {
        send_event(events, event_ids, FALSE, percent);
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
