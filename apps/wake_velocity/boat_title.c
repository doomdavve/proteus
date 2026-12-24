#include "wake_velocity/boat_title.h"
#include "boat_version.h"
#include "core/boat.h"
#include "core/boat_location.h"
#include "core/boat_math.h"
#include "net/boat_net_protocol.h"
#include "platform/boat_assets.h"
#include "platform/boat_file.h"
#include "platform/boat_image.h"
#include "platform/frame_pacer.h"
#include "render/boat_skin.h"
#include "render/boat_ui_canvas.h"
#include "session/boat_replay.h"
#include "session/boat_work_menu.h"
#include "wake_velocity/boat_music.h"
#include "wake_velocity/wake_sdl_host.h"
#include "wake_velocity/wake_title_view.h"
#include "wake_velocity/wake_velocity_app.h"
#include "wake_velocity/wake_velocity_controls.h"
#include "wake_velocity/wake_velocity_input.h"
#include "wake_velocity/wake_velocity_servers.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

enum { WIDTH = 320, HEIGHT = 200, ROW_HEIGHT = 16, HIGH_UI_SCALE = 2 };
#define TITLE_FRAME_WIDTH (WIDTH * BOAT_SCREEN_HIGH_SCALE)
#define TITLE_FRAME_HEIGHT (HEIGHT * BOAT_SCREEN_HIGH_SCALE)

typedef enum { ROW_SINGLE, ROW_MULTI, ROW_SETTINGS, ROW_CREDITS, ROW_EXIT, MAIN_ROWS } MainRow;
typedef enum {
    ROW_PUBLIC_SERVER,
#ifndef WAKE_JOIN_ONLY
    ROW_HOST_ROOM,
    ROW_LAN,
#endif
    ROW_ADDRESS,
    ROW_CONNECT,
    ROW_BACK,
    JOIN_ROWS,
#ifdef WAKE_JOIN_ONLY
    ROW_HOST_ROOM, // Not shown: this build cannot host a room or search the LAN.
    ROW_LAN,
#endif
} JoinRow;
typedef enum { ROW_MODE, ROW_PLACE, ROW_WATER, ROW_START, ROW_HOST_BACK, HOST_ROWS } HostRow;
typedef enum {
    ROW_NAME,
    ROW_BOAT,
    ROW_MOUSE,
    ROW_MUSIC,
    ROW_GRAPHICS,
    ROW_DONE,
    SETTINGS_ROWS
} SettingsRow;
typedef enum {
    ROW_RESOLUTION,
    ROW_EDGES,
    ROW_LIGHTING,
    ROW_STYLE,
    ROW_NORDIC,
    ROW_FPS,
    ROW_GRAPHICS_BACK,
    GRAPHICS_ROWS
} GraphicsRow;
typedef enum {
    ROW_SOLO_PLACE,
    ROW_SOLO_CONTENT,
    ROW_SOLO_SAVE,
    ROW_SOLO_WATER,
    ROW_SOLO_GRAPHICS,
    ROW_SOLO_START,
    ROW_SOLO_BACK,
    SOLO_ROWS
} SoloRow;
typedef enum {
    PANEL_MAIN,
    PANEL_SINGLE,
    PANEL_JOIN,
    PANEL_HOST,
    PANEL_SETTINGS,
    PANEL_GRAPHICS,
    PANEL_NORDIC,
    PANEL_CREDITS
} Panel;

static const char *const host_modes[BOAT_TITLE_HOST_MODES]
    = { "free", "deathmatch", "race", "hunt" };
static const char *const lighting_names[BOAT_TITLE_LIGHTING_HOURS] = { "day", "sunset", "dusk" };
static const char *const lighting_hours[]
    = { "hour-v1:00", "hour-v1:01", "hour-v1:02", "hour-v1:03", "hour-v1:04", "hour-v1:05",
          "hour-v1:06", "hour-v1:07", "hour-v1:08", "hour-v1:09", "hour-v1:10", "hour-v1:11",
          "hour-v1:12", "hour-v1:13", "hour-v1:14", "hour-v1:15", "hour-v1:16", "hour-v1:17",
          "hour-v1:18", "hour-v1:19", "hour-v1:20", "hour-v1:21", "hour-v1:22", "hour-v1:23" };

const char *boat_title_lighting(unsigned lighting)
{
    if (lighting < BOAT_TITLE_LIGHTING_HOURS)
        return lighting_names[lighting];
    if (lighting < BOAT_TITLE_LIGHTING_COUNT)
        return lighting_hours[lighting - BOAT_TITLE_LIGHTING_HOURS];
    return lighting_names[BOAT_TITLE_LIGHTING_DAY];
}

int boat_title_lighting_hour(unsigned lighting)
{
    return lighting >= BOAT_TITLE_LIGHTING_HOURS && lighting < BOAT_TITLE_LIGHTING_COUNT
        ? (int)(lighting - BOAT_TITLE_LIGHTING_HOURS)
        : -1;
}

bool boat_title_lighting_cli(
    unsigned lighting, int extra_count, char **extra, const char **option, const char **value)
{
    for (int i = 0; i < extra_count; ++i)
        if (!strcmp(extra[i], "--daylight") || !strcmp(extra[i], "--lighting-hour"))
            return false;
    int hour = boat_title_lighting_hour(lighting);
    if (hour >= 0) {
        *option = "--lighting-hour";
        *value = boat_title_lighting(lighting) + sizeof("hour-v1:") - 1;
    } else {
        *option = "--daylight";
        *value = boat_title_lighting(lighting);
    }
    return true;
}
static const struct {
    const char *name, *package, *label, *hint;
} outer_contents[BOAT_TITLE_OUTER_CONTENTS] = {
    { "standard", "proteus.langedrag", "STANDARD", "THE STANDARD HARBOUR" },
    { "harbor-life", "proteus.harbor-life", "HARBOR LIFE", "AUTHORED MARINA, TRAFFIC AND GULLS" },
    { "grodan", "proteus.grodan", "GRODAN TOUR", "IN THE GRODAN, WITH ITS PASSENGERS" },
    { "canal-tour", "proteus.grodan", "CANAL TOUR", "THE GRODAN'S ROUTE IN YOUR OWN BOAT" },
    { "working-harbour", "proteus.outer-work", "WORKING HARBOUR",
        "CARGO JOBS THAT SAVE THEMSELVES (EXPERIMENT)" },
};

static unsigned content_count(void) { return BOAT_TITLE_OUTER_CONTENTS; }

const char *boat_title_outer_content(unsigned content)
{
    return outer_contents[content < BOAT_TITLE_OUTER_CONTENTS ? content : 0].name;
}

const char *boat_title_outer_package(unsigned content)
{
    return outer_contents[content < BOAT_TITLE_OUTER_CONTENTS ? content : 0].package;
}

const char *boat_title_host_mode(unsigned mode)
{
    return host_modes[mode < BOAT_TITLE_HOST_MODES ? mode : 0];
}

// Race and shelter hunt rooms are always on the outer map.
static bool fixed_place(const BoatTitleSettings *s)
{
    return s->host_mode == BOAT_TITLE_HOST_RACE || s->host_mode == BOAT_TITLE_HOST_HUNT;
}

static unsigned host_location(const BoatTitleSettings *s)
{
    return fixed_place(s) ? BOAT_LOCATION_OUTER : s->host_location;
}

typedef struct {
    WakeWindow *window; // NULL for captures, which present nothing.
    WakeTitleView *view;
    WakeTitleArt art; // The view's, while drawing.
    BoatResolution resolution; // Follows the saved setting.
    int ui_scale; // Canvas pixels per 320x200 logical pixel: 1 low, 2 high.
    Panel graphics_parent;
    int graphics_return_row;
    Panel panel; // The multiplayer or settings panel replaces the main rows.
    int selected;
    char *editing; // The text field being typed into, if any.
    char before[64]; // Its value when editing started, restored by Escape.
    double time, credits_started;
    // LAN search while the multiplayer panel is open.
    WakeLanSearch *lan;
    bool searching, moved; // MOVED: the player has picked a row since opening the panel.
    BoatNetLanList found;
    unsigned shown; // The found room the LAN row offers.
    unsigned public_shown;
    double queried;
    bool solo_content; // The outer content row is visible in this panel.
    bool solo_save; // WORKING HARBOUR: the SAVE row replaces the WATER row.
    BoatTitleSave slot; // The working-harbour save slot as last scanned.
    BoatSaveRow save; // The SAVE row's mode and open question.
    int confirm_row; // The row that was selected when the question opened.
    FramePacer pacer;
} Title;

static void stop_search(Title *t)
{
    wake_lan_close(t->lan);
    t->lan = NULL;
    t->searching = false;
    t->found.count = 0;
}

static void start_search(Title *t)
{
    t->found.count = t->shown = 0;
    t->moved = false;
    t->queried = -1;
    wake_servers_refresh();
    if (!t->searching) {
        t->lan = wake_lan_open();
        t->searching = t->lan != NULL;
    }
}

// Query about once a second and forget rooms silent for three.
static void search(Title *t)
{
    wake_servers_poll();
    if (t->searching && (t->queried < 0 || t->time - t->queried >= 1)) {
        wake_lan_query(t->lan);
        t->queried = t->time;
    }
    BoatNetLanRoom room;
    while (t->searching && wake_lan_receive(t->lan, &room))
        boat_net_lan_list_note(&t->found, &room, t->time);
    boat_net_lan_list_expire(&t->found, t->time, 3.5);
    if (t->shown >= t->found.count)
        t->shown = 0;
    unsigned count = (unsigned)wake_servers_count();
    if (t->public_shown >= count)
        t->public_shown = 0;
}

static BoatColor rgb(unsigned char r, unsigned char g, unsigned char b)
{
    return (BoatColor) { r, g, b, 255 };
}

static BoatColor fade_c(BoatColor color, float alpha)
{
    if (alpha < 0.0f)
        alpha = 0.0f;
    if (alpha > 1.0f)
        alpha = 1.0f;
    color.a = (uint8_t)roundf(alpha * 255.0f);
    return color;
}

static int title_ui_scale(BoatResolution resolution)
{
    return resolution != BOAT_RESOLUTION_LOW ? HIGH_UI_SCALE : 1;
}

// Layout stays in the 320x200 frame; high resolution doubles positions into a 640x400 target while
// the bitmap fonts keep their native pixel size, like the in-game high-resolution HUD.
static int px(const Title *t, int value) { return value * t->ui_scale; }

static float pxf(const Title *t, float value) { return value * (float)t->ui_scale; }

static BoatRect scaled_rect(const Title *t, BoatRect r)
{
    return (BoatRect) { pxf(t, r.x), pxf(t, r.y), pxf(t, r.width), pxf(t, r.height) };
}

static void title_set_resolution(Title *t, BoatResolution resolution)
{
    t->resolution = resolution;
    t->ui_scale = title_ui_scale(resolution);
}

static const BoatUiFont *title_font(const BoatUiCanvas *canvas, bool small)
{
    if (!canvas || !canvas->fonts)
        return NULL;
    const BoatUiFont *f = small ? &canvas->fonts->compact : &canvas->fonts->ui;
    return boat_ui_font_valid(f) ? f : NULL;
}

// The BMFont em square is 16 px; visible capitals are seven/six pixels high. Draw the
// native atlas 1:1 and align its capital top, rather than shrinking it to a nominal 7 px.
static int text_width_c(const BoatUiCanvas *canvas, bool small, const char *text)
{
    const BoatUiFont *f = title_font(canvas, small);
    if (!f)
        return boat_ui_canvas_text_width(canvas, text, small ? 8 : 10);
    return boat_ui_font_measure(f, text, 1, 0).width;
}

static void draw_text_c(
    BoatUiCanvas *canvas, bool small, const char *text, int x, int y, BoatColor ink)
{
    const BoatUiFont *f = title_font(canvas, small);
    if (!f) {
        boat_ui_canvas_text(canvas, text, x, y, small ? 8 : 10, ink);
        return;
    }
    boat_ui_font_draw(canvas, f, text, x, y - f->cap_top, 1, 0, ink);
}

// Native bitmap wordmark: common cap height, stroke width and optical spacing.
static void draw_logo(BoatUiCanvas *canvas, const Title *t)
{
    if (!boat_ui_texture_valid(t->art.wordmark))
        return;
    int width = t->art.wordmark.width * t->ui_scale;
    int height = t->art.wordmark.height * t->ui_scale;
    BoatRect src = { 0, 0, (float)t->art.wordmark.width, (float)t->art.wordmark.height };
    BoatRect dst
        = { (float)((px(t, WIDTH) - width) / 2), (float)px(t, 20), (float)width, (float)height };
    boat_ui_canvas_draw_texture(canvas, t->art.wordmark, src, dst, rgb(255, 255, 255), false);
}

static void crosshair(BoatUiCanvas *canvas, const Title *t, int x, int y, BoatColor ink)
{
    int cx = px(t, x), cy = px(t, y), arm = px(t, 4);
    boat_ui_canvas_draw_line_i(canvas, cx - arm, cy, cx + arm + 1, cy, ink);
    boat_ui_canvas_draw_line_i(canvas, cx, cy - arm, cx, cy + arm + 1, ink);
    boat_ui_canvas_draw_pixel(
        canvas, cx, cy, (PROTEUS_WARM_MENU ? boat_ui_theme_palette().text : rgb(188, 255, 243)));
}

// PLACE lists the locations, the basin trial and then the worlds that are offered. A location
// code keeps its registry index, so one that is withdrawn moves no other.
static unsigned place_count(const BoatTitleSettings *s)
{
    unsigned count = BOAT_LOCATION_COUNT + 1;
    for (unsigned i = 0; s->worlds && i < s->worlds->count; ++i)
        count += s->worlds->worlds[i].offered;
    return count;
}

// The location code of the list's INDEX-th place.
static unsigned place_at(const BoatTitleSettings *s, unsigned index)
{
    if (index <= BOAT_LOCATION_COUNT)
        return index;
    index -= BOAT_LOCATION_COUNT + 1;
    for (unsigned i = 0; s->worlds && i < s->worlds->count; ++i)
        if (s->worlds->worlds[i].offered && !index--)
            return BOAT_LOCATION_COUNT + 1 + i;
    return BOAT_LOCATION_OUTER;
}

static unsigned place_index(const BoatTitleSettings *s)
{
    for (unsigned i = 0; i < place_count(s); ++i)
        if (place_at(s, i) == s->location)
            return i;
    return BOAT_LOCATION_OUTER;
}

static const char *place_title(const BoatTitleSettings *s, unsigned location)
{
    if (location < BOAT_LOCATION_COUNT)
        return boat_location(location)->title;
    if (location == BOAT_LOCATION_COUNT)
        return "BASIN TRIAL";
    unsigned world = location - BOAT_LOCATION_COUNT - 1;
    return s->worlds && world < s->worlds->count ? s->worlds->worlds[world].title : "";
}

WakeWorld *boat_title_world(const BoatTitleSettings *s)
{
    unsigned first = BOAT_LOCATION_COUNT + 1;
    return s->worlds && s->location >= first && s->location - first < s->worlds->count
        ? &s->worlds->worlds[s->location - first]
        : NULL;
}

bool boat_title_select_world(BoatTitleSettings *s, const char *id)
{
    for (unsigned i = 0; s->worlds && i < s->worlds->count; ++i)
        if (s->worlds->worlds[i].offered && !strcmp(id, s->worlds->worlds[i].id)) {
            s->location = BOAT_LOCATION_COUNT + 1 + i;
            return true;
        }
    return false;
}

void boat_title_turn_place(BoatTitleSettings *s, int turn)
{
    int count = (int)place_count(s);
    s->location = place_at(s, (unsigned)(((int)place_index(s) + turn + count) % count));
}

void boat_title_check_place(BoatTitleSettings *s)
{
    const WakeWorld *world = boat_title_world(s);
    if (s->location > BOAT_LOCATION_COUNT && (!world || !world->offered))
        s->location = BOAT_LOCATION_OUTER;
}

const char *boat_title_place(const BoatTitleSettings *s) { return place_title(s, s->location); }

// A SOLO row is shown unless it is the content row off the outer location, the SAVE row off
// WORKING HARBOUR, or the water row on WORKING HARBOUR (its job uses the sandbox's calm water).
static bool solo_visible(const Title *t, int logical)
{
    return logical == ROW_SOLO_CONTENT ? t->solo_content
        : logical == ROW_SOLO_SAVE     ? t->solo_save
        : logical == ROW_SOLO_WATER    ? !t->solo_save
                                       : true;
}

static int solo_count(const Title *t)
{
    int count = 0;
    for (int i = 0; i < SOLO_ROWS; ++i)
        count += solo_visible(t, i);
    return count;
}

static int row_count(const Title *t)
{
    return t->panel == PANEL_CREDITS ? 1
        : t->panel == PANEL_SINGLE   ? solo_count(t)
        : t->panel == PANEL_JOIN     ? JOIN_ROWS
        : t->panel == PANEL_HOST     ? HOST_ROWS
        : t->panel == PANEL_NORDIC   ? NORDIC_ROWS + 1
        : t->panel == PANEL_GRAPHICS ? GRAPHICS_ROWS
        : t->panel == PANEL_SETTINGS ? SETTINGS_ROWS
                                     : MAIN_ROWS;
}

// A visible SOLO row as its enum value.
static int solo_row(const Title *t, int visible)
{
    for (int i = 0; i < SOLO_ROWS; ++i)
        if (solo_visible(t, i) && visible-- == 0)
            return i;
    return ROW_SOLO_BACK;
}

// The visible index of a SOLO row, or -1 when it is hidden.
static int solo_index(const Title *t, int logical)
{
    int index = 0;
    for (int i = 0; i < logical; ++i)
        index += solo_visible(t, i);
    return solo_visible(t, logical) ? index : -1;
}

// After the place or content changed (or the panel opened): show the right rows and, for
// WORKING HARBOUR, rescan its save slot. The row starts on Continue when one can be continued.
static void solo_refresh(Title *t, const BoatTitleSettings *s)
{
    t->solo_content = s->location == BOAT_LOCATION_OUTER;
    t->solo_save = t->solo_content && s->outer_content == BOAT_TITLE_OUTER_WORKING_HARBOUR;
    t->slot = (BoatTitleSave) { 0 };
    if (t->solo_save)
        wake_work_title_scan(s->data_dir, &t->slot);
    boat_save_row_set(&t->save, t->slot.present, t->slot.available);
    if (t->selected >= row_count(t))
        t->selected = row_count(t) - 1;
}

// What the hint line says about WORKING HARBOUR's save, or NULL.
static const char *work_hint(const Title *t, char *out, size_t size)
{
    if (t->save.confirming)
        return t->save.pending == BOAT_SAVE_DELETE_FILE ? "REMOVES THE SAVE AND ITS BACKUP COPY"
            : t->slot.available                         ? "THE OLD SAVE STAYS AS A BACKUP COPY"
                                                        : "THE OLD SAVE IS SET ASIDE, NOT DELETED";
    if (!t->slot.present)
        return "NO SAVE YET; PROGRESS IS SAVED AUTOMATICALLY";
    if (t->slot.available)
        return t->slot.summary;
    snprintf(out, size, "SAVE UNAVAILABLE: %s; NEW SETS IT ASIDE", t->slot.reason);
    return out;
}

static BoatRect row_bounds(const Title *t, int row)
{
    if (t->panel == PANEL_CREDITS)
        return (BoatRect) { 127, 171, 66, 14 };
    bool compact = t->ui_scale > 1;
    if (t->panel == PANEL_MAIN) {
        int stride = compact ? 9 : 14;
        return (BoatRect) { 70, (float)(109 + row * stride), 118, compact ? 8 : 13 };
    }
    int rows = row_count(t);
    // High resolution keeps the type native, so its rows compact to about one line of text.
    int height = compact                                             ? 9
        : (t->panel == PANEL_SETTINGS || t->panel == PANEL_GRAPHICS) ? 13
                                                                     : ROW_HEIGHT;
    int top = 86 + (5 - rows) * height / 2; // Centred on five rows' space.
    return (BoatRect) { 45, (float)(top + row * height), 230, height - 2 };
}

static void upper(char *out, size_t size, const char *text)
{
    size_t i = 0;
    for (; text[i] && i + 1 < size; ++i)
        out[i] = (char)toupper((unsigned char)text[i]);
    out[i] = 0;
}

// The tail of a long value, so the cursor end stays visible.
static const char *fit_c(const BoatUiCanvas *canvas, bool small, const char *text, int width)
{
    while (*text && text_width_c(canvas, small, text) > width)
        ++text;
    return text;
}

static const char *const fps_names[BOAT_FPS_COUNT] = { "sync", "60", "120", "uncapped" };

bool boat_fps_parse(const char *text, BoatFps *fps)
{
    for (int i = 0; i < BOAT_FPS_COUNT; ++i)
        if (!strcmp(text, fps_names[i])) {
            *fps = (BoatFps)i;
            return true;
        }
    return false;
}

enum { NORDIC_CHOICES = 3 };
static const struct {
    const char *option, *label, *hint;
    const char *names[NORDIC_CHOICES];
} nordic[NORDIC_ROWS] = {
    [NORDIC_REFLECTIONS] = { "--nordic-reflections", "REFLECTIONS", "DETAIL OF REFLECTED SCENERY",
        { "auto", "half", "full" } },
    [NORDIC_RIPPLES] = { "--nordic-ripples", "RIPPLES", "SURFACE TEXTURE ONLY, SAME BOAT MOTION",
        { "normal", "soft", "strong" } },
    [NORDIC_GLINTS]
    = { "--nordic-glints", "GLINTS", "SUNLIGHT SPARKLING ON WATER", { "normal", "dim", "off" } },
    [NORDIC_COLOUR]
    = { "--nordic-colour", "COLOUR", "DEEP WATER TINT", { "teal", "blue", "green" } },
    [NORDIC_STEPPING] = { "--nordic-stepping", "PIXEL STEPS",
        "REFLECTION MOVEMENT AND COLOUR BANDS", { "normal", "fine", "smooth" } },
};

bool boat_nordic_parse(BoatNordic *settings, const char *option, const char *value)
{
    // Saved keys omit the CLI prefix.
    if (!strncmp(option, "--", 2))
        option += 2;
    for (int i = 0; i < NORDIC_ROWS; ++i)
        if (!strcmp(option, nordic[i].option + 2))
            for (int j = 0; j < NORDIC_CHOICES; ++j)
                if (!strcmp(value, nordic[i].names[j])) {
                    settings->value[i] = j;
                    return true;
                }
    return false;
}

static const char *nordic_hint(int row)
{
    return row == NORDIC_ROWS ? "SAVE NORDIC SETTINGS" : nordic[row].hint;
}

static void close_nordic(Title *t, const BoatTitleSettings *s)
{
    boat_title_save(s);
    t->panel = PANEL_GRAPHICS;
    t->selected = ROW_NORDIC;
}

int boat_title_graphics_cli(const BoatTitleSettings *settings, char **arguments)
{
    int count = 0;
    if (settings->resolution != BOAT_RESOLUTION_LOW) {
        arguments[count++] = "--resolution";
        arguments[count++] = (char *)boat_resolution_name(settings->resolution);
    } else if (settings->smooth_edges)
        arguments[count++] = "--gpu-aa";
    // The automatic choice falls back to Classic on unsupported maps, including remote rooms.
    if (settings->classic_water) {
        arguments[count++] = "--water-style";
        arguments[count++] = "classic";
    }
    if (!settings->classic_water)
        for (int i = 0; i < NORDIC_ROWS; ++i)
            if (settings->nordic.value[i]) {
                arguments[count++] = (char *)nordic[i].option;
                arguments[count++] = (char *)nordic[i].names[settings->nordic.value[i]];
            }
    if (settings->fps != BOAT_FPS_SYNC) {
        arguments[count++] = "--fps";
        arguments[count++] = (char *)fps_names[settings->fps];
    }
    return count;
}

static const char *const resolutions[BOAT_RESOLUTIONS] = { "LOW", "2X", "HIGH" };
static const char *const graphics_labels[GRAPHICS_ROWS]
    = { "RESOLUTION", "EDGES", "LIGHTING", "WATER STYLE", "NORDIC", "FRAME RATE", "BACK" };

static void open_graphics(Title *t)
{
    t->graphics_parent = t->panel;
    t->graphics_return_row = t->selected;
    t->panel = PANEL_GRAPHICS;
    t->selected = ROW_RESOLUTION;
}

static void close_graphics(Title *t, const BoatTitleSettings *s)
{
    boat_title_save(s);
    t->panel = t->graphics_parent;
    t->selected = t->graphics_return_row;
}

static int graphics_count(const BoatTitleSettings *s, int row)
{
    switch (row) {
    case ROW_RESOLUTION:
        return BOAT_RESOLUTIONS;
    case ROW_EDGES:
        return s->resolution == BOAT_RESOLUTION_LOW ? 2 : 0;
    case ROW_LIGHTING:
        return BOAT_TITLE_LIGHTING_COUNT;
    case ROW_STYLE:
        return 2;
    case ROW_FPS:
        return BOAT_FPS_COUNT;
    default:
        return 0;
    }
}

static int graphics_current(const BoatTitleSettings *s, int row)
{
    switch (row) {
    case ROW_RESOLUTION:
        return (int)s->resolution;
    case ROW_EDGES:
        return s->smooth_edges;
    case ROW_LIGHTING:
        return (int)s->lighting;
    case ROW_STYLE:
        return s->classic_water;
    case ROW_FPS:
        return (int)s->fps;
    default:
        return -1;
    }
}

static void graphics_apply(BoatTitleSettings *s, int row, int index)
{
    switch (row) {
    case ROW_RESOLUTION:
        s->resolution = (BoatResolution)index;
        break;
    case ROW_EDGES:
        s->smooth_edges = index != 0;
        break;
    case ROW_LIGHTING:
        s->lighting = (unsigned)index;
        break;
    case ROW_STYLE:
        s->classic_water = index != 0;
        break;
    case ROW_FPS:
        s->fps = (BoatFps)index;
        break;
    }
}

static void graphics_value(int row, int index, char *out, size_t size)
{
    if (row == ROW_RESOLUTION)
        snprintf(out, size, "%s", resolutions[index]);
    else if (row == ROW_EDGES)
        snprintf(out, size, "%s", index ? "SMOOTH" : "PIXEL");
    else if (row == ROW_STYLE)
        snprintf(out, size, "%s", index ? "CLASSIC" : "NORDIC");
    else if (row == ROW_FPS)
        upper(out, size, fps_names[index]);
    else if (row == ROW_LIGHTING) {
        int hour = boat_title_lighting_hour((unsigned)index);
        if (hour >= 0)
            snprintf(out, size, "%02d:00", hour);
        else
            upper(out, size, boat_title_lighting((unsigned)index));
    }
}

static const char *graphics_hint(const BoatTitleSettings *s, int row)
{
    switch (row) {
    case ROW_RESOLUTION:
        return s->resolution == BOAT_RESOLUTION_LOW ? "320X200 WITH OPTIONAL SMOOTHING"
            : s->resolution == BOAT_RESOLUTION_2X   ? "640X400 WITH A FINER HUD"
                                                    : "UP TO 1280X800 WITH A FINER HUD";
    case ROW_EDGES:
        return graphics_count(s, row) ? "SMOOTH REDUCES JAGGED EDGES"
                                      : "SELECT LOW TO CHANGE EDGE SMOOTHING";
    case ROW_LIGHTING:
        return "WORKING HARBOUR USES ITS OWN CLOCK";
    case ROW_FPS:
        if (s->fps == BOAT_FPS_SYNC)
            return "SYNC GAMEPLAY WITH DISPLAY REFRESH";
        if (s->fps == BOAT_FPS_UNCAPPED)
            return "NO FRAME LIMIT - HIGHER POWER USE";
        return "GAMEPLAY FPS TARGET - VSYNC OFF";
    case ROW_NORDIC:
        return s->classic_water ? "SELECT NORDIC WATER TO ADJUST" : "ADJUST NORDIC WATER";
    case ROW_STYLE:
        return s->classic_water ? "CLASSIC WATER ON EVERY MAP"
                                : "NORDIC IN BASIN AND HARBOUR, CLASSIC ELSEWHERE";
    default:
        return "SAVE GRAPHICS FOR SOLO AND ROOMS";
    }
}

static void row_text(const Title *t, const BoatTitleSettings *s, int row, const char **label,
    char *value, size_t size)
{
    *label = "";
    value[0] = 0;
    if (t->panel == PANEL_SINGLE) {
        static const char *labels[SOLO_ROWS]
            = { "PLACE", "CONTENT", "SAVE", "WAVES", "GRAPHICS", "START", "BACK" };
        int logical = solo_row(t, row);
        *label = labels[logical];
        if (logical == ROW_SOLO_PLACE)
            snprintf(value, size, "< %s >", boat_title_place(s));
        else if (logical == ROW_SOLO_CONTENT)
            snprintf(value, size, "< %s >", outer_contents[s->outer_content].label);
        else if (logical == ROW_SOLO_SAVE)
            boat_save_row_text(&t->save, value, size);
        else if (logical == ROW_SOLO_WATER)
            snprintf(value, size, "< %s >", s->waves ? "ON" : "OFF");
        else if (logical == ROW_SOLO_GRAPHICS)
            snprintf(value, size, "%s  >", resolutions[s->resolution]);
        return;
    }
    if (t->panel == PANEL_SETTINGS) {
        static const char *labels[SETTINGS_ROWS]
            = { "NAME", "BOAT", "STEERING", "SOUNDTRACK", "GRAPHICS", "BACK" };
        *label = labels[row];
        if (row == ROW_NAME)
            snprintf(value, size, "%s", s->name);
        else if (row == ROW_BOAT) {
            char country[32];
            upper(country, sizeof(country), boat_skin_name(s->skin));
            snprintf(value, size, "< %s >", country);
        } else if (row == ROW_MOUSE)
            snprintf(value, size, "< %s >", s->mouse_steering ? "MOUSE" : "KEYBOARD");
        else if (row == ROW_MUSIC)
            snprintf(value, size, "< %s >", boat_music(s->soundtrack)->label);
        else if (row == ROW_GRAPHICS)
            snprintf(value, size, "%s  >", resolutions[s->resolution]);
        return;
    }
    if (t->panel == PANEL_NORDIC) {
        *label = row == NORDIC_ROWS ? "BACK" : nordic[row].label;
        if (row != NORDIC_ROWS) {
            char plain[32];
            upper(plain, sizeof(plain), nordic[row].names[s->nordic.value[row]]);
            snprintf(value, size, "< %s >", plain);
        }
        return;
    }
    if (t->panel == PANEL_GRAPHICS) {
        *label = graphics_labels[row];
        if (row == ROW_NORDIC)
            snprintf(value, size, "%s", s->classic_water ? "OFF" : "ADJUST  >");
        else if (graphics_count(s, row)) {
            char plain[32];
            graphics_value(row, graphics_current(s, row), plain, sizeof(plain));
            snprintf(value, size, "< %s >", plain);
        } else if (row != ROW_GRAPHICS_BACK)
            snprintf(value, size, "%s", "LOW ONLY");
        return;
    }
    if (t->panel == PANEL_HOST) {
        static const char *labels[HOST_ROWS] = { "MODE", "PLACE", "WATER", "START ROOM", "BACK" };
        static const char *modes[BOAT_TITLE_HOST_MODES]
            = { "FREE BOATING", "DEATHMATCH", "RIVER RACE", "SHELTER HUNT" };
        *label = labels[row];
        const char *place = boat_location(host_location(s))->title;
        if (row == ROW_MODE)
            snprintf(value, size, "< %s >", modes[s->host_mode]);
        else if (row == ROW_PLACE)
            snprintf(value, size, fixed_place(s) ? "%s" : "< %s >", place);
        else if (row == ROW_WATER)
            snprintf(value, size, "< %s >", s->host_waves ? "WAVES" : "CALM");
        return;
    }
    if (t->panel == PANEL_JOIN) {
        static const char *labels[] = { [ROW_PUBLIC_SERVER] = "SERVER",
            [ROW_HOST_ROOM] = "HOST A ROOM",
            [ROW_LAN] = "LAN",
            [ROW_ADDRESS] = "ADDRESS",
            [ROW_CONNECT] = "CONNECT",
            [ROW_BACK] = "BACK" };
        *label = labels[row];
        if (row == ROW_PUBLIC_SERVER) {
            if (wake_servers_count()) {
                char name[25];
                wake_servers_text((int)t->public_shown, WAKE_SERVER_NAME, name, sizeof(name));
                upper(value, size, name);
                if (wake_servers_count() > 1) {
                    static char counted[32];
                    snprintf(counted, sizeof(counted), "SERVER %u/%d", t->public_shown + 1,
                        wake_servers_count());
                    *label = counted;
                }
            } else
                snprintf(value, size, "UNAVAILABLE");
            return;
        }
        if (row == ROW_ADDRESS)
            snprintf(value, size, "%s", s->address);
        if (row != ROW_LAN)
            return;
        if (!t->searching) {
            snprintf(value, size, "UNAVAILABLE");
        } else if (!t->found.count) {
            int dots = (int)fmod(t->time * 2, 4);
            snprintf(value, size, "SEARCHING%.*s", dots, "...");
        } else {
            const BoatNetLanRoom *room = &t->found.rooms[t->shown];
            char host[32];
            boat_net_lan_endpoint(room, host, sizeof(host));
            if (room->name[0])
                snprintf(host, sizeof(host), "%s", room->name);
            char upper_host[32];
            upper(upper_host, sizeof(upper_host), host);
            snprintf(value, size, "%s %u/%u", upper_host, room->players, room->max_players);
            if (t->found.count > 1) {
                static char counted[32];
                snprintf(counted, sizeof(counted), "LAN %u/%u", t->shown + 1, t->found.count);
                *label = counted;
            }
        }
        return;
    }
    static const char *labels[MAIN_ROWS]
        = { "SINGLE PLAYER", "MULTIPLAYER", "SETTINGS", "CREDITS", "EXIT" };
    *label = labels[row];
}

// What the LAN row's room is, or how to make one appear.
static const char *lan_hint(const Title *t, char *out, size_t size)
{
    if (!t->searching)
        return "NO LAN SEARCH: TYPE AN ADDRESS BELOW";
    if (!t->found.count)
        return "NO ROOMS FOUND ON THIS NETWORK YET";
    const BoatNetLanRoom *room = &t->found.rooms[t->shown];
    char endpoint[32];
    boat_net_lan_endpoint(room, endpoint, sizeof(endpoint));
    const char *what = room->mode == BOAT_NET_MODE_DEATHMATCH ? "DEATHMATCH"
        : room->mode == BOAT_NET_MODE_RACE                    ? "RIVER RACE"
                                                              : "FREE BOATING";
    if (!boat_net_lan_room_compatible(room))
        what = "OTHER GAME VERSION";
    else if (room->token)
        what = "NEEDS A TOKEN";
    snprintf(out, size, "%s AT %s%s", what, endpoint, t->found.count > 1 ? "  < >" : "");
    return out;
}

static void draw_menu(
    BoatUiCanvas *canvas, const Title *t, const BoatTitleSettings *s, const char *status)
{
    BoatRect first = row_bounds(t, 0), last = row_bounds(t, row_count(t) - 1);
    int top_l = (int)first.y - 5, height_l = (int)(last.y + last.height - first.y) + 10;
    int top = px(t, top_l), height = px(t, height_l);
    bool main = t->panel == PANEL_MAIN;
    int left = px(t, main ? 66 : 37), width = px(t, main ? 126 : 246);
    BoatUiThemePalette p = boat_ui_theme_palette();
    BoatColor cyan = p.edge, dim = p.border;
    boat_ui_canvas_fill_rect_i(canvas, left, top, width, height, p.panel);
    // Fine rules with brighter open corner brackets.
    boat_ui_canvas_stroke_rect_i(canvas, left, top, width, height, dim);
    for (int side = 0; side < 2; ++side)
        for (int end = 0; end < 2; ++end) {
            int x = left + side * (width - 1), y = top + end * (height - 1);
            int bracket = px(t, 5), offset = px(t, 4);
            boat_ui_canvas_fill_rect_i(canvas, side ? x - offset : x, y, bracket, 1, cyan);
            boat_ui_canvas_fill_rect_i(canvas, x, end ? y - offset : y, 1, bracket, cyan);
        }
    if (main) {
        boat_ui_canvas_draw_line_i(
            canvas, left - px(t, 6), top - px(t, 3), left - px(t, 6), top + height + px(t, 4), dim);
        boat_ui_canvas_draw_line_i(canvas, left - px(t, 9), top + height + px(t, 3),
            left + width + px(t, 9), top + height + px(t, 3), dim);
        for (int y = top + px(t, 7); y < top + height; y += px(t, 7))
            boat_ui_canvas_draw_line_i(canvas, left - px(t, 7), y, left - px(t, 4), y, dim);
        crosshair(canvas, t, 66 - 6, top_l - 3, cyan);
        crosshair(canvas, t, 66 + 126 + 6, top_l + height_l + 3, cyan);
    }
    for (int i = 0; i < row_count(t); ++i) {
        BoatRect row = row_bounds(t, i);
        BoatRect shown_row = scaled_rect(t, row);
        bool active = i == t->selected;
        if (main) {
            int rule = (int)row.y + (t->ui_scale > 1 ? 8 : 13);
            boat_ui_canvas_draw_line_i(
                canvas, px(t, 71), px(t, rule), px(t, 187), px(t, rule), dim);
        }
        if (active) {
            boat_ui_canvas_fill_rect(canvas, shown_row, p.selected);
            int x = px(t, main ? 74 : 51);
            int y = (int)shown_row.y + (int)((shown_row.height - 7) / 2);
            int arm = t->ui_scale > 1 ? 7 : 5;
            if (t->ui_scale == 1)
                y = (int)row.y + 4;
            for (int j = 0; j < 3; ++j)
                boat_ui_canvas_draw_line_i(canvas, x + j, y + j, x + j, y + arm - j, p.accent);
        }
        BoatColor ink = active ? p.selected_text : p.text;
        if (!active && t->panel == PANEL_GRAPHICS && i != ROW_GRAPHICS_BACK
            && (i == ROW_NORDIC ? s->classic_water : !graphics_count(s, i)))
            ink = p.hint;
        const char *label;
        char value[96];
        row_text(t, s, i, &label, value, sizeof(value));
        // The 320x200 layout keeps its original text offset; the finer grid centres the caps.
        int text_y = (int)shown_row.y + (t->ui_scale == 1 ? 3 : (int)((shown_row.height - 7) / 2));
        draw_text_c(canvas, false, label, px(t, main ? 84 : 72), text_y, ink);
        if (value[0]) {
            int value_x = px(t,
                t->panel == PANEL_JOIN && i == ROW_ADDRESS                   ? 122
                    : t->panel == PANEL_NORDIC || t->panel == PANEL_GRAPHICS ? 154
                                                                             : 142);
            const char *shown = fit_c(canvas, false, value, px(t, 268) - value_x);
            draw_text_c(canvas, false, shown, value_x, text_y, ink);
            bool typing = t->editing && active;
            if (typing && fmod(t->time, .8) < .5)
                boat_ui_canvas_fill_rect_i(
                    canvas, value_x + 1 + text_width_c(canvas, false, shown), text_y, 3, 7, ink);
        }
    }
    const char *hint = status;
    if (!hint && s->message[0])
        hint = s->message;
    if (!hint && t->editing)
        hint = "TYPE, THEN ENTER / ESC: CANCEL";
    if (!hint && t->panel == PANEL_SETTINGS && t->selected == ROW_BOAT)
        hint = s->skin == BOAT_SKIN_EXPLORER ? "FASTER ENGINE WHEN FREE RIDING SOLO"
            : s->skin == BOAT_SKIN_CABIN     ? "25 KNOTS WHEN FREE RIDING SOLO"
            : s->skin == BOAT_SKIN_GRODAN    ? "15 M CANAL TOUR BOAT, SOLO ONLY"
                                             : "SINGLE PLAYER; ROOMS COLOUR BOATS BY SLOT";
    if (!hint && t->panel == PANEL_SETTINGS && t->selected == ROW_MOUSE)
        hint = "REMEMBERED; ESC MENU OR M SWITCHES IN GAME";
    if (!hint && t->panel == PANEL_SETTINGS && t->selected == ROW_MUSIC)
        hint = s->soundtrack == BOAT_MUSIC_OFF      ? "OFF: ENGINE AND WATER ONLY"
            : s->soundtrack == BOAT_MUSIC_ACID_WAKE ? "ACID TECHNO, EVERYWHERE"
                                                    : "AUTO: THE PLACE'S MUSIC, OR A LITTLE BOAT";
    if (!hint && t->panel == PANEL_NORDIC)
        hint = nordic_hint(t->selected);
    if (!hint && t->panel == PANEL_GRAPHICS)
        hint = graphics_hint(s, t->selected);
    char work_text[96];
    int solo = t->panel == PANEL_SINGLE ? solo_row(t, t->selected) : -1;
    if (!hint
        && (solo == ROW_SOLO_GRAPHICS
            || (t->panel == PANEL_SETTINGS && t->selected == ROW_GRAPHICS)))
        hint = "GRAPHICS FOR SINGLE PLAYER AND ROOMS";
    if (!hint && t->solo_save && (solo == ROW_SOLO_SAVE || solo == ROW_SOLO_START))
        hint = work_hint(t, work_text, sizeof(work_text));
    if (!hint && solo == ROW_SOLO_PLACE && boat_title_world(s))
        hint = boat_title_world(s)->description;
    if (!hint && solo == ROW_SOLO_CONTENT)
        hint = outer_contents[s->outer_content].hint;
    char public_hint[96];
    if (!hint && t->panel == PANEL_JOIN && t->selected == ROW_PUBLIC_SERVER) {
        if (!wake_servers_count())
            wake_servers_status(public_hint, sizeof(public_hint));
        else if (!wake_servers_compatible(
                     (int)t->public_shown, BOAT_NET_VERSION, BOAT_PHYSICS_REVISION))
            snprintf(public_hint, sizeof(public_hint), "OTHER GAME VERSION; USE MATCHING CLIENT");
        else {
            char description[65];
            wake_servers_text(
                (int)t->public_shown, WAKE_SERVER_DESCRIPTION, description, sizeof(description));
            upper(public_hint, sizeof(public_hint), description);
        }
        hint = public_hint;
    }
    char lan[96];
    if (!hint && t->panel == PANEL_JOIN && t->selected == ROW_LAN)
        hint = lan_hint(t, lan, sizeof(lan));
    if (!hint && t->panel == PANEL_JOIN && t->selected == ROW_HOST_ROOM)
        hint = "RUN A ROOM ON THIS COMPUTER AND JOIN IT";
    if (!hint && t->panel == PANEL_HOST) {
        static const char *modes[BOAT_TITLE_HOST_MODES]
            = { "SHARED FREE BOATING, NO SCORES", "TIMED ROUNDS: CAPSIZE THE OTHERS",
                  "SPRINT DOWN THE RIVER FROM A GRID", "FIND THE SHELTER MARKS TOGETHER" };
        if (t->selected == ROW_MODE)
            hint = modes[s->host_mode];
        else if (t->selected == ROW_PLACE && fixed_place(s))
            hint = "RACES AND HUNTS ALWAYS RUN IN THE HARBOUR";
        else if (t->selected == ROW_START) {
            snprintf(
                lan, sizeof(lan), "OPEN TO YOUR LAN ON UDP %d; LEAVING CLOSES IT", BOAT_NET_PORT);
            hint = lan;
        }
    }
    if (hint) {
        const char *shown = fit_c(canvas, true, hint, px(t, WIDTH - 12));
        int width = text_width_c(canvas, true, shown);
        int x = (px(t, WIDTH) - width) / 2;
        int y = main ? px(t, top_l - 15) : px(t, top_l + height_l + 3);
        boat_ui_canvas_fill_rect_i(canvas, x - 3, y - 1, width + 6, 9, p.shadow);
        draw_text_c(canvas, true, shown, x, y + 1, status ? rgb(255, 236, 175) : p.hint);
    }
}

static void draw_footer_text(
    BoatUiCanvas *canvas, const Title *t, bool small, const char *label, int x)
{
    int y = px(t, 190);
    draw_text_c(canvas, small, label, px(t, x) + 1, y + 1, (BoatColor) { 10, 45, 65, 130 });
    draw_text_c(canvas, small, label, px(t, x), y,
        (PROTEUS_WARM_MENU ? boat_ui_theme_palette().edge : rgb(162, 219, 217)));
}

// Coverage antialiasing for the credits water only. Keep fractional positions until
// rasterization so slow movement fades between pixels instead of jumping whole rows.
static void credits_water_line(
    BoatUiCanvas *canvas, const Title *t, BoatVec2 a, BoatVec2 b, BoatColor ink)
{
    bool steep = fabsf(b.y - a.y) > fabsf(b.x - a.x);
    if (steep) {
        a = (BoatVec2) { a.y, a.x };
        b = (BoatVec2) { b.y, b.x };
    }
    if (a.x > b.x) {
        BoatVec2 swap = a;
        a = b;
        b = swap;
    }
    if (b.x <= a.x)
        return;
    float slope = (b.y - a.y) / (b.x - a.x);
    int first = (int)fmaxf(0, ceilf(a.x));
    int limit = (int)fminf((float)px(t, steep ? HEIGHT : WIDTH), ceilf(b.x));
    for (int x = first; x < limit; ++x) {
        float y = a.y + (x - a.x) * slope;
        int base = (int)floorf(y);
        float fraction = y - base;
        BoatColor lower = ink, upper = ink;
        lower.a = (uint8_t)roundf(ink.a * (1 - fraction));
        upper.a = (uint8_t)roundf(ink.a * fraction);
        boat_ui_canvas_draw_pixel(canvas, steep ? base : x, steep ? x : base, lower);
        boat_ui_canvas_draw_pixel(canvas, steep ? base + 1 : x, steep ? x : base + 1, upper);
    }
}

// Presentation-only animation: no session or random state.
static void draw_credits(BoatUiCanvas *canvas, const Title *t)
{
    BoatUiThemePalette p = boat_ui_theme_palette();
    double elapsed = t->time - t->credits_started;
    float phase = (float)elapsed;
    boat_ui_canvas_fill_rect_i(canvas, 0, px(t, 58), px(t, WIDTH), px(t, 129), p.shadow);
    // A receding water grid, with travelling crests instead of a space/star effect.
    for (int z = 0; z < 13; ++z) {
        float depth = (float)fmod(z + elapsed * .6, 13.0) / 13;
        float y = 73 + depth * depth * 111;
        BoatColor ink = fade_c(p.border, .25f + depth * .3f);
        for (int x = 0; x < WIDTH; x += 4) {
            float dy = sinf(x * .035f + phase * 1.8f + z) * depth * 3;
            float next = sinf((x + 4) * .035f + phase * 1.8f + z) * depth * 3;
            credits_water_line(canvas, t, (BoatVec2) { pxf(t, (float)x), pxf(t, y + dy) },
                (BoatVec2) { pxf(t, (float)x + 4), pxf(t, y + next) }, ink);
        }
    }
    for (int x = -320; x <= 640; x += 64)
        credits_water_line(canvas, t, (BoatVec2) { pxf(t, 160 + (x - 160) / 8.0f), pxf(t, 73) },
            (BoatVec2) { pxf(t, (float)x), pxf(t, 185) }, fade_c(p.border, .2f));
    const char *heading = "CREDITS";
    boat_ui_canvas_fill_rect_i(canvas, px(t, 119), px(t, 49), px(t, 82), px(t, 14), p.panel);
    draw_text_c(canvas, false, heading, (px(t, WIDTH) - text_width_c(canvas, false, heading)) / 2,
        px(t, 52), p.selected);
    // A movie-style roll: one font, centred lines and a quiet gap between sections.
    static const struct {
        const char *text;
        bool heading;
    } lines[] = {
        { "THANKS TO", true },
        { "erik", false },
        { "bjoto", false },
        { "w", false },
        { "", false },
        { "", false },
        { "FONTS", true },
        { "Daniel Linssen", false },
        { "m5x7 / m3x6", false },
        { "", false },
        { "", false },
        { "MUSIC", true },
        { "Fjords by Pip Malt", false },
        { "CC BY", false },
        { "", false },
        { "", false },
        { "MAP DATA", true },
        { "OpenStreetMap contributors", false },
        { "ODbL 1.0", false },
        { "", false },
        { "", false },
        { "LIBRARIES", true },
        { "SDL3", false },
        { "SunVox", false },
        { "ENet", false },
        { "libcurl", false },
        { "", false },
        { "", false },
        { "A PROTEUS GAME", true },
    };
    int count = (int)(sizeof(lines) / sizeof(lines[0]));
    int period = count * 14 + 112;
    int origin = 98 - (int)fmod(elapsed * 10, period);
    boat_ui_canvas_draw_line_i(canvas, px(t, 24), px(t, 64), px(t, 296), px(t, 64), p.border);
    boat_ui_canvas_draw_line_i(canvas, px(t, 24), px(t, 165), px(t, 296), px(t, 165), p.border);
    // Scissor coordinates follow the target grid; text keeps its native size.
    boat_ui_canvas_begin_scissor(
        canvas, (BoatRect) { pxf(t, 24), pxf(t, 66), pxf(t, 272), pxf(t, 97) });
    for (int copy = 0; copy < 2; ++copy)
        for (int i = 0; i < count; ++i) {
            int y = origin + copy * period + i * 14;
            if (y < 59 || y >= 163 || !lines[i].text[0])
                continue;
            int x = (px(t, WIDTH) - text_width_c(canvas, false, lines[i].text)) / 2;
            draw_text_c(canvas, false, lines[i].text, x + 1, px(t, y) + 1, p.shadow);
            draw_text_c(
                canvas, false, lines[i].text, x, px(t, y), lines[i].heading ? p.selected : p.text);
        }
    boat_ui_canvas_end_scissor(canvas);
    boat_ui_canvas_fill_rect(canvas, scaled_rect(t, row_bounds(t, 0)), p.selected);
    draw_text_c(canvas, false, "< BACK", px(t, 142), px(t, 175), p.selected_text);
}

static void draw_ui_canvas(
    BoatUiCanvas *canvas, const Title *t, const BoatTitleSettings *s, const char *status)
{
    draw_logo(canvas, t);
    crosshair(canvas, t, 22, 32,
        (PROTEUS_WARM_MENU ? boat_ui_theme_palette().border : rgb(118, 203, 211)));
    crosshair(canvas, t, 297, 32,
        (PROTEUS_WARM_MENU ? boat_ui_theme_palette().border : rgb(118, 203, 211)));
    if (t->panel == PANEL_CREDITS)
        draw_credits(canvas, t);
    else
        draw_menu(canvas, t, s, status);
    if (t->panel != PANEL_CREDITS)
        draw_footer_text(canvas, t, true, PROTEUS_VERSION, 8);
}

typedef struct {
    Title *title;
    const BoatTitleSettings *settings;
    const char *status;
} TitlePicture;

static void draw_picture(BoatUiCanvas *canvas, const WakeTitleArt *art, void *context)
{
    const TitlePicture *picture = context;
    Title *t = picture->title;
    t->art = *art;
    if (t->resolution == BOAT_RESOLUTION_LOW)
        boat_ui_canvas_draw_texture(canvas, art->backdrop,
            (BoatRect) { 0, 0, (float)art->backdrop.width, (float)art->backdrop.height },
            (BoatRect) { 0, 0, WIDTH, HEIGHT }, rgb(255, 255, 255), false);
    draw_ui_canvas(canvas, t, picture->settings, picture->status);
}

// The menu's canvas, placed as LAYOUT says. High resolution puts the finer 640x400 menu over the
// full-size backdrop.
static WakeTitleFrame title_frame(const Title *t, BoatRect destination)
{
    return (WakeTitleFrame) {
        .width = WIDTH * t->ui_scale,
        .height = HEIGHT * t->ui_scale,
        .destination = destination,
        .layered = t->resolution != BOAT_RESOLUTION_LOW,
    };
}

static int scale(const WakeWindow *window)
{
    int x = window->width / WIDTH, y = window->height / HEIGHT;
    return x < y ? (x < 1 ? 1 : x) : (y < 1 ? 1 : y);
}

// Draw the title, wait for its turn and show it. False when the window can no longer be drawn.
static bool show(Title *t, const BoatTitleSettings *s, const char *status)
{
    BoatScreenMetrics layout
        = boat_screen_metrics(t->resolution, WIDTH, HEIGHT, t->window->width, t->window->height);
    WakeTitleFrame frame = title_frame(t, layout.destination);
    TitlePicture picture = { t, s, status };
    if (!wake_title_view_draw(t->view, &frame, draw_picture, &picture))
        return false;
    frame_pacer_wait(&t->pacer, wake_app_now());
    return wake_window_present();
}

static void grade_river_image(BoatImage *image, bool windows)
{
#if !PROTEUS_WARM_MENU
    if (!image || !image->pixels)
        return;
    for (int y = 0; y < image->height; ++y)
        for (int x = 0; x < image->width; ++x) {
            uint8_t *p = image->pixels + (size_t)(y * image->width + x) * 4u;
            bool water = y >= 87;
            p[0] = (uint8_t)(p[0] * (water ? .43f : .22f));
            p[1] = (uint8_t)(p[1] * (water ? .73f : .37f));
            p[2] = (uint8_t)(p[2] * (water ? .91f : .58f));
        }
    // A few occupied windows in this fixed 320x200 river composition, not a star field.
    static const int windows_at[][2] = { { 1, 76 }, { 4, 79 }, { 8, 76 }, { 13, 82 }, { 17, 79 },
        { 21, 76 }, { 28, 81 }, { 31, 78 }, { 35, 82 }, { 229, 82 }, { 238, 81 }, { 244, 80 },
        { 248, 83 }, { 255, 81 }, { 263, 82 }, { 271, 80 }, { 278, 83 }, { 285, 81 }, { 292, 80 },
        { 299, 82 }, { 306, 79 }, { 313, 82 } };
    if (windows && image->width == WIDTH && image->height == HEIGHT)
        for (unsigned i = 0; i < sizeof(windows_at) / sizeof(windows_at[0]); ++i) {
            BoatColor c = i % 3 ? rgb(205, 181, 119) : rgb(140, 165, 154);
            uint8_t *p = image->pixels + (size_t)(windows_at[i][1] * WIDTH + windows_at[i][0]) * 4u;
            p[0] = c.r;
            p[1] = c.g;
            p[2] = c.b;
            p[3] = c.a;
        }
#else
    (void)image;
    (void)windows;
#endif
}

#if PROTEUS_WARM_MENU
static void replace_image_color(BoatImage *image, BoatColor from, BoatColor to)
{
    if (!image || !image->pixels)
        return;
    size_t count = (size_t)image->width * (size_t)image->height;
    for (size_t i = 0; i < count; ++i) {
        uint8_t *p = image->pixels + i * 4u;
        if (p[0] == from.r && p[1] == from.g && p[2] == from.b && p[3] == from.a) {
            p[0] = to.r;
            p[1] = to.g;
            p[2] = to.b;
            p[3] = to.a;
        }
    }
}
#endif

bool boat_title_load_backdrop_image(BoatImage *out, bool high)
{
    if (!out)
        return false;
    *out = (BoatImage) { 0 };
    char path[4096];
    const char *asset = high ? "title/river-backdrop-high.png" : "title/river-backdrop.png";
    if (!boat_asset_path(path, sizeof(path), asset))
        return false;
    if (!boat_image_load_png_file(path, out))
        return false;
    grade_river_image(out, !high);
    return true;
}

bool boat_title_load_wordmark_image(BoatImage *out)
{
    if (!out)
        return false;
    *out = (BoatImage) { 0 };
    char path[4096];
    if (!boat_asset_path(path, sizeof(path), "title/wake-velocity.png"))
        return false;
    if (!boat_image_load_png_file(path, out))
        return false;
#if PROTEUS_WARM_MENU
    // Keep the authored silhouette, stems and spacing with one sunny yellow ink
    // inside a strong navy edge and offset shadow.
    replace_image_color(out, rgb(174, 245, 238), rgb(19, 40, 62));
    replace_image_color(out, rgb(231, 128, 105), rgb(19, 40, 62));
    replace_image_color(out, rgb(12, 45, 72), boat_ui_theme_palette().selected);
#endif
    return true;
}

static bool open_title(Title *t, const BoatTitleSettings *s, WakeSdlHost *host)
{
    *t = (Title) { 0 };
    title_set_resolution(t, s->resolution);
    t->view = wake_title_view_open(host);
    return t->view != NULL;
}

static void close_title(Title *t)
{
    stop_search(t);
    wake_title_view_close(t->view);
}

static void begin_edit(Title *t, char *field)
{
    t->editing = field;
    snprintf(t->before, sizeof(t->before), "%s", field);
}

// Printable ASCII only: names travel as protocol bytes and addresses as host names.
static void type_character(Title *t, size_t capacity, bool spaces, int character)
{
    size_t length = strlen(t->editing);
    if (character > 32 - spaces && character < 127 && length + 1 < capacity) {
        t->editing[length] = (char)character;
        t->editing[length + 1] = 0;
    }
}

static void edit(Title *t, size_t capacity, bool spaces)
{
    HostInput *input = &t->window->input;
    // The shortcut's own characters are not text. AltGr types some, though it counts as Alt.
    bool shortcut = (host_input_key_down(input, HOST_KEY_LEFT_CONTROL)
                        || host_input_key_down(input, HOST_KEY_RIGHT_CONTROL)
                        || host_input_key_down(input, HOST_KEY_LEFT_SUPER)
                        || host_input_key_down(input, HOST_KEY_RIGHT_SUPER))
        && !host_input_key_down(input, HOST_KEY_LEFT_ALT)
        && !host_input_key_down(input, HOST_KEY_RIGHT_ALT);
    int character;
    while ((character = (int)host_input_next_text(input)) != 0)
        if (!shortcut)
            type_character(t, capacity, spaces, character);
    if (shortcut && host_input_key_pressed(input, HOST_KEY_V)) {
        char pasted[256];
        if (wake_window_clipboard_get(pasted, sizeof(pasted)))
            for (const char *c = pasted; *c; ++c)
                type_character(t, capacity, spaces, (unsigned char)*c);
    }
    size_t length = strlen(t->editing);
    if (length
        && (host_input_key_pressed(input, HOST_KEY_BACKSPACE)
            || host_input_key_repeated(input, HOST_KEY_BACKSPACE)))
        t->editing[length - 1] = 0;
}

static void trim(char *text)
{
    size_t start = strspn(text, " "), length = strlen(text);
    while (length > start && text[length - 1] == ' ')
        --length;
    memmove(text, text + start, length - start);
    text[length - start] = 0;
}

static bool finish_edit(Title *t, bool keep)
{
    trim(t->editing);
    if (!keep || !t->editing[0])
        snprintf(t->editing, sizeof(t->before), "%s", t->before);
    t->editing = NULL;
    return keep;
}

BoatTitleChoice boat_title_run(BoatTitleSettings *s, WakeWindow *window, WakeSdlHost *host)
{
    Title t;
    if (!open_title(&t, s, host))
        return BOAT_TITLE_EXIT;
    t.window = window;
    frame_pacer_init_vsync(&t.pacer, window->refresh_rate);
    BoatTitleChoice choice = BOAT_TITLE_EXIT;
    bool chosen = false, was_focused = window->focused;
    while (!chosen && wake_window_begin_frame(window)) {
        if (was_focused && !window->focused)
            boat_title_save(s); // The player may close it from outside, such as a browser's tab.
        was_focused = window->focused;
        t.time += window->frame_time;
        BoatAppInput in = boat_app_input_sample(&window->input);
        BoatVec2 pointer = in.pointer;
        bool pointer_pressed = in.pointer_pressed;
        bool activate = false, back = in.back;
        int step = 0;
        if (t.editing) {
            bool name = t.editing == s->name;
            edit(&t, name ? sizeof(s->name) : sizeof(s->address), name);
            if (in.confirm || back) {
                if (finish_edit(&t, !back) && t.panel == PANEL_JOIN)
                    t.selected = ROW_CONNECT;
                back = false;
            }
        } else {
            step = (int)in.down - (int)in.up;
            activate = in.activate;
            int k = scale(window);
            BoatVec2 mouse = pointer;
            BoatVec2 point = { (mouse.x - (window->width - WIDTH * k) / 2) / k,
                (mouse.y - (window->height - HEIGHT * k) / 2) / k };
            BoatVec2 moved = in.pointer_delta;
            for (int i = 0; i < row_count(&t); ++i)
                if (boat_rect_contains(row_bounds(&t, i), point)) {
                    if (moved.x || moved.y)
                        t.selected = i;
                    if (pointer_pressed) {
                        t.selected = i;
                        activate = true;
                    }
                }
        }
        if (step) {
            t.selected = (t.selected + step + row_count(&t)) % row_count(&t);
            t.moved = true;
            s->message[0] = 0;
        }
        // A question is answered on its own row: moving off it withdraws the question.
        if (t.save.confirming && t.selected != t.confirm_row)
            boat_save_row_cancel(&t.save);
        BoatSaveAction work_action = BOAT_SAVE_NOTHING;
        if (t.panel == PANEL_JOIN && !t.editing)
            search(&t);
        if (t.panel == PANEL_JOIN && t.selected == ROW_PUBLIC_SERVER && !t.editing
            && wake_servers_count() > 1) {
            int count = wake_servers_count();
            int turn = in.right - in.left;
            t.public_shown = (unsigned)((int)t.public_shown + count + turn) % (unsigned)count;
        }
        if (t.panel == PANEL_JOIN && t.selected == ROW_LAN && !t.editing && t.found.count > 1) {
            int turn = in.right - in.left;
            t.shown = (unsigned)((int)(t.shown + t.found.count) + turn) % t.found.count;
        }
        if (t.panel == PANEL_SINGLE) {
            int sel = solo_row(&t, t.selected);
            if (sel <= ROW_SOLO_WATER) {
                int step_turn = in.right - in.left;
                int turn = step_turn + activate > 1 ? 1 : step_turn + activate;
                if (sel == ROW_SOLO_PLACE) {
                    boat_title_turn_place(s, turn);
                    solo_refresh(&t, s);
                } else if (sel == ROW_SOLO_CONTENT && turn) {
                    s->outer_content
                        = (s->outer_content + content_count() + turn) % content_count();
                    solo_refresh(&t, s);
                } else if (sel == ROW_SOLO_SAVE) {
                    boat_save_row_turn(&t.save, step_turn);
                    if (activate)
                        work_action = boat_save_row_press(&t.save);
                } else if (sel == ROW_SOLO_WATER && turn)
                    s->waves = !s->waves;
                activate = false;
            }
        }
        if (t.panel == PANEL_HOST && t.selected <= ROW_WATER) {
            int turn = (in.right || activate) - in.left;
            if (t.selected == ROW_MODE)
                s->host_mode
                    = (s->host_mode + BOAT_TITLE_HOST_MODES + turn) % BOAT_TITLE_HOST_MODES;
            else if (t.selected == ROW_PLACE && !fixed_place(s))
                s->host_location = (s->host_location + BOAT_LOCATION_OUTER + 1 + turn)
                    % (BOAT_LOCATION_OUTER + 1);
            else if (t.selected == ROW_WATER && turn)
                s->host_waves = !s->host_waves;
            activate = false;
        }
        bool settings = t.panel == PANEL_SETTINGS && !t.editing;
        if (t.panel == PANEL_NORDIC && t.selected != NORDIC_ROWS) {
            int turn = (in.right || activate) - in.left;
            int *value = &s->nordic.value[t.selected];
            *value = (*value + NORDIC_CHOICES + turn) % NORDIC_CHOICES;
            activate = false;
        } else if (t.panel == PANEL_GRAPHICS && t.selected == ROW_NORDIC) {
            if (!s->classic_water && (activate || in.right)) {
                t.panel = PANEL_NORDIC;
                t.selected = 0;
            }
            activate = false;
        } else if (t.panel == PANEL_GRAPHICS && t.selected != ROW_GRAPHICS_BACK) {
            int count = graphics_count(s, t.selected);
            int turn = (in.right || activate) - in.left;
            if (count && turn)
                graphics_apply(
                    s, t.selected, (graphics_current(s, t.selected) + count + turn) % count);
            activate = false;
        }
        if (settings
            && (t.selected == ROW_BOAT || t.selected == ROW_MOUSE || t.selected == ROW_MUSIC)) {
            int turn = (in.right || activate) - in.left;
            if (t.selected == ROW_BOAT)
                s->skin = (s->skin + BOAT_SKIN_COUNT + turn) % BOAT_SKIN_COUNT;
            else if (t.selected == ROW_MUSIC)
                s->soundtrack = (s->soundtrack + BOAT_MUSIC_COUNT + turn) % BOAT_MUSIC_COUNT;
            else if (t.selected == ROW_MOUSE && turn)
                s->mouse_steering = !s->mouse_steering;
            activate = false;
        }
        title_set_resolution(&t, s->resolution);
        if (activate) {
            s->message[0] = 0;
            if (t.panel == PANEL_CREDITS) {
                back = true;
            } else if (t.panel == PANEL_GRAPHICS || t.panel == PANEL_NORDIC) {
                back = true;
            } else if ((t.panel == PANEL_SETTINGS && t.selected == ROW_GRAPHICS)
                || (t.panel == PANEL_SINGLE && solo_row(&t, t.selected) == ROW_SOLO_GRAPHICS)) {
                open_graphics(&t);
            } else if (t.panel == PANEL_SETTINGS) {
                if (t.selected == ROW_NAME)
                    begin_edit(&t, s->name);
                else
                    back = true;
            } else if (t.panel == PANEL_SINGLE) {
                if (solo_row(&t, t.selected) == ROW_SOLO_START && t.solo_save)
                    work_action = boat_save_row_start(&t.save);
                else if (solo_row(&t, t.selected) == ROW_SOLO_START) {
                    choice = BOAT_TITLE_SINGLE;
                    chosen = true;
                } else
                    back = true;
            } else if (t.panel == PANEL_HOST) {
                if (t.selected == ROW_START) {
                    choice = BOAT_TITLE_HOST;
                    chosen = true;
                } else
                    back = true;
            } else if (t.panel == PANEL_JOIN) {
                if (t.selected == ROW_PUBLIC_SERVER) {
                    if (wake_servers_compatible(
                            (int)t.public_shown, BOAT_NET_VERSION, BOAT_PHYSICS_REVISION)) {
                        wake_servers_text((int)t.public_shown, WAKE_SERVER_ADDRESS, s->address,
                            sizeof(s->address));
                        choice = BOAT_TITLE_JOIN;
                        chosen = true;
                    }
                } else if (t.selected == ROW_HOST_ROOM) {
                    t.panel = PANEL_HOST;
                    t.selected = ROW_START;
                } else if (t.selected == ROW_LAN) {
                    if (t.found.count) {
                        boat_net_lan_endpoint(
                            &t.found.rooms[t.shown], s->address, sizeof(s->address));
                        choice = BOAT_TITLE_JOIN;
                        chosen = true;
                    }
                } else if (t.selected == ROW_ADDRESS)
                    begin_edit(&t, s->address);
                else if (t.selected == ROW_CONNECT) {
                    choice = BOAT_TITLE_JOIN;
                    chosen = true;
                } else
                    back = true;
            } else if (t.selected == ROW_SINGLE) {
                t.panel = PANEL_SINGLE;
                solo_refresh(&t, s);
                t.selected = solo_index(&t, ROW_SOLO_START);
            } else if (t.selected == ROW_MULTI) {
                t.panel = PANEL_JOIN;
                t.selected = ROW_PUBLIC_SERVER;
                start_search(&t);
            } else if (t.selected == ROW_SETTINGS) {
                t.panel = PANEL_SETTINGS;
                t.selected = ROW_MOUSE;
            } else if (t.selected == ROW_CREDITS) {
                t.panel = PANEL_CREDITS;
                t.selected = 0;
                t.credits_started = t.time;
            } else if (t.selected == ROW_EXIT)
                chosen = true;
        }
        if (t.panel == PANEL_SINGLE) {
            // The question shows on the SAVE row, whichever row started it.
            if (t.save.confirming && t.confirm_row != solo_index(&t, ROW_SOLO_SAVE))
                t.selected = solo_index(&t, ROW_SOLO_SAVE);
            t.confirm_row = t.selected;
            if (work_action == BOAT_SAVE_START_CONTINUE || work_action == BOAT_SAVE_START_NEW) {
                s->work_new = work_action == BOAT_SAVE_START_NEW;
                choice = BOAT_TITLE_SINGLE;
                chosen = true;
            } else if (work_action == BOAT_SAVE_DELETE_FILE) {
                bool ok = wake_work_title_delete(&t.slot);
                solo_refresh(&t, s);
                snprintf(s->message, sizeof(s->message), "%s",
                    ok ? "SAVE DELETED" : "COULD NOT DELETE THE SAVE");
            } else if (activate && t.solo_save && solo_row(&t, t.selected) == ROW_SOLO_START
                && !t.save.confirming && t.save.mode == BOAT_SAVE_DELETE)
                snprintf(s->message, sizeof(s->message), "CHOOSE CONTINUE OR NEW TO START");
        }
        if (back && t.panel == PANEL_SINGLE && boat_save_row_cancel(&t.save))
            back = false; // Escape first withdraws an open question.
        if (back && t.panel == PANEL_NORDIC) {
            close_nordic(&t, s);
        } else if (back && t.panel == PANEL_GRAPHICS) {
            close_graphics(&t, s);
        } else if (back && t.panel == PANEL_SINGLE) {
            boat_title_save(s);
            t.panel = PANEL_MAIN;
            t.selected = ROW_SINGLE;
        } else if (back && t.panel == PANEL_HOST) {
            boat_title_save(s);
            t.panel = PANEL_JOIN;
            t.selected = ROW_HOST_ROOM;
        } else if (back && t.panel == PANEL_JOIN) {
            stop_search(&t);
            t.panel = PANEL_MAIN;
            t.selected = ROW_MULTI;
        } else if (back && t.panel == PANEL_SETTINGS) {
            boat_title_save(s);
            t.panel = PANEL_MAIN;
            t.selected = ROW_SETTINGS;
        } else if (back && t.panel == PANEL_CREDITS) {
            t.panel = PANEL_MAIN;
            t.selected = ROW_CREDITS;
        } else if (back)
            chosen = true;
        window->text_input = t.editing != NULL;
        char status[128];
        snprintf(status, sizeof(status), "CONNECTING TO %s ...", s->address);
        if (choice == BOAT_TITLE_HOST)
            snprintf(status, sizeof(status), "STARTING THE ROOM ...");
        if (!show(&t, s, choice == BOAT_TITLE_JOIN || choice == BOAT_TITLE_HOST ? status : NULL)) {
            choice = BOAT_TITLE_EXIT;
            break;
        }
    }
    window->text_input = false;
    close_title(&t);
    return choice;
}

static void apply_capture_panel(
    Title *t, const BoatTitleSettings *settings, const BoatTitleCapture *cap)
{
    if (!cap)
        return;
    if (cap->nordic)
        t->panel = PANEL_NORDIC;
    else if (cap->graphics)
        open_graphics(t);
    else if (cap->solo || cap->ask) {
        t->panel = PANEL_SINGLE;
        solo_refresh(t, settings);
        t->selected = solo_index(t, t->solo_save ? ROW_SOLO_SAVE : ROW_SOLO_START);
        for (int i = 0; i < 3 && t->solo_save && (int)t->save.mode != cap->save_mode; ++i)
            boat_save_row_turn(&t->save, 1);
        if (cap->ask && t->save.mode == BOAT_SAVE_DELETE)
            boat_save_row_press(&t->save);
        else if (cap->ask)
            boat_save_row_start(&t->save);
    }
}

bool boat_title_screenshot(
    const BoatTitleSettings *settings, double time, const char *path, const BoatTitleCapture *cap)
{
    BoatResolution resolution = settings->resolution;
    bool high = resolution != BOAT_RESOLUTION_LOW;
    int width = high ? TITLE_FRAME_WIDTH : WIDTH;
    int height = high ? TITLE_FRAME_HEIGHT : HEIGHT;
    char error[256] = "";
    WakeSdlHost *host = wake_sdl_host_open(width, height, true, error, sizeof(error));
    if (!host) {
        fprintf(stderr, "Cannot open an SDL_GPU device for the title: %s\n", error);
        return false;
    }
    Title t;
    bool ok = open_title(&t, settings, host);
    if (ok) {
        t.time = time;
        apply_capture_panel(&t, settings, cap);
        WakeTitleFrame frame = title_frame(&t, (BoatRect) { 0, 0, (float)width, (float)height });
        frame.target_width = width;
        frame.target_height = height;
        TitlePicture picture = { &t, settings, NULL };
        ok = wake_title_view_capture(t.view, &frame, draw_picture, &picture, path);
    }
    close_title(&t);
    wake_sdl_host_close(host);
    return ok;
}

static bool settings_path(char *path, size_t size)
{
    char directory[2048];
    if (!boat_replay_data_directory(directory, sizeof(directory)))
        return false;
    int n = snprintf(path, size, "%s/title.txt", directory);
    return n > 0 && (size_t)n < size;
}

void boat_title_defaults(BoatTitleSettings *s)
{
    *s = (BoatTitleSettings) { .name = "player",
        .skin = BOAT_SKIN_SWEDEN,
        .host_location = BOAT_LOCATION_OUTER,
        .location = BOAT_LOCATION_OUTER,
        .waves = true,
        .smooth_edges = true,
        .resolution = BOAT_RESOLUTION_LOW };
    snprintf(s->address, sizeof(s->address), "127.0.0.1:%d", BOAT_NET_PORT);
}

void boat_title_load(BoatTitleSettings *s, WakeWorlds *worlds)
{
    boat_title_defaults(s);
    s->worlds = worlds;
    char path[4096], line[160];
    FILE *file = settings_path(path, sizeof(path)) ? fopen(path, "r") : NULL;
    if (!file)
        return;
    while (fgets(line, sizeof(line), file)) {
        line[strcspn(line, "\r\n")] = 0;
        char *value = strchr(line, '=');
        if (!value || !value[1])
            continue;
        *value++ = 0;
        if (!strcmp(line, "name"))
            snprintf(s->name, sizeof(s->name), "%s", value);
        else if (!strcmp(line, "address"))
            snprintf(s->address, sizeof(s->address), "%s", value);
        else if (!strcmp(line, "skin"))
            boat_skin_parse(value, &s->skin);
        else if (!strcmp(line, "mouse_steering"))
            s->mouse_steering = !strcmp(value, "on");
        else if (!strcmp(line, "soundtrack"))
            boat_music_parse(value, &s->soundtrack);
        else if (!strcmp(line, "lighting")) {
            s->lighting = BOAT_TITLE_LIGHTING_DAY;
            for (unsigned i = 0; i < BOAT_TITLE_LIGHTING_COUNT; ++i)
                if (!strcmp(value, boat_title_lighting(i)))
                    s->lighting = i;
        } else if (!strcmp(line, "location")) {
            const BoatWorldDefinition *location = boat_location_find(value);
            if (!strcmp(value, "course"))
                s->location = BOAT_LOCATION_COUNT;
            else if (location)
                s->location = location->id;
            else
                boat_title_select_world(s, value); // One that has gone keeps the default place.
        } else if (!strcmp(line, "waves"))
            s->waves = !strcmp(value, "on");
        else if (!strcmp(line, "smooth_edges"))
            s->smooth_edges = !strcmp(value, "on");
        else if (!strcmp(line, "fps"))
            boat_fps_parse(value, &s->fps);
        else if (!strncmp(line, "nordic-", 7))
            boat_nordic_parse(&s->nordic, line, value);
        else if (!strcmp(line, "water_style"))
            s->classic_water = !strcmp(value, "classic");
        else if (!strcmp(line, "resolution"))
            boat_resolution_parse(value, &s->resolution);
        else if (!strcmp(line, "outer_content")) {
            for (unsigned i = 0; i < content_count(); ++i)
                if (!strcmp(value, outer_contents[i].name))
                    s->outer_content = i;
        } else if (!strcmp(line, "host_mode")) {
            for (unsigned i = 0; i < BOAT_TITLE_HOST_MODES; ++i)
                if (!strcmp(value, host_modes[i]))
                    s->host_mode = i;
        } else if (!strcmp(line, "host_location")) {
            const BoatWorldDefinition *location = boat_location_find(value);
            if (location && boat_net_room_location(location->id))
                s->host_location = location->id;
        } else if (!strcmp(line, "host_waves"))
            s->host_waves = !strcmp(value, "on");
    }
    fclose(file);
}

void boat_title_save(const BoatTitleSettings *s)
{
    char directory[2048], path[4096];
    if (!boat_replay_data_directory(directory, sizeof(directory))
        || !settings_path(path, sizeof(path)))
        return;
    boat_file_make_directories(directory);
    FILE *file = fopen(path, "w");
    if (!file)
        return;
    fprintf(file, "name=%s\naddress=%s\nskin=%s\nmouse_steering=%s\nsoundtrack=%s\n", s->name,
        s->address, boat_skin_name(s->skin), s->mouse_steering ? "on" : "off",
        boat_music(s->soundtrack)->id);
    const WakeWorld *world = boat_title_world(s);
    fprintf(file, "location=%s\nwaves=%s\nsmooth_edges=%s\nouter_content=%s\n",
        world                                    ? world->id
            : s->location >= BOAT_LOCATION_COUNT ? "course"
                                                 : boat_location(s->location)->name,
        s->waves ? "on" : "off", s->smooth_edges ? "on" : "off",
        boat_title_outer_content(s->outer_content));
    fprintf(file, "fps=%s\n", fps_names[s->fps]);
    for (int i = 0; i < NORDIC_ROWS; ++i)
        fprintf(file, "%s=%s\n", nordic[i].option + 2, nordic[i].names[s->nordic.value[i]]);
    fprintf(file, "water_style=%s\n", s->classic_water ? "classic" : "nordic");
    fprintf(file, "resolution=%s\n", boat_resolution_name(s->resolution));
    fprintf(file, "lighting=%s\n", boat_title_lighting(s->lighting));
    fprintf(file, "host_mode=%s\nhost_location=%s\nhost_waves=%s\n",
        boat_title_host_mode(s->host_mode), boat_location(s->host_location)->name,
        s->host_waves ? "on" : "off");
    fclose(file);
}
