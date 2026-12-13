#include "wake_velocity/boat_title.h"
#include "boat_version.h"
#include "core/boat.h"
#include "core/boat_location.h"
#include "net/boat_net_protocol.h"
#include "platform/boat_assets.h"
#include "platform/frame_pacer.h"
#include "raylib.h"
#include "render/boat_skin.h"
#include "render/boat_ui.h"
#include "session/boat_replay.h"
#include "session/boat_work_menu.h"
#include "wake_velocity/boat_music.h"
#include "wake_velocity/wake_velocity_app.h"
#include "wake_velocity/wake_velocity_controls.h"
#include "wake_velocity/wake_velocity_input.h"
#include "wake_velocity/wake_velocity_servers.h"
#include <stdio.h>

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

enum { WIDTH = 320, HEIGHT = 200, ROW_HEIGHT = 16, HIGH_UI_SCALE = 2 };
#define TITLE_FRAME_WIDTH (WIDTH * BOAT_SCREEN_HIGH_SCALE)
#define TITLE_FRAME_HEIGHT (HEIGHT * BOAT_SCREEN_HIGH_SCALE)

typedef enum { ROW_SINGLE, ROW_MULTI, ROW_SETTINGS, ROW_CREDITS, ROW_EXIT, MAIN_ROWS } MainRow;
#if defined(__EMSCRIPTEN__)
typedef enum {
    ROW_PUBLIC_SERVER,
    ROW_ADDRESS,
    ROW_CONNECT,
    ROW_BACK,
    JOIN_ROWS,
    ROW_HOST_ROOM,
    ROW_LAN
} JoinRow;
#else
typedef enum {
    ROW_PUBLIC_SERVER,
    ROW_HOST_ROOM,
    ROW_LAN,
    ROW_ADDRESS,
    ROW_CONNECT,
    ROW_BACK,
    JOIN_ROWS
} JoinRow;
#endif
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

// A touch chooser floats above its panel: a value list, a save question or the leave question.
typedef enum { SHEET_NONE, SHEET_OPTIONS, SHEET_SAVE, SHEET_LEAVE } TouchSheet;
typedef enum {
    TOUCH_PLAY,
    TOUCH_SETUP,
    TOUCH_ROOMS,
    TOUCH_OPTIONS,
    TOUCH_CREDITS,
    TOUCH_LEAVE,
    TOUCH_MAIN_ROWS
} TouchMainRow;
enum { TOUCH_CAPTURE_WIDTH = 320, TOUCH_CAPTURE_HEIGHT = 692, TOUCH_OPTION_MAX = 32 };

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

// The browser has no work package, so its menu stops before WORKING HARBOUR.
static unsigned content_count(void)
{
#if defined(__EMSCRIPTEN__)
    return BOAT_TITLE_OUTER_WORKING_HARBOUR;
#else
    return BOAT_TITLE_OUTER_CONTENTS;
#endif
}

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
    Texture2D backdrop, backdrop_high, wordmark;
    Font ui, small; // m5x7 labels/values; m3x6 hints/footer, baked at their native 16 px em.
    RenderTexture2D target; // Low composition, or the transparent high-resolution UI overlay.
    RenderTexture2D frame; // High only: the backdrop and overlay composed at 1280x800.
    BoatResolution resolution; // The target follows the saved setting.
    int ui_scale; // Target pixels per 320x200 logical pixel: 1 low, 2 high.
    bool touch; // Coarse pointer: the adaptive full-viewport touch menu replaces the composition.
    int width, height; // Logical frame: 320x200 on desktop, the page viewport on touch.
    TouchSheet sheet; // A touch chooser over the panel; SHEET_NONE otherwise.
    int sheet_panel, sheet_row; // What the open sheet belongs to.
    Panel graphics_parent;
    int graphics_return_row;
    Panel panel; // The multiplayer or settings panel replaces the main rows.
    int selected;
    char *editing; // The text field being typed into, if any.
    char before[64]; // Its value when editing started, restored by Escape.
    double time, credits_started;
    // LAN search while the multiplayer panel is open (none in the browser).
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

static void draw_touch_ui(const Title *t, const BoatTitleSettings *s, const char *status);
static void touch_update(Title *t, BoatTitleSettings *s, const BoatAppInput *input,
    BoatTitleChoice *choice, bool *chosen);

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

static Color rgb(unsigned char r, unsigned char g, unsigned char b)
{
    return (Color) { r, g, b, 255 };
}

static int title_ui_scale(BoatResolution resolution)
{
    return resolution != BOAT_RESOLUTION_LOW ? HIGH_UI_SCALE : 1;
}

// Layout stays in the 320x200 frame; high resolution doubles positions into a 640x400 target while
// the bitmap fonts keep their native pixel size, like the in-game high-resolution HUD.
static int px(const Title *t, int value) { return value * t->ui_scale; }

static float pxf(const Title *t, float value) { return value * (float)t->ui_scale; }

static Rectangle scaled_rect(const Title *t, Rectangle r)
{
    return (Rectangle) { pxf(t, r.x), pxf(t, r.y), pxf(t, r.width), pxf(t, r.height) };
}

static void unload_title_targets(Title *t)
{
    if (IsRenderTextureValid(t->target))
        UnloadRenderTexture(t->target);
    if (IsRenderTextureValid(t->frame))
        UnloadRenderTexture(t->frame);
    t->target = (RenderTexture2D) { 0 };
    t->frame = (RenderTexture2D) { 0 };
}

static bool title_allocate(Title *t, BoatResolution resolution)
{
    int ui_scale = title_ui_scale(resolution);
    RenderTexture2D target = LoadRenderTexture(WIDTH * ui_scale, HEIGHT * ui_scale);
    if (!IsRenderTextureValid(target))
        return false;
    SetTextureFilter(target.texture, TEXTURE_FILTER_POINT);
    RenderTexture2D frame = { 0 };
    if (resolution != BOAT_RESOLUTION_LOW) {
        frame = LoadRenderTexture(TITLE_FRAME_WIDTH, TITLE_FRAME_HEIGHT);
        if (!IsRenderTextureValid(frame)) {
            UnloadRenderTexture(target);
            return false;
        }
        SetTextureFilter(frame.texture, TEXTURE_FILTER_POINT);
    }
    unload_title_targets(t);
    t->target = target;
    t->frame = frame;
    t->resolution = resolution;
    t->ui_scale = ui_scale;
    t->width = WIDTH;
    t->height = HEIGHT;
    return true;
}

// The touch title uses the page's whole viewport instead of a 320x200 letterbox, and it always
// composes at one logical pixel. The window backing stays 3x so the bitmap type keeps its grid.
static bool title_allocate_touch(Title *t, bool capture)
{
    int width = TOUCH_CAPTURE_WIDTH, height = TOUCH_CAPTURE_HEIGHT;
    int viewport_width, viewport_height;
    if (wake_app_viewport(&viewport_width, &viewport_height)) {
        width = viewport_width;
        height = viewport_height;
        SetWindowSize(width * 3, height * 3);
        wake_app_canvas_fit();
    } else if (!capture) {
        width = GetScreenWidth() / 3;
        height = GetScreenHeight() / 3;
        if (width < WIDTH)
            width = WIDTH;
        if (height < HEIGHT)
            height = HEIGHT;
    }
    RenderTexture2D target = LoadRenderTexture(width, height);
    if (!IsRenderTextureValid(target))
        return false;
    SetTextureFilter(target.texture, TEXTURE_FILTER_POINT);
    unload_title_targets(t);
    t->target = target;
    t->ui_scale = 1;
    t->width = width;
    t->height = height;
    return true;
}

static bool title_set_resolution(Title *t, BoatResolution resolution)
{
    return t->resolution == resolution || title_allocate(t, resolution);
}

// The TTF em square is 16 px; visible capitals are seven/six pixels high. Draw the
// native atlas 1:1 and align its capital top, rather than shrinking it to a nominal 7 px.
static int text_width(Font font, const char *text)
{
    return (int)roundf(MeasureTextEx(font, text, 16, 0).x);
}

static void draw_text(Font font, const char *text, int x, int y, Color ink)
{
    int top = font.glyphs[GetGlyphIndex(font, 'A')].offsetY;
    DrawTextEx(font, text, (Vector2) { (float)x, (float)(y - top) }, 16, 0, ink);
}

// Native bitmap wordmark: common cap height, stroke width and optical spacing.
static void draw_logo(const Title *t)
{
    int width = t->wordmark.width * t->ui_scale;
    DrawTextureEx(t->wordmark, (Vector2) { (float)((px(t, WIDTH) - width) / 2), (float)px(t, 20) },
        0, (float)t->ui_scale, WHITE);
}

static void crosshair(const Title *t, int x, int y, Color ink)
{
    int cx = px(t, x), cy = px(t, y), arm = px(t, 4);
    DrawLine(cx - arm, cy, cx + arm + 1, cy, ink);
    DrawLine(cx, cy - arm, cx, cy + arm + 1, ink);
    DrawPixel(cx, cy, (PROTEUS_WARM_MENU ? boat_ui_palette().text : rgb(188, 255, 243)));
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

static Rectangle row_bounds(const Title *t, int row)
{
    if (t->panel == PANEL_CREDITS)
        return (Rectangle) { 127, 171, 66, 14 };
    bool compact = t->ui_scale > 1;
    if (t->panel == PANEL_MAIN) {
        int stride = compact ? 9 : 14;
        return (Rectangle) { 70, (float)(109 + row * stride), 118, compact ? 8 : 13 };
    }
    int rows = row_count(t);
    // High resolution keeps the type native, so its rows compact to about one line of text.
    int height = compact                                             ? 9
        : (t->panel == PANEL_SETTINGS || t->panel == PANEL_GRAPHICS) ? 13
                                                                     : ROW_HEIGHT;
    int top = 86 + (5 - rows) * height / 2; // Centred on five rows' space.
    return (Rectangle) { 45, (float)(top + row * height), 230, height - 2 };
}

static void upper(char *out, size_t size, const char *text)
{
    size_t i = 0;
    for (; text[i] && i + 1 < size; ++i)
        out[i] = (char)toupper((unsigned char)text[i]);
    out[i] = 0;
}

// The tail of a long value, so the cursor end stays visible.
static const char *fit(Font font, const char *text, int width)
{
    while (*text && text_width(font, text) > width)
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
#if defined(__EMSCRIPTEN__)
        return 0;
#else
        return BOAT_FPS_COUNT;
#endif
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
        if (!graphics_count(s, row))
            return "THE BROWSER CONTROLS FRAME TIMING";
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
            snprintf(value, size, "%s", boat_music(s->soundtrack)->label);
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
            snprintf(value, size, "%s", row == ROW_FPS ? "BROWSER" : "LOW ONLY");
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
        static const char *labels[JOIN_ROWS]
#if defined(__EMSCRIPTEN__)
            = { "SERVER", "URL", "CONNECT", "BACK" };
#else
            = { "SERVER", "HOST A ROOM", "LAN", "ADDRESS", "CONNECT", "BACK" };
#endif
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
#if defined(__EMSCRIPTEN__)
    if (row == ROW_EXIT)
        *label = "BACK TO LAUNCHER";
#endif
}

// What the LAN row's room is, or how to make one appear.
static const char *lan_hint(const Title *t, char *out, size_t size)
{
    if (!t->searching) // The browser's WebRTC join hint is chosen before this is asked.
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

static void draw_menu(const Title *t, const BoatTitleSettings *s, const char *status)
{
    Rectangle first = row_bounds(t, 0), last = row_bounds(t, row_count(t) - 1);
    int top_l = (int)first.y - 5, height_l = (int)(last.y + last.height - first.y) + 10;
    int top = px(t, top_l), height = px(t, height_l);
    bool main = t->panel == PANEL_MAIN;
    int left = px(t, main ? 66 : 37), width = px(t, main ? 126 : 246);
    Color cyan = boat_ui_palette().edge, dim = boat_ui_palette().border;
    DrawRectangle(left, top, width, height, boat_ui_palette().panel);
    // Fine rules with brighter open corner brackets.
    DrawRectangleLines(left, top, width, height, dim);
    for (int side = 0; side < 2; ++side)
        for (int end = 0; end < 2; ++end) {
            int x = left + side * (width - 1), y = top + end * (height - 1);
            int bracket = px(t, 5), offset = px(t, 4);
            DrawRectangle(side ? x - offset : x, y, bracket, 1, cyan);
            DrawRectangle(x, end ? y - offset : y, 1, bracket, cyan);
        }
    if (main) {
        DrawLine(left - px(t, 6), top - px(t, 3), left - px(t, 6), top + height + px(t, 4), dim);
        DrawLine(left - px(t, 9), top + height + px(t, 3), left + width + px(t, 9),
            top + height + px(t, 3), dim);
        for (int y = top + px(t, 7); y < top + height; y += px(t, 7))
            DrawLine(left - px(t, 7), y, left - px(t, 4), y, dim);
        crosshair(t, 66 - 6, top_l - 3, cyan);
        crosshair(t, 66 + 126 + 6, top_l + height_l + 3, cyan);
    }
    for (int i = 0; i < row_count(t); ++i) {
        Rectangle row = row_bounds(t, i);
        Rectangle shown_row = scaled_rect(t, row);
        bool active = i == t->selected;
        if (main) {
            int rule = (int)row.y + (t->ui_scale > 1 ? 8 : 13);
            DrawLine(px(t, 71), px(t, rule), px(t, 187), px(t, rule), dim);
        }
        if (active) {
            DrawRectangleRec(shown_row, boat_ui_palette().selected);
            int x = px(t, main ? 74 : 51);
            int y = (int)shown_row.y + (int)((shown_row.height - 7) / 2);
            int arm = t->ui_scale > 1 ? 7 : 5;
            if (t->ui_scale == 1)
                y = (int)row.y + 4;
            for (int j = 0; j < 3; ++j)
                DrawLine(x + j, y + j, x + j, y + arm - j, boat_ui_palette().accent);
        }
        Color ink = active ? boat_ui_palette().selected_text : boat_ui_palette().text;
        if (!active && t->panel == PANEL_GRAPHICS && i != ROW_GRAPHICS_BACK
            && (i == ROW_NORDIC ? s->classic_water : !graphics_count(s, i)))
            ink = boat_ui_palette().hint;
        const char *label;
        char value[96];
        row_text(t, s, i, &label, value, sizeof(value));
        // The web's longer BACK TO LAUNCHER label also fits the compact main panel.
        // The 320x200 layout keeps its original text offset; the finer grid centres the caps.
        int text_y = (int)shown_row.y + (t->ui_scale == 1 ? 3 : (int)((shown_row.height - 7) / 2));
        draw_text(t->ui, label, px(t, main ? 84 : 72), text_y, ink);
        if (value[0]) {
            int value_x = px(t,
                t->panel == PANEL_JOIN && i == ROW_ADDRESS ? 122
                    : t->panel == PANEL_NORDIC || t->panel == PANEL_GRAPHICS
                        || (t->panel == PANEL_SETTINGS && i == ROW_MUSIC)
                    ? 154
                    : 142);
            const char *shown = fit(t->ui, value, px(t, 268) - value_x);
            draw_text(t->ui, shown, value_x, text_y, ink);
            bool typing = t->editing && active;
            if (typing && fmod(t->time, .8) < .5)
                DrawRectangle(value_x + 1 + text_width(t->ui, shown), text_y, 3, 7, ink);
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
        hint = "LEFT / RIGHT OR CLICK: CHOOSE MUSIC";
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
#if defined(__EMSCRIPTEN__)
    if (!hint && t->panel == PANEL_JOIN)
        hint = "JOIN A WEBRTC ROOM: WS:// OR WSS://";
#endif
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
        const char *shown = fit(t->small, hint, px(t, WIDTH - 12));
        int width = text_width(t->small, shown);
        int x = (px(t, WIDTH) - width) / 2;
        int y = main ? px(t, top_l - 15) : px(t, top_l + height_l + 3);
        DrawRectangle(x - 3, y - 1, width + 6, 9, boat_ui_palette().shadow);
        draw_text(t->small, shown, x, y + 1, status ? rgb(255, 236, 175) : boat_ui_palette().hint);
    }
}

static void draw_footer_text(const Title *t, Font font, const char *label, int x)
{
    int y = px(t, 190);
    draw_text(font, label, px(t, x) + 1, y + 1, (Color) { 10, 45, 65, 130 });
    draw_text(font, label, px(t, x), y,
        (PROTEUS_WARM_MENU ? boat_ui_palette().edge : rgb(162, 219, 217)));
}

// Coverage antialiasing for the credits water only. Keep fractional positions until
// rasterization so slow movement fades between pixels instead of jumping whole rows.
static void credits_water_line(const Title *t, Vector2 a, Vector2 b, Color ink)
{
    bool steep = fabsf(b.y - a.y) > fabsf(b.x - a.x);
    if (steep) {
        a = (Vector2) { a.y, a.x };
        b = (Vector2) { b.y, b.x };
    }
    if (a.x > b.x) {
        Vector2 swap = a;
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
        Color lower = ink, upper = ink;
        lower.a = (unsigned char)roundf(ink.a * (1 - fraction));
        upper.a = (unsigned char)roundf(ink.a * fraction);
        DrawPixel(steep ? base : x, steep ? x : base, lower);
        DrawPixel(steep ? base + 1 : x, steep ? x : base + 1, upper);
    }
}

// Presentation-only animation: no session or random state.
static void draw_credits(const Title *t)
{
    BoatUiPalette p = boat_ui_palette();
    double elapsed = t->time - t->credits_started;
    float phase = (float)elapsed;
    DrawRectangle(0, px(t, 58), px(t, WIDTH), px(t, 129), p.shadow);
    // A receding water grid, with travelling crests instead of a space/star effect.
    for (int z = 0; z < 13; ++z) {
        float depth = (float)fmod(z + elapsed * .6, 13.0) / 13;
        float y = 73 + depth * depth * 111;
        Color ink = Fade(p.border, .25f + depth * .3f);
        for (int x = 0; x < WIDTH; x += 4) {
            float dy = sinf(x * .035f + phase * 1.8f + z) * depth * 3;
            float next = sinf((x + 4) * .035f + phase * 1.8f + z) * depth * 3;
            credits_water_line(t, (Vector2) { pxf(t, (float)x), pxf(t, y + dy) },
                (Vector2) { pxf(t, (float)x + 4), pxf(t, y + next) }, ink);
        }
    }
    for (int x = -320; x <= 640; x += 64)
        credits_water_line(t, (Vector2) { pxf(t, 160 + (x - 160) / 8.0f), pxf(t, 73) },
            (Vector2) { pxf(t, (float)x), pxf(t, 185) }, Fade(p.border, .2f));
    const char *heading = "CREDITS";
    DrawRectangle(px(t, 119), px(t, 49), px(t, 82), px(t, 14), p.panel);
    draw_text(
        t->ui, heading, (px(t, WIDTH) - text_width(t->ui, heading)) / 2, px(t, 52), p.selected);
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
        { "raylib", false },
        { "ENet", false },
        { "libcurl", false },
        { "", false },
        { "", false },
        { "A PROTEUS GAME", true },
    };
    int count = (int)(sizeof(lines) / sizeof(lines[0]));
    int period = count * 14 + 112;
    int origin = 98 - (int)fmod(elapsed * 10, period);
    DrawLine(px(t, 24), px(t, 64), px(t, 296), px(t, 64), p.border);
    DrawLine(px(t, 24), px(t, 165), px(t, 296), px(t, 165), p.border);
    // Scissor coordinates follow the target grid; text keeps its native size.
    BeginScissorMode(px(t, 24), px(t, 66), px(t, 272), px(t, 97));
    for (int copy = 0; copy < 2; ++copy)
        for (int i = 0; i < count; ++i) {
            int y = origin + copy * period + i * 14;
            if (y < 59 || y >= 163 || !lines[i].text[0])
                continue;
            int x = (px(t, WIDTH) - text_width(t->ui, lines[i].text)) / 2;
            draw_text(t->ui, lines[i].text, x + 1, px(t, y) + 1, p.shadow);
            draw_text(t->ui, lines[i].text, x, px(t, y), lines[i].heading ? p.selected : p.text);
        }
    EndScissorMode();
    DrawRectangleRec(scaled_rect(t, row_bounds(t, 0)), p.selected);
    draw_text(t->ui, "< BACK", px(t, 142), px(t, 175), p.selected_text);
}

// -- Touch title -------------------------------------------------------------------------------
// A coarse pointer gets a full-viewport list instead of the 320x200 composition. The page's
// adaptive viewport has a 320-pixel short side in portrait and 200 in landscape, so dividing the
// short side by eight gives the same 44-49 CSS-pixel row on a phone in either orientation.
// The desktop path above is deliberately untouched.

typedef struct {
    int width, height;
    int row, gap, margin;
    int font, small; // Integer scales for m5x7 and m3x6.
    bool wide;
} TouchLayout;

typedef struct {
    int index, logical; // row_text's index, and the enum row used for actions.
} TouchRow;

typedef struct {
    float rect[WAKE_TOUCH_MENU_RECTS][4];
    int count;
} TouchHitRects;

static TouchLayout touch_metrics(const Title *t)
{
    TouchLayout l = { .width = t->width, .height = t->height };
    int short_side = t->width < t->height ? t->width : t->height;
    l.row = short_side / 8;
    if (l.row < 16)
        l.row = 16;
    l.gap = l.row / 5;
    if (l.gap < 3)
        l.gap = 3;
    l.margin = l.row / 2;
    if (l.margin < 6)
        l.margin = 6;
    l.font = l.row >= 30 ? 2 : 1;
    l.small = l.font;
    l.wide = t->width > t->height;
    return l;
}

static int touch_text_width(Font font, const char *text, int scale)
{
    return (int)roundf(MeasureTextEx(font, text, 16.0f * scale, 0).x);
}

static void touch_text(Font font, const char *text, int x, int y, int scale, Color ink)
{
    int top = font.glyphs[GetGlyphIndex(font, 'A')].offsetY;
    DrawTextEx(font, text, (Vector2) { (float)x, (float)(y - top * scale) }, 16.0f * scale, 0, ink);
}

static void touch_text_right(Font font, const char *text, int right, int y, int scale, Color ink)
{
    touch_text(font, text, right - touch_text_width(font, text, scale), y, scale, ink);
}

static const char *touch_fit(Font font, const char *text, int scale, int width)
{
    while (*text && touch_text_width(font, text, scale) > width)
        ++text;
    return text;
}

// The desktop value format uses "< VALUE >" to advertise Left/Right. Touch rows use a chevron
// instead, so drop the brackets and their padding.
static void touch_plain_value(const char *value, char *out, size_t size)
{
    size_t at = 0;
    for (const char *p = value; *p && at + 1 < size; ++p) {
        if (*p == '<' || *p == '>')
            continue;
        if (*p == ' ' && (at == 0 || out[at - 1] == ' '))
            continue;
        out[at++] = *p;
    }
    while (at && out[at - 1] == ' ')
        --at;
    out[at] = 0;
}

static void touch_add(TouchHitRects *hits, const Title *t, Rectangle r)
{
    if (hits->count >= WAKE_TOUCH_MENU_RECTS)
        return;
    float *rect = hits->rect[hits->count++];
    rect[0] = r.x / t->width;
    rect[1] = r.y / t->height;
    rect[2] = r.width / t->width;
    rect[3] = r.height / t->height;
}

static void touch_publish(const Title *t, const TouchHitRects *hits)
{
    if (hits->count && t->touch)
        wake_touch_menu_layout(&hits->rect[0][0], hits->count);
}

static void touch_backdrop(const Title *t, const TouchLayout *l)
{
    BoatUiPalette p = boat_ui_palette();
    if (l->wide) {
        float scale = fmaxf((float)t->width / 320.0f, (float)t->height / 200.0f);
        float sw = (float)t->width / scale, sh = (float)t->height / scale;
        DrawTexturePro(t->backdrop, (Rectangle) { (320.0f - sw) / 2, (200.0f - sh) / 2, sw, sh },
            (Rectangle) { 0, 0, (float)t->width, (float)t->height }, (Vector2) { 0 }, 0, WHITE);
        DrawRectangle(0, 0, t->width, t->height, Fade(p.shadow, .38f));
        return;
    }
    int hero = t->width * 200 / 320;
    DrawTexturePro(t->backdrop, (Rectangle) { 0, 0, 320, 200 },
        (Rectangle) { 0, 0, (float)t->width, (float)hero }, (Vector2) { 0 }, 0, WHITE);
    DrawRectangleGradientV(0, hero, t->width, t->height - hero, p.shadow, p.panel);
    DrawRectangle(0, hero - 2, t->width, 4, Fade(p.panel, .55f));
}

static void touch_logo(const Title *t, const TouchLayout *l)
{
    int y = l->margin;
    int width = t->width - 2 * l->margin;
    if (t->wordmark.width > width) {
        int height = t->wordmark.height * width / t->wordmark.width;
        DrawTexturePro(t->wordmark,
            (Rectangle) { 0, 0, (float)t->wordmark.width, (float)t->wordmark.height },
            (Rectangle) { (float)l->margin, (float)y, (float)width, (float)height },
            (Vector2) { 0 }, 0, WHITE);
        return;
    }
    DrawTexture(t->wordmark, (t->width - t->wordmark.width) / 2, y, WHITE);
}

static int touch_chevron_size(const TouchLayout *l) { return l->row / 2 + l->font * 2; }

static void touch_chevron_right(int x, int y, int size, Color ink)
{
    int arm = size / 4;
    DrawLine(x, y - arm, x + arm, y, ink);
    DrawLine(x, y + arm, x + arm, y, ink);
    DrawLine(x + 1, y - arm, x + arm + 1, y, ink);
    DrawLine(x + 1, y + arm, x + arm + 1, y, ink);
}

static void touch_chevron_left(int x, int y, int size, Color ink)
{
    int arm = size / 4;
    DrawLine(x + arm, y - arm, x, y, ink);
    DrawLine(x + arm, y + arm, x, y, ink);
    DrawLine(x + arm + 1, y - arm, x + 1, y, ink);
    DrawLine(x + arm + 1, y + arm, x + 1, y, ink);
}

static int touch_menu_left(const Title *t, const TouchLayout *l, int *width)
{
    int w = t->width - 2 * l->margin;
    if (l->wide) {
        int max = t->width * 3 / 4; // A wide phone should not stretch the list across both hands.
        if (w > max)
            w = max;
    }
    *width = w;
    return (t->width - w) / 2;
}

static Rectangle touch_main_bounds(const Title *t, const TouchLayout *l, int row)
{
    int width;
    int left = touch_menu_left(t, l, &width);
    int half = (width - l->gap) / 2;
    int footer = t->height - l->margin - l->row;
    if (row == TOUCH_CREDITS)
        return (Rectangle) { left, footer, half, l->row };
    if (row == TOUCH_LEAVE)
        return (Rectangle) { left + half + l->gap, footer, half, l->row };
    int y = footer - l->gap - l->row;
    if (row == TOUCH_OPTIONS)
        return (Rectangle) { left, y, width, l->row };
    y -= l->gap + l->row;
    if (row == TOUCH_ROOMS)
        return (Rectangle) { left, y, width, l->row };
    y -= l->gap + l->row;
    if (row == TOUCH_SETUP)
        return (Rectangle) { left, y, width, l->row };
    int play_height = l->wide ? l->row : l->row * 3 / 2;
    y -= l->gap + play_height;
    return (Rectangle) { left, y, width, play_height };
}

static void touch_play_subtitle(const BoatTitleSettings *s, char *out, size_t size)
{
    const char *place = boat_title_place(s);
    if (s->location == BOAT_LOCATION_OUTER)
        snprintf(out, size, "%s  %s", place, outer_contents[s->outer_content].label);
    else
        snprintf(out, size, "%s", place);
}

static void touch_draw_main(
    const Title *t, const BoatTitleSettings *s, const TouchLayout *l, TouchHitRects *hits)
{
    BoatUiPalette p = boat_ui_palette();
    static const char *const labels[TOUCH_MAIN_ROWS]
        = { "PLAY", "SETUP", "ROOMS", "OPTIONS", "CREDITS",
#if defined(__EMSCRIPTEN__)
              "LAUNCHER"
#else
              "QUIT"
#endif
          };
    Rectangle first = touch_main_bounds(t, l, TOUCH_PLAY);
    int top = (int)first.y - l->gap * 2;
    DrawRectangle(0, top, t->width, t->height - top, Fade(p.shadow, .58f));
    char subtitle[96];
    touch_play_subtitle(s, subtitle, sizeof(subtitle));
    for (int row = 0; row < TOUCH_MAIN_ROWS; ++row) {
        Rectangle r = touch_main_bounds(t, l, row);
        bool primary = row == TOUCH_PLAY;
        bool footer = row == TOUCH_CREDITS || row == TOUCH_LEAVE;
        bool chevron = row == TOUCH_SETUP || row == TOUCH_ROOMS || row == TOUCH_OPTIONS;
        Color ink = primary ? p.selected_text : p.text;
        DrawRectangleRec(r, primary ? p.selected : (footer ? p.shadow : p.panel));
        DrawRectangleLinesEx(r, 1, primary ? p.accent : p.border);
        int x = (int)r.x + l->row / 2;
        int text_y = (int)r.y + (int)((r.height - 7 * l->font) / 2);
        if (footer) {
            int width = touch_text_width(t->ui, labels[row], l->small);
            touch_text(t->ui, labels[row], (int)(r.x + (r.width - width) / 2),
                (int)r.y + (int)((r.height - 7 * l->small) / 2), l->small, p.text);
            touch_add(hits, t, r);
            continue;
        }
        if (primary) {
            int arm = l->font * 3;
            int cy = (int)(r.y + r.height / 2);
            DrawTriangle((Vector2) { (float)x, (float)(cy - arm) },
                (Vector2) { (float)x, (float)(cy + arm) },
                (Vector2) { (float)(x + arm), (float)cy }, ink);
            x += arm + l->gap;
            if (l->wide) {
                touch_text(t->ui, labels[row], x, text_y, l->font, ink);
                int room = (int)(r.x + r.width) - x - touch_text_width(t->ui, labels[row], l->font)
                    - l->gap * 2;
                const char *shown = touch_fit(t->small, subtitle, l->small, room);
                touch_text_right(t->small, shown, (int)(r.x + r.width) - l->gap, text_y, l->small,
                    Fade(ink, .8f));
            } else {
                touch_text(t->ui, labels[row], x, (int)r.y + l->gap, l->font, ink);
                touch_text(t->small, subtitle, x, (int)r.y + l->gap + 8 * l->font + 2, l->small,
                    Fade(ink, .8f));
            }
        } else {
            touch_text(t->ui, labels[row], x, text_y, l->font, ink);
            if (chevron)
                touch_chevron_right((int)(r.x + r.width - l->row / 2), (int)(r.y + r.height / 2),
                    touch_chevron_size(l), p.hint);
        }
        touch_add(hits, t, r);
    }
    int version_y = t->height - l->margin + 1;
    touch_text(t->small, PROTEUS_VERSION, l->margin, version_y, l->small, Fade(p.hint, .8f));
}

static int touch_panel_rows(const Title *t, TouchRow *rows, int capacity)
{
    int count = 0;
    if (t->panel == PANEL_SINGLE) {
        int visible = solo_count(t);
        for (int i = 0; i < visible && count < capacity; ++i) {
            int logical = solo_row(t, i);
            if (logical != ROW_SOLO_BACK)
                rows[count++] = (TouchRow) { i, logical };
        }
        return count;
    }
    int total = row_count(t);
    for (int i = 0; i < total && count < capacity; ++i) {
        if (t->panel == PANEL_SETTINGS && (i == ROW_NAME || i == ROW_MOUSE || i == ROW_DONE))
            continue;
        // The address field needs a soft keyboard; touch joins from the server/LAN chooser.
        if (t->panel == PANEL_JOIN && (i == ROW_ADDRESS || i == ROW_CONNECT || i == ROW_BACK))
            continue;
        if (t->panel == PANEL_NORDIC && i == NORDIC_ROWS)
            continue;
        if (t->panel == PANEL_GRAPHICS && i == ROW_GRAPHICS_BACK)
            continue;
        if (t->panel == PANEL_HOST && i == ROW_HOST_BACK)
            continue;
        rows[count++] = (TouchRow) { i, i };
    }
    return count;
}

static bool touch_action_row(int panel, int logical)
{
    return (panel == PANEL_SINGLE && logical == ROW_SOLO_START)
        || (panel == PANEL_HOST && logical == ROW_START)
        || (panel == PANEL_JOIN && logical == ROW_CONNECT);
}

static bool touch_opens_sheet(int panel, int logical)
{
    if (panel == PANEL_SINGLE)
        return logical <= ROW_SOLO_WATER;
    if (panel == PANEL_SETTINGS)
        return logical == ROW_BOAT || logical == ROW_MUSIC;
    if (panel == PANEL_GRAPHICS || panel == PANEL_NORDIC)
        return true;
    if (panel == PANEL_JOIN)
        return logical == ROW_PUBLIC_SERVER || logical == ROW_LAN;
    if (panel == PANEL_HOST)
        return logical <= ROW_WATER;
    return false;
}

static Rectangle touch_row_bounds(const Title *t, const TouchLayout *l, int position, int count)
{
    int columns = l->wide ? 2 : 1;
    if (count > 8)
        columns = l->wide ? 6 : 4;
    int line = position / columns, column = position % columns;
    int width = (t->width - 2 * l->margin - (columns - 1) * l->gap) / columns;
    int header = l->margin + l->row + l->gap;
    return (Rectangle) { l->margin + column * (width + l->gap),
        (float)(header + line * (l->row + l->gap)), (float)width, (float)l->row };
}

// START/CONNECT sits on the bottom edge, where a thumb reaches it, rather than after the values.
static Rectangle touch_panel_bounds(
    const Title *t, const TouchLayout *l, int position, int count, bool sticky_last)
{
    if (sticky_last && position == count - 1)
        return (Rectangle) { l->margin, t->height - l->margin - l->row, t->width - 2 * l->margin,
            l->row };
    return touch_row_bounds(t, l, position, count);
}

static void touch_draw_header(
    const Title *t, const TouchLayout *l, const char *title, TouchHitRects *hits, Rectangle *back)
{
    BoatUiPalette p = boat_ui_palette();
    *back = (Rectangle) { l->margin, l->margin, l->row, l->row };
    DrawRectangleRec(*back, p.panel);
    DrawRectangleLinesEx(*back, 2, p.edge);
    touch_chevron_left((int)back->x + l->row / 4, (int)(back->y + back->height / 2),
        touch_chevron_size(l), p.text);
    int left = (int)(back->x + back->width) + l->gap;
    int available = t->width - l->margin - left;
    Font font = t->ui;
    int scale = l->font;
    if (touch_text_width(font, title, scale) > available) {
        font = t->small;
        scale = l->small;
    }
    const char *shown = touch_fit(font, title, scale, available);
    int width = touch_text_width(font, shown, scale);
    touch_text(font, shown, left + (available - width) / 2,
        l->margin + (int)((l->row - 7 * scale) / 2), scale, p.text);
    touch_add(hits, t, *back);
}

// Greedy word wrap in the compact face, at most MAX_LINES lines. Notes and connection messages
// are not cut from the left the way a value is.
static int touch_paragraph(
    const Title *t, const TouchLayout *l, const char *text, int y, int max_lines)
{
    BoatUiPalette p = boat_ui_palette();
    int max_width = t->width - 2 * l->margin;
    int line = 0;
    const char *at = text;
    char buffer[512];
    while (*at && line < max_lines) {
        const char *scan = at, *line_end = at;
        size_t best = 0;
        while (*scan) {
            const char *word_end = scan;
            while (*word_end && *word_end != ' ')
                ++word_end;
            size_t length = (size_t)(word_end - at);
            if (length >= sizeof(buffer))
                length = sizeof(buffer) - 1;
            memcpy(buffer, at, length);
            buffer[length] = 0;
            if (touch_text_width(t->small, buffer, l->small) > max_width && best)
                break;
            best = length;
            line_end = word_end;
            scan = word_end;
            while (*scan == ' ')
                ++scan;
        }
        if (!best)
            break;
        size_t length = (size_t)(line_end - at);
        while (length && at[length - 1] == ' ')
            --length;
        memcpy(buffer, at, length);
        buffer[length] = 0;
        int width = touch_text_width(t->small, buffer, l->small);
        touch_text(t->small, buffer, (t->width - width) / 2, y + line * (8 * l->small + 2),
            l->small, p.hint);
        ++line;
        at = line_end;
        while (*at == ' ')
            ++at;
    }
    return line;
}

static void touch_draw_message_at(const Title *t, const TouchLayout *l, const char *text, int y)
{
    BoatUiPalette p = boat_ui_palette();
    DrawRectangle(
        l->margin - 3, y - 2, t->width - 2 * l->margin + 6, 2 * (8 * l->small + 2) + 2, p.shadow);
    touch_paragraph(t, l, text, y, 2);
}

static void touch_draw_message(const Title *t, const TouchLayout *l, const char *text)
{
    touch_draw_message_at(
        t, l, text, t->height - l->margin - l->row - l->gap - 2 * (8 * l->small + 2));
}

static void touch_draw_panel(
    const Title *t, const BoatTitleSettings *s, const TouchLayout *l, TouchHitRects *hits)
{
    BoatUiPalette p = boat_ui_palette();
    static const char *const titles[] = { "", "SINGLE PLAYER", "ROOMS", "HOST A ROOM", "OPTIONS",
        "GRAPHICS", "NORDIC WATER", "CREDITS" };
    DrawRectangle(0, 0, t->width, t->height, Fade(p.shadow, .55f));
    Rectangle back;
    touch_draw_header(t, l, titles[t->panel], hits, &back);
    TouchRow rows[TOUCH_OPTION_MAX];
    int count = touch_panel_rows(t, rows, TOUCH_OPTION_MAX);
    bool sticky_last = count > 0 && touch_action_row(t->panel, rows[count - 1].logical);
    for (int i = 0; i < count; ++i) {
        Rectangle r = touch_panel_bounds(t, l, i, count, sticky_last);
        const char *label;
        char value[96];
        row_text(t, s, rows[i].index, &label, value, sizeof(value));
        bool action = touch_action_row(t->panel, rows[i].logical);
        bool opens = touch_opens_sheet(t->panel, rows[i].logical);
        bool graphics = (t->panel == PANEL_SINGLE && rows[i].logical == ROW_SOLO_GRAPHICS)
            || (t->panel == PANEL_SETTINGS && rows[i].logical == ROW_GRAPHICS);
        bool disabled = t->panel == PANEL_GRAPHICS
            && (rows[i].logical == ROW_NORDIC ? s->classic_water
                                              : !graphics_count(s, rows[i].logical));
        Color ink = disabled ? p.hint : action ? p.selected_text : p.text;
        DrawRectangleRec(r, action ? p.selected : p.panel);
        DrawRectangleLinesEx(r, 1, action ? p.accent : p.border);
        int x = (int)r.x + l->gap;
        int text_y = (int)r.y + (int)((r.height - 7 * l->font) / 2);
        int available = (int)r.width - 2 * l->gap;
        if (opens || graphics) {
            char plain[96];
            if (t->panel == PANEL_GRAPHICS && rows[i].logical == ROW_NORDIC)
                snprintf(plain, sizeof(plain), "%s", disabled ? "OFF" : "ADJUST");
            else if (graphics)
                snprintf(plain, sizeof(plain), "%s", resolutions[s->resolution]);
            else
                touch_plain_value(value, plain, sizeof(plain));
            int chevron_x = (int)(r.x + r.width - l->gap - l->font * 4);
            int value_width = touch_text_width(t->small, plain, l->small);
            int label_width = touch_text_width(t->ui, label, l->font);
            if (label_width + value_width + l->font * 8 > available) {
                touch_text(t->small, label, x, text_y, l->small, ink);
                touch_text_right(
                    t->small, plain, chevron_x - l->gap, text_y, l->small, Fade(ink, .85f));
            } else {
                touch_text(t->ui, label, x, text_y, l->font, ink);
                touch_text_right(
                    t->small, plain, chevron_x - l->gap, text_y, l->small, Fade(ink, .85f));
            }
            if (!disabled)
                touch_chevron_right(
                    chevron_x, (int)(r.y + r.height / 2), touch_chevron_size(l), p.hint);
        } else {
            const char *shown = touch_fit(t->ui, label, l->font, available);
            touch_text(t->ui, shown, x, text_y, l->font, ink);
        }
        touch_add(hits, t, r);
    }
}

static int touch_option_count(const Title *t, const BoatTitleSettings *s, int panel, int row)
{
    (void)t;
    (void)s;
    if (panel == PANEL_SINGLE) {
        if (row == ROW_SOLO_PLACE)
            return (int)place_count(s);
        if (row == ROW_SOLO_CONTENT)
            return (int)content_count();
        if (row == ROW_SOLO_WATER)
            return 2;
        return 0;
    }
    if (panel == PANEL_SETTINGS) {
        if (row == ROW_BOAT)
            return BOAT_SKIN_COUNT;
        if (row == ROW_MUSIC)
            return BOAT_MUSIC_COUNT;
        return 0;
    }
    if (panel == PANEL_NORDIC)
        return NORDIC_CHOICES;
    if (panel == PANEL_GRAPHICS)
        return graphics_count(s, row);
    if (panel == PANEL_JOIN) {
        if (row == ROW_PUBLIC_SERVER)
            return wake_servers_count();
#if !defined(__EMSCRIPTEN__)
        if (row == ROW_LAN)
            return (int)t->found.count;
#endif
        return 0;
    }
    if (panel == PANEL_HOST) {
        if (row == ROW_MODE)
            return BOAT_TITLE_HOST_MODES;
        if (row == ROW_PLACE)
            return BOAT_LOCATION_OUTER + 1;
        if (row == ROW_WATER)
            return 2;
    }
    return 0;
}

static int touch_option_current(const Title *t, const BoatTitleSettings *s, int panel, int row)
{
    if (panel == PANEL_SINGLE) {
        if (row == ROW_SOLO_PLACE)
            return (int)place_index(s);
        if (row == ROW_SOLO_CONTENT)
            return (int)s->outer_content;
        if (row == ROW_SOLO_WATER)
            return s->waves ? 0 : 1;
    } else if (panel == PANEL_SETTINGS) {
        if (row == ROW_BOAT)
            return (int)s->skin;
        if (row == ROW_MUSIC)
            return (int)s->soundtrack;
    } else if (panel == PANEL_GRAPHICS) {
        return graphics_current(s, row);
    } else if (panel == PANEL_NORDIC) {
        return s->nordic.value[row];
    } else if (panel == PANEL_JOIN) {
        if (row == ROW_PUBLIC_SERVER)
            return (int)t->public_shown;
#if !defined(__EMSCRIPTEN__)
        if (row == ROW_LAN)
            return (int)t->shown;
#endif
    } else if (panel == PANEL_HOST) {
        if (row == ROW_MODE)
            return (int)s->host_mode;
        if (row == ROW_PLACE)
            return (int)host_location(s);
        if (row == ROW_WATER)
            return s->host_waves ? 0 : 1;
    }
    return -1;
}

static void touch_option_text(const Title *t, const BoatTitleSettings *s, int panel, int row,
    int index, char *out, size_t size)
{
    (void)t;
    (void)s;
    out[0] = 0;
    if (panel == PANEL_SINGLE) {
        if (row == ROW_SOLO_PLACE)
            snprintf(out, size, "%s", place_title(s, place_at(s, (unsigned)index)));
        else if (row == ROW_SOLO_CONTENT)
            snprintf(out, size, "%s", outer_contents[index].label);
        else if (row == ROW_SOLO_WATER)
            snprintf(out, size, "%s", index == 0 ? "ON" : "OFF");
        return;
    }
    if (panel == PANEL_SETTINGS) {
        if (row == ROW_BOAT) {
            char name[32];
            upper(name, sizeof(name), boat_skin_name(index));
            snprintf(out, size, "%s", name);
        } else if (row == ROW_MUSIC)
            snprintf(out, size, "%s", boat_music(index)->label);
        return;
    }
    if (panel == PANEL_NORDIC) {
        upper(out, size, nordic[row].names[index]);
        return;
    }
    if (panel == PANEL_GRAPHICS) {
        graphics_value(row, index, out, size);
        return;
    }
    if (panel == PANEL_JOIN) {
        char name[64];
        if (row == ROW_PUBLIC_SERVER) {
            wake_servers_text(index, WAKE_SERVER_NAME, name, sizeof(name));
            upper(out, size, name);
        }
#if !defined(__EMSCRIPTEN__)
        else if (row == ROW_LAN) {
            boat_net_lan_endpoint(&t->found.rooms[index], name, sizeof(name));
            if (t->found.rooms[index].name[0])
                snprintf(name, sizeof(name), "%s", t->found.rooms[index].name);
            upper(out, size, name);
        }
#endif
        return;
    }
    if (panel == PANEL_HOST) {
        static const char *const modes[BOAT_TITLE_HOST_MODES]
            = { "FREE BOATING", "DEATHMATCH", "RIVER RACE", "SHELTER HUNT" };
        if (row == ROW_MODE)
            snprintf(out, size, "%s", modes[index]);
        else if (row == ROW_PLACE)
            snprintf(out, size, "%s", boat_location(index)->title);
        else if (row == ROW_WATER)
            snprintf(out, size, "%s", index == 0 ? "WAVES" : "CALM");
    }
}

static void touch_finish_save(
    Title *t, BoatTitleSettings *s, BoatSaveAction action, BoatTitleChoice *choice, bool *chosen)
{
    if (action == BOAT_SAVE_START_CONTINUE || action == BOAT_SAVE_START_NEW) {
        s->work_new = action == BOAT_SAVE_START_NEW;
        *choice = BOAT_TITLE_SINGLE;
        *chosen = true;
    } else if (action == BOAT_SAVE_DELETE_FILE) {
        bool ok = wake_work_title_delete(&t->slot);
        solo_refresh(t, s);
        snprintf(s->message, sizeof(s->message), "%s",
            ok ? "SAVE DELETED" : "COULD NOT DELETE THE SAVE");
    }
}

static void touch_option_apply(Title *t, BoatTitleSettings *s, int panel, int row, int index,
    BoatTitleChoice *choice, bool *chosen)
{
    if (panel == PANEL_SINGLE) {
        if (row == ROW_SOLO_PLACE) {
            s->location = place_at(s, (unsigned)index);
            solo_refresh(t, s);
        } else if (row == ROW_SOLO_CONTENT) {
            s->outer_content = (unsigned)index;
            solo_refresh(t, s);
        } else if (row == ROW_SOLO_WATER)
            s->waves = index == 0;
    } else if (panel == PANEL_SETTINGS) {
        if (row == ROW_BOAT)
            s->skin = (unsigned)index;
        else if (row == ROW_MUSIC)
            s->soundtrack = (unsigned)index;
    } else if (panel == PANEL_GRAPHICS) {
        graphics_apply(s, row, index);
    } else if (panel == PANEL_NORDIC) {
        s->nordic.value[row] = index;
    } else if (panel == PANEL_JOIN) {
        if (row == ROW_PUBLIC_SERVER) {
            if (wake_servers_compatible(index, BOAT_NET_VERSION, BOAT_PHYSICS_REVISION)) {
                wake_servers_text(index, WAKE_SERVER_ADDRESS, s->address, sizeof(s->address));
                t->public_shown = (unsigned)index;
                *choice = BOAT_TITLE_JOIN;
                *chosen = true;
            } else {
                snprintf(s->message, sizeof(s->message), "OTHER GAME VERSION; USE MATCHING CLIENT");
            }
        }
#if !defined(__EMSCRIPTEN__)
        else if (row == ROW_LAN) {
            boat_net_lan_endpoint(&t->found.rooms[index], s->address, sizeof(s->address));
            t->shown = (unsigned)index;
            *choice = BOAT_TITLE_JOIN;
            *chosen = true;
        }
#endif
    } else if (panel == PANEL_HOST) {
        if (row == ROW_MODE)
            s->host_mode = (unsigned)index;
        else if (row == ROW_PLACE)
            s->host_location = (unsigned)index;
        else if (row == ROW_WATER)
            s->host_waves = index == 0;
    }
}

static void touch_open_sheet(Title *t, BoatTitleSettings *s, int row)
{
    if (t->panel == PANEL_SINGLE && row == ROW_SOLO_SAVE) {
        t->sheet = SHEET_SAVE;
        t->sheet_panel = t->panel;
        t->sheet_row = row;
        return;
    }
    int count = touch_option_count(t, s, t->panel, row);
    if (!count) {
        if (t->panel == PANEL_JOIN && row == ROW_LAN)
            snprintf(s->message, sizeof(s->message), "NO ROOMS FOUND ON THIS NETWORK YET");
        else if (t->panel == PANEL_JOIN && row == ROW_PUBLIC_SERVER)
            snprintf(s->message, sizeof(s->message), "NO PUBLIC SERVER IS AVAILABLE");
        return;
    }
    t->sheet = SHEET_OPTIONS;
    t->sheet_panel = t->panel;
    t->sheet_row = row;
}

static int touch_sheet_count(const Title *t, const BoatTitleSettings *s)
{
    if (t->sheet == SHEET_LEAVE)
        return 2;
    if (t->sheet == SHEET_SAVE) {
        if (t->save.confirming)
            return 2;
        return 1 + (t->save.available ? 1 : 0) + (t->save.present ? 1 : 0);
    }
    return touch_option_count(t, s, t->sheet_panel, t->sheet_row);
}

static int touch_sheet_current(const Title *t, const BoatTitleSettings *s)
{
    if (t->sheet == SHEET_SAVE) {
        if (t->save.confirming)
            return t->save.yes ? 0 : 1;
        int at = 0;
        if (t->save.available) {
            if (t->save.mode == BOAT_SAVE_CONTINUE)
                return 0;
            ++at;
        }
        if (t->save.mode == BOAT_SAVE_NEW)
            return at;
        return at + 1;
    }
    if (t->sheet == SHEET_OPTIONS)
        return touch_option_current(t, s, t->sheet_panel, t->sheet_row);
    return -1;
}

static void touch_sheet_label(
    const Title *t, const BoatTitleSettings *s, int index, char *out, size_t size)
{
    if (t->sheet == SHEET_LEAVE) {
        snprintf(out, size, "%s", index == 0 ? "LEAVE" : "CANCEL");
        return;
    }
    if (t->sheet == SHEET_SAVE) {
        if (t->save.confirming) {
            snprintf(out, size, "%s", index == 0 ? "YES" : "NO");
            return;
        }
        int at = 0;
        if (t->save.available) {
            if (index == at++) {
                snprintf(out, size, "CONTINUE");
                return;
            }
        }
        if (index == at++) {
            snprintf(out, size, "NEW");
            return;
        }
        snprintf(out, size, "DELETE");
        return;
    }
    touch_option_text(t, s, t->sheet_panel, t->sheet_row, index, out, size);
}

static const char *touch_sheet_title(const Title *t, const BoatTitleSettings *s)
{
    if (t->sheet == SHEET_LEAVE)
        return "LEAVE?";
    if (t->sheet == SHEET_SAVE)
        return t->save.confirming
            ? (t->save.pending == BOAT_SAVE_DELETE_FILE ? "DELETE SAVE?" : "START OVER?")
            : "SAVE";
    const char *label = "CHOOSE";
    if (t->panel == PANEL_GRAPHICS)
        label = graphics_labels[t->sheet_row];
    else if (t->panel == PANEL_NORDIC)
        label = nordic[t->sheet_row].label;
    else if (t->panel == PANEL_SETTINGS)
        label = t->sheet_row == ROW_BOAT ? "BOAT" : "SOUNDTRACK";
    else if (t->sheet_row == ROW_SOLO_PLACE)
        label = "PLACE";
    else if (t->sheet_row == ROW_SOLO_CONTENT)
        label = "CONTENT";
    else if (t->sheet_row == ROW_SOLO_WATER)
        label = "WAVES";
    else if (t->sheet_row == ROW_PUBLIC_SERVER)
        label = "SERVER";
#if !defined(__EMSCRIPTEN__)
    else if (t->sheet_row == ROW_LAN)
        label = "LAN";
#endif
    else if (t->sheet_row == ROW_MODE)
        label = "MODE";
    else if (t->sheet_row == ROW_PLACE)
        label = "PLACE";
    else if (t->sheet_row == ROW_WATER)
        label = "WATER";
    (void)s;
    return label;
}

static void touch_apply_sheet(
    Title *t, BoatTitleSettings *s, int index, BoatTitleChoice *choice, bool *chosen)
{
    if (t->sheet == SHEET_LEAVE) {
        if (index == 0)
            *chosen = true;
        t->sheet = SHEET_NONE;
        return;
    }
    if (t->sheet == SHEET_SAVE) {
        if (t->save.confirming) {
            BoatSaveAction action = index == 0 ? boat_save_row_start(&t->save) : BOAT_SAVE_NOTHING;
            if (index != 0)
                boat_save_row_cancel(&t->save);
            t->sheet = SHEET_NONE;
            touch_finish_save(t, s, action, choice, chosen);
            return;
        }
        int at = 0;
        BoatSaveMode mode;
        if (t->save.available && index == at++) {
            mode = BOAT_SAVE_CONTINUE;
        } else if (index == at++) {
            mode = BOAT_SAVE_NEW;
        } else {
            mode = BOAT_SAVE_DELETE;
        }
        t->save.mode = mode;
        BoatSaveAction action = mode == BOAT_SAVE_DELETE ? boat_save_row_press(&t->save)
                                                         : boat_save_row_start(&t->save);
        if (t->save.confirming)
            return;
        t->sheet = SHEET_NONE;
        touch_finish_save(t, s, action, choice, chosen);
        return;
    }
    int panel = t->sheet_panel, row = t->sheet_row;
    t->sheet = SHEET_NONE;
    touch_option_apply(t, s, panel, row, index, choice, chosen);
}

static void touch_draw_sheet(
    const Title *t, const BoatTitleSettings *s, const TouchLayout *l, TouchHitRects *hits)
{
    BoatUiPalette p = boat_ui_palette();
    Color cover = p.shadow;
    cover.a = 255; // A chooser is a foreground surface, not a veil over another title.
    DrawRectangle(0, 0, t->width, t->height, cover);
    Rectangle back;
    touch_draw_header(t, l, touch_sheet_title(t, s), hits, &back);
    const char *note = NULL;
    char work_text[160];
    if (t->sheet == SHEET_SAVE) {
        note = work_hint(t, work_text, sizeof(work_text));
    } else if (t->sheet == SHEET_LEAVE) {
        note = "YOUR PROGRESS IS SAVED";
    }
    if (note)
        touch_draw_message(t, l, note);
    int count = touch_sheet_count(t, s);
    int current = touch_sheet_current(t, s);
    bool grid = count > 8;
    for (int i = 0; i < count; ++i) {
        Rectangle r = touch_row_bounds(t, l, i, count);
        char label[96];
        touch_sheet_label(t, s, i, label, sizeof(label));
        bool picked = i == current;
        DrawRectangleRec(r, picked ? p.selected : p.panel);
        DrawRectangleLinesEx(r, 1, picked ? p.accent : p.border);
        Color ink = picked ? p.selected_text : p.text;
        int available = (int)r.width - l->gap;
        Font font = t->ui;
        int scale = l->font;
        if (touch_text_width(font, label, scale) > available) {
            font = t->small;
            scale = l->small;
        }
        const char *shown = touch_fit(font, label, scale, available);
        int width = touch_text_width(font, shown, scale);
        int y = (int)r.y + (int)((r.height - 7 * scale) / 2);
        if (grid)
            touch_text(font, shown, (int)(r.x + (r.width - width) / 2), y, scale, ink);
        else
            touch_text(font, shown, (int)r.x + l->gap, y, scale, ink);
        touch_add(hits, t, r);
    }
}

static void touch_draw_credits(const Title *t, const TouchLayout *l, TouchHitRects *hits)
{
    BoatUiPalette p = boat_ui_palette();
    static const char *const lines[] = { "THANKS TO", "erik", "bjoto", "w", "", "", "FONTS",
        "Daniel Linssen", "m5x7 / m3x6", "", "", "MUSIC", "Fjords by Pip Malt", "CC BY", "", "",
        "MAP DATA", "OpenStreetMap contributors", "ODbL 1.0", "", "", "LIBRARIES", "raylib", "ENet",
        "libcurl", "", "", "A PROTEUS GAME" };
    DrawRectangle(0, 0, t->width, t->height, Fade(p.shadow, .62f));
    Rectangle back;
    touch_draw_header(t, l, "CREDITS", hits, &back);
    int top = l->margin + l->row + l->gap, bottom = t->height - l->margin;
    int line_height = 14 * l->small;
    int total = (int)(sizeof(lines) / sizeof(lines[0])) * line_height + 4 * line_height;
    int offset = (int)fmod((t->time - t->credits_started) * 10, (double)total);
    BeginScissorMode(0, top, t->width, bottom - top);
    for (int copy = 0; copy < 2; ++copy)
        for (int i = 0; i < (int)(sizeof(lines) / sizeof(lines[0])); ++i) {
            if (!lines[i][0])
                continue;
            int y = top + 3 * line_height + copy * total + i * line_height - offset;
            if (y + line_height < top || y > bottom)
                continue;
            bool heading = !strcmp(lines[i], "THANKS TO") || !strcmp(lines[i], "FONTS")
                || !strcmp(lines[i], "MUSIC") || !strcmp(lines[i], "MAP DATA")
                || !strcmp(lines[i], "LIBRARIES") || !strcmp(lines[i], "A PROTEUS GAME");
            int width = touch_text_width(t->ui, lines[i], l->font);
            touch_text(
                t->ui, lines[i], (t->width - width) / 2, y, l->font, heading ? p.selected : p.text);
        }
    EndScissorMode();
}

static void draw_touch_ui(const Title *t, const BoatTitleSettings *s, const char *status)
{
    TouchLayout l = touch_metrics(t);
    TouchHitRects hits = { 0 };
    touch_backdrop(t, &l);
    if (t->panel == PANEL_MAIN)
        touch_logo(t, &l);
    if (t->panel == PANEL_CREDITS)
        touch_draw_credits(t, &l, &hits);
    else if (t->panel == PANEL_MAIN)
        touch_draw_main(t, s, &l, &hits);
    else
        touch_draw_panel(t, s, &l, &hits);
    if (t->sheet != SHEET_NONE) {
        hits.count = 0;
        touch_draw_sheet(t, s, &l, &hits);
    }
    if (status) {
        BoatUiPalette p = boat_ui_palette();
        int width = touch_text_width(t->ui, status, l.font);
        const char *shown = touch_fit(t->ui, status, l.font, t->width - 2 * l.margin);
        width = touch_text_width(t->ui, shown, l.font);
        int x = (t->width - width) / 2, y = t->height / 2;
        DrawRectangle(x - l.row / 2, y - l.row / 2, width + l.row, l.row * 2, p.shadow);
        DrawRectangleLinesEx((Rectangle) { (float)(x - l.row / 2), (float)(y - l.row / 2),
                                 (float)(width + l.row), (float)(l.row * 2) },
            1, p.edge);
        touch_text(t->ui, shown, x, y, l.font, p.selected);
    } else if ((t->panel == PANEL_GRAPHICS || t->panel == PANEL_NORDIC) && t->sheet == SHEET_NONE) {
        int count = row_count(t) - 1;
        Rectangle last = touch_row_bounds(t, &l, count - 1, count);
        int y = t->height - l.margin - 2 * (8 * l.small + 2);
        if (y >= last.y + last.height + l.gap)
            touch_draw_message_at(t, &l,
                t->panel == PANEL_NORDIC ? nordic_hint(t->selected) : graphics_hint(s, t->selected),
                y);
    } else if (s->message[0] && t->sheet == SHEET_NONE) {
        if (t->panel == PANEL_MAIN) {
            Rectangle first = touch_main_bounds(t, &l, TOUCH_PLAY);
            int y = (int)first.y - 2 * (8 * l.small + 2) - l.gap;
            if (y < l.margin)
                y = t->height / 2; // Landscape has no room above the list; use a toast.
            touch_draw_message_at(t, &l, s->message, y);
        } else {
            touch_draw_message(t, &l, s->message);
        }
    }
    touch_publish(t, &hits);
}

// The touch navigation state machine. It mirrors the desktop actions but takes a direct row
// instead of keyboard turns: a tap opens a chooser, never cycles a value forward.
static void touch_back(Title *t, BoatTitleSettings *s, BoatTitleChoice *choice, bool *chosen)
{
    if (t->sheet != SHEET_NONE) {
        if (t->sheet == SHEET_SAVE)
            boat_save_row_cancel(&t->save);
        t->sheet = SHEET_NONE;
        return;
    }
    if (t->panel == PANEL_MAIN) {
        *choice = BOAT_TITLE_EXIT;
        *chosen = true;
        return;
    }
    if (t->panel == PANEL_NORDIC) {
        close_nordic(t, s);
    } else if (t->panel == PANEL_GRAPHICS) {
        close_graphics(t, s);
    } else if (t->panel == PANEL_SINGLE) {
        boat_save_row_cancel(&t->save);
        boat_title_save(s);
        t->panel = PANEL_MAIN;
    } else if (t->panel == PANEL_JOIN) {
        stop_search(t);
        t->panel = PANEL_MAIN;
    } else if (t->panel == PANEL_HOST) {
        boat_title_save(s);
        t->panel = PANEL_JOIN;
    } else if (t->panel == PANEL_SETTINGS) {
        boat_title_save(s);
        t->panel = PANEL_MAIN;
    } else if (t->panel == PANEL_CREDITS) {
        t->panel = PANEL_MAIN;
    }
}

static void touch_activate_main(
    Title *t, BoatTitleSettings *s, int row, BoatTitleChoice *choice, bool *chosen)
{
    s->message[0] = 0;
    if (row == TOUCH_PLAY) {
        if (s->location == BOAT_LOCATION_OUTER
            && s->outer_content == BOAT_TITLE_OUTER_WORKING_HARBOUR) {
            solo_refresh(t, s);
            BoatSaveAction action = boat_save_row_start(&t->save);
            if (t->save.confirming) {
                t->panel = PANEL_SINGLE;
                t->sheet = SHEET_SAVE;
                t->sheet_panel = PANEL_SINGLE;
                t->sheet_row = ROW_SOLO_SAVE;
                return;
            }
            touch_finish_save(t, s, action, choice, chosen);
            return;
        }
        *choice = BOAT_TITLE_SINGLE;
        *chosen = true;
    } else if (row == TOUCH_SETUP) {
        t->panel = PANEL_SINGLE;
        solo_refresh(t, s);
        t->selected = 0;
    } else if (row == TOUCH_ROOMS) {
        t->panel = PANEL_JOIN;
        t->selected = ROW_PUBLIC_SERVER;
        start_search(t);
    } else if (row == TOUCH_OPTIONS) {
        t->panel = PANEL_SETTINGS;
        t->selected = 0;
    } else if (row == TOUCH_CREDITS) {
        t->panel = PANEL_CREDITS;
        t->credits_started = t->time;
    } else if (row == TOUCH_LEAVE) {
        t->sheet = SHEET_LEAVE;
        t->sheet_panel = PANEL_MAIN;
        t->sheet_row = -1;
    }
}

static void touch_activate_panel(
    Title *t, BoatTitleSettings *s, TouchRow row, BoatTitleChoice *choice, bool *chosen)
{
    s->message[0] = 0;
    t->selected = row.index;
    if ((t->panel == PANEL_SINGLE && row.logical == ROW_SOLO_GRAPHICS)
        || (t->panel == PANEL_SETTINGS && row.logical == ROW_GRAPHICS)) {
        open_graphics(t);
        return;
    }
    if (t->panel == PANEL_GRAPHICS && row.logical == ROW_NORDIC) {
        if (!s->classic_water) {
            t->panel = PANEL_NORDIC;
            t->selected = 0;
        }
        return;
    }
    if (touch_opens_sheet(t->panel, row.logical)) {
        touch_open_sheet(t, s, row.logical);
        return;
    }
    if (t->panel == PANEL_SINGLE) {
        if (row.logical == ROW_SOLO_START) {
            if (t->solo_save) {
                BoatSaveAction action = boat_save_row_start(&t->save);
                if (t->save.confirming) {
                    t->sheet = SHEET_SAVE;
                    t->sheet_panel = PANEL_SINGLE;
                    t->sheet_row = ROW_SOLO_SAVE;
                    return;
                }
                touch_finish_save(t, s, action, choice, chosen);
            } else {
                *choice = BOAT_TITLE_SINGLE;
                *chosen = true;
            }
        }
    } else if (t->panel == PANEL_HOST) {
        if (row.logical == ROW_START) {
            *choice = BOAT_TITLE_HOST;
            *chosen = true;
        }
    } else if (t->panel == PANEL_JOIN) {
        if (row.logical == ROW_CONNECT) {
            *choice = BOAT_TITLE_JOIN;
            *chosen = true;
        } else if (row.logical == ROW_HOST_ROOM) {
            t->panel = PANEL_HOST;
            t->selected = 0;
        }
    }
}

static void touch_update(Title *t, BoatTitleSettings *s, const BoatAppInput *input,
    BoatTitleChoice *choice, bool *chosen)
{
    if (t->panel == PANEL_JOIN && !t->sheet)
        search(t);
    if (input->back) {
        touch_back(t, s, choice, chosen);
        return;
    }
    if (!input->pointer_pressed)
        return;
    BoatScreenLayout layout = boat_screen_layout(
        BOAT_RESOLUTION_LOW, t->width, t->height, GetScreenWidth(), GetScreenHeight());
    Vector2 point = { (input->pointer.x - layout.destination.x) / layout.scale,
        (input->pointer.y - layout.destination.y) / layout.scale };
    TouchLayout l = touch_metrics(t);
    if (t->sheet != SHEET_NONE) {
        Rectangle back = { l.margin, l.margin, l.row, l.row };
        if (CheckCollisionPointRec(point, back)) {
            if (t->sheet == SHEET_SAVE)
                boat_save_row_cancel(&t->save);
            t->sheet = SHEET_NONE;
            return;
        }
        int count = touch_sheet_count(t, s);
        for (int i = 0; i < count; ++i)
            if (CheckCollisionPointRec(point, touch_row_bounds(t, &l, i, count))) {
                touch_apply_sheet(t, s, i, choice, chosen);
                return;
            }
        return;
    }
    if (t->panel == PANEL_MAIN) {
        for (int row = 0; row < TOUCH_MAIN_ROWS; ++row)
            if (CheckCollisionPointRec(point, touch_main_bounds(t, &l, row))) {
                touch_activate_main(t, s, row, choice, chosen);
                return;
            }
        return;
    }
    Rectangle back = { l.margin, l.margin, l.row, l.row };
    if (CheckCollisionPointRec(point, back)) {
        touch_back(t, s, choice, chosen);
        return;
    }
    TouchRow rows[TOUCH_OPTION_MAX];
    int count = touch_panel_rows(t, rows, TOUCH_OPTION_MAX);
    bool sticky_last = count > 0 && touch_action_row(t->panel, rows[count - 1].logical);
    for (int i = 0; i < count; ++i)
        if (CheckCollisionPointRec(point, touch_panel_bounds(t, &l, i, count, sticky_last))) {
            touch_activate_panel(t, s, rows[i], choice, chosen);
            return;
        }
}

static void draw_ui(const Title *t, const BoatTitleSettings *s, const char *status)
{
    draw_logo(t);
    crosshair(t, 22, 32, (PROTEUS_WARM_MENU ? boat_ui_palette().border : rgb(118, 203, 211)));
    crosshair(t, 297, 32, (PROTEUS_WARM_MENU ? boat_ui_palette().border : rgb(118, 203, 211)));
    if (t->panel == PANEL_CREDITS)
        draw_credits(t);
    else
        draw_menu(t, s, status);
    if (t->panel != PANEL_CREDITS)
        draw_footer_text(t, t->small, PROTEUS_VERSION, 8);
}

// High resolution composes the full-size backdrop with the finer 640x400 UI overlay. The overlay
// was drawn premultiplied by boat_screen_begin_overlay, so blend it back the same way.
static void composite_high(const Title *t)
{
    Texture2D backdrop = IsTextureValid(t->backdrop_high) ? t->backdrop_high : t->backdrop;
    bool exact = backdrop.width == TITLE_FRAME_WIDTH && backdrop.height == TITLE_FRAME_HEIGHT;
    BeginTextureMode(t->frame);
    SetTextureFilter(backdrop, exact ? TEXTURE_FILTER_POINT : TEXTURE_FILTER_BILINEAR);
    DrawTexturePro(backdrop, (Rectangle) { 0, 0, (float)backdrop.width, (float)backdrop.height },
        (Rectangle) { 0, 0, TITLE_FRAME_WIDTH, TITLE_FRAME_HEIGHT }, (Vector2) { 0 }, 0, WHITE);
    BeginBlendMode(BLEND_ALPHA_PREMULTIPLY);
    SetTextureFilter(t->target.texture, TEXTURE_FILTER_POINT);
    DrawTexturePro(t->target.texture,
        (Rectangle) { 0, 0, (float)t->target.texture.width, -(float)t->target.texture.height },
        (Rectangle) { 0, 0, TITLE_FRAME_WIDTH, TITLE_FRAME_HEIGHT }, (Vector2) { 0 }, 0, WHITE);
    EndBlendMode();
    EndTextureMode();
}

static void draw_screen(const Title *t, const BoatTitleSettings *s, const char *status)
{
    if (t->touch) {
        BeginTextureMode(t->target);
        draw_touch_ui(t, s, status);
        EndTextureMode();
        return;
    }
    if (t->resolution != BOAT_RESOLUTION_LOW) {
        BeginTextureMode(t->target);
        boat_screen_begin_overlay();
        draw_ui(t, s, status);
        boat_screen_end_overlay();
        EndTextureMode();
        return;
    }
    BeginTextureMode(t->target);
    DrawTexturePro(t->backdrop,
        (Rectangle) { 0, 0, (float)t->backdrop.width, (float)t->backdrop.height },
        (Rectangle) { 0, 0, (float)px(t, WIDTH), (float)px(t, HEIGHT) }, (Vector2) { 0 }, 0, WHITE);
    draw_ui(t, s, status);
    EndTextureMode();
}

static int scale(void)
{
    int x = GetScreenWidth() / WIDTH, y = GetScreenHeight() / HEIGHT;
    return x < y ? (x < 1 ? 1 : x) : (y < 1 ? 1 : y);
}

static void present(Title *t)
{
    if (t->touch) {
        BoatScreenLayout layout = boat_screen_layout(
            BOAT_RESOLUTION_LOW, t->width, t->height, GetScreenWidth(), GetScreenHeight());
        BeginDrawing();
        ClearBackground(boat_ui_palette().shadow);
        SetTextureFilter(t->target.texture, TEXTURE_FILTER_POINT);
        DrawTexturePro(t->target.texture,
            (Rectangle) { 0, 0, (float)t->target.texture.width, -(float)t->target.texture.height },
            layout.destination, (Vector2) { 0 }, 0, WHITE);
        frame_pacer_wait(&t->pacer);
        EndDrawing();
        return;
    }
    BoatScreenLayout layout
        = boat_screen_layout(t->resolution, WIDTH, HEIGHT, GetScreenWidth(), GetScreenHeight());
    BeginDrawing();
    ClearBackground(boat_ui_palette().shadow);
    if (t->resolution != BOAT_RESOLUTION_LOW) {
        Texture2D backdrop = IsTextureValid(t->backdrop_high) ? t->backdrop_high : t->backdrop;
        bool exact = backdrop.width == (int)layout.destination.width
            && backdrop.height == (int)layout.destination.height;
        SetTextureFilter(backdrop, exact ? TEXTURE_FILTER_POINT : TEXTURE_FILTER_BILINEAR);
        DrawTexturePro(backdrop,
            (Rectangle) { 0, 0, (float)backdrop.width, (float)backdrop.height }, layout.destination,
            (Vector2) { 0 }, 0, WHITE);
        // The overlay is premultiplied and keeps its native pixels, so text stays crisp when the
        // backdrop is scaled to a window other than 1280x800.
        BeginBlendMode(BLEND_ALPHA_PREMULTIPLY);
        SetTextureFilter(t->target.texture, TEXTURE_FILTER_POINT);
        DrawTexturePro(t->target.texture,
            (Rectangle) { 0, 0, (float)t->target.texture.width, -(float)t->target.texture.height },
            layout.destination, (Vector2) { 0 }, 0, WHITE);
        EndBlendMode();
    } else {
        SetTextureFilter(t->target.texture, TEXTURE_FILTER_POINT);
        DrawTexturePro(t->target.texture,
            (Rectangle) { 0, 0, (float)t->target.texture.width, -(float)t->target.texture.height },
            layout.destination, (Vector2) { 0 }, 0, WHITE);
    }
    frame_pacer_wait(&t->pacer);
    EndDrawing();
}

static Font load_title_font(const char *asset)
{
    char path[4096];
    if (!boat_asset_path(path, sizeof(path), asset))
        return (Font) { 0 };
    Font font = LoadFont(path);
    // LoadFont falls back to raylib's default when a required bitmap asset is missing.
    if (font.texture.id == GetFontDefault().texture.id)
        return (Font) { 0 };
    if (IsTextureValid(font.texture))
        SetTextureFilter(font.texture, TEXTURE_FILTER_POINT);
    return font;
}

static void grade_river(Image *image, bool windows)
{
    ImageFormat(image, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
#if !PROTEUS_WARM_MENU
    Color *pixels = image->data;
    for (int y = 0; y < image->height; ++y)
        for (int x = 0; x < image->width; ++x) {
            Color *p = &pixels[y * image->width + x];
            bool water = y >= 87;
            p->r = (unsigned char)(p->r * (water ? .43f : .22f));
            p->g = (unsigned char)(p->g * (water ? .73f : .37f));
            p->b = (unsigned char)(p->b * (water ? .91f : .58f));
        }
    // A few occupied windows in this fixed 320x200 river composition, not a star field.
    static const Vector2 windows_at[] = { { 1, 76 }, { 4, 79 }, { 8, 76 }, { 13, 82 }, { 17, 79 },
        { 21, 76 }, { 28, 81 }, { 31, 78 }, { 35, 82 }, { 229, 82 }, { 238, 81 }, { 244, 80 },
        { 248, 83 }, { 255, 81 }, { 263, 82 }, { 271, 80 }, { 278, 83 }, { 285, 81 }, { 292, 80 },
        { 299, 82 }, { 306, 79 }, { 313, 82 } };
    if (windows && image->width == WIDTH && image->height == HEIGHT)
        for (unsigned i = 0; i < sizeof(windows_at) / sizeof(windows_at[0]); ++i)
            pixels[(int)windows_at[i].y * WIDTH + (int)windows_at[i].x]
                = i % 3 ? rgb(205, 181, 119) : rgb(140, 165, 154);
#else
    (void)windows;
#endif
}

static bool open_title(Title *t, BoatResolution resolution, bool touch, bool capture)
{
    char path[4096];
    *t = (Title) { 0 };
    t->touch = touch;
    t->width = WIDTH;
    t->height = HEIGHT;
    if (!boat_asset_path(path, sizeof(path), "title/river-backdrop.png"))
        return false;
    // Grade the captured river once at load, preserving its exact geometry and pixel grid.
    // This is a title palette, not a gameplay time-of-day or world-lighting model.
    Image image = LoadImage(path);
    if (!IsImageValid(image))
        return false;
    grade_river(&image, true);
    t->backdrop = LoadTextureFromImage(image);
    UnloadImage(image);
    if (boat_asset_path(path, sizeof(path), "title/river-backdrop-high.png")) {
        Image high = LoadImage(path);
        if (IsImageValid(high)) {
            grade_river(&high, false);
            t->backdrop_high = LoadTextureFromImage(high);
            UnloadImage(high);
        }
    }
    if (touch ? !title_allocate_touch(t, capture) : !title_allocate(t, resolution))
        return false;
    if (!boat_asset_path(path, sizeof(path), "title/wake-velocity.png"))
        return false;
    Image wordmark = LoadImage(path);
    if (!IsImageValid(wordmark))
        return false;
#if PROTEUS_WARM_MENU
    // Keep the authored silhouette, stems and spacing with one sunny yellow ink
    // inside a strong navy edge and offset shadow.
    ImageColorReplace(&wordmark, rgb(174, 245, 238), rgb(19, 40, 62));
    ImageColorReplace(&wordmark, rgb(231, 128, 105), rgb(19, 40, 62));
    ImageColorReplace(&wordmark, rgb(12, 45, 72), boat_ui_palette().selected);
#endif
    t->wordmark = LoadTextureFromImage(wordmark);
    UnloadImage(wordmark);
    t->ui = load_title_font("fonts/m5x7.fnt");
    t->small = load_title_font("fonts/m3x6.fnt");
    if (!IsTextureValid(t->backdrop) || !IsTextureValid(t->wordmark)
        || !IsRenderTextureValid(t->target) || !IsFontValid(t->ui) || !IsTextureValid(t->ui.texture)
        || !IsFontValid(t->small) || !IsTextureValid(t->small.texture)) {
        fprintf(stderr, "Cannot load the title screen (%s).\n", path);
        return false;
    }
    SetTextureFilter(t->backdrop, TEXTURE_FILTER_POINT);
    if (IsTextureValid(t->backdrop_high))
        SetTextureFilter(t->backdrop_high, TEXTURE_FILTER_POINT);
    SetTextureFilter(t->wordmark, TEXTURE_FILTER_POINT);
    SetTextureFilter(t->target.texture, TEXTURE_FILTER_POINT);
    return true;
}

static void close_title(Title *t)
{
    stop_search(t);
    if (t->ui.glyphs)
        UnloadFont(t->ui);
    if (t->small.glyphs)
        UnloadFont(t->small);
    unload_title_targets(t);
    if (IsTextureValid(t->backdrop))
        UnloadTexture(t->backdrop);
    if (IsTextureValid(t->backdrop_high))
        UnloadTexture(t->backdrop_high);
    if (IsTextureValid(t->wordmark))
        UnloadTexture(t->wordmark);
}

static void begin_edit(Title *t, char *field)
{
    t->editing = field;
    snprintf(t->before, sizeof(t->before), "%s", field);
}

// Printable ASCII only: names travel as protocol bytes and addresses as host names.
static void edit(Title *t, size_t capacity, bool spaces)
{
    size_t length = strlen(t->editing);
    int character;
    while ((character = GetCharPressed()) != 0)
        if (character > 32 - spaces && character < 127 && length + 1 < capacity) {
            t->editing[length++] = (char)character;
            t->editing[length] = 0;
        }
    if (length && (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)))
        t->editing[--length] = 0;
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

BoatTitleChoice boat_title_run(BoatTitleSettings *s)
{
    Title t;
    if (!open_title(&t, s->resolution, s->touch || wake_touch_pointer(), false)) {
        close_title(&t);
        return BOAT_TITLE_EXIT;
    }
    SetWindowTitle("Wake Velocity");
    frame_pacer_init_window(&t.pacer);
    BoatTitleChoice choice = BOAT_TITLE_EXIT;
    bool chosen = false;
    bool settled = false;
    while (!chosen && !WindowShouldClose()) {
        t.time += GetFrameTime();
        if (t.touch) {
            int viewport_width, viewport_height;
            bool page = wake_app_viewport(&viewport_width, &viewport_height);
            if (!page) {
                viewport_width = GetScreenWidth() / 3;
                viewport_height = GetScreenHeight() / 3;
            }
            if ((page || (viewport_width >= WIDTH && viewport_height >= HEIGHT))
                && (viewport_width != t.width || viewport_height != t.height))
                title_allocate_touch(&t, false); // Rotation or a resized window changed the frame.
        }
        if (!settled) {
            // The key or click that ended a session still reads as pressed in this frame.
            draw_screen(&t, s, NULL);
            present(&t);
            settled = true;
            continue;
        }
        BoatAppInput in = boat_app_input_sample();
        boat_app_input_poll_touch(&in);
        if (t.touch) {
            touch_update(&t, s, &in, &choice, &chosen);
        } else {
            Vector2 pointer = in.pointer;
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
                while (GetCharPressed() != 0) { } // Letters typed outside a field are not kept.
                step = (int)in.down - (int)in.up;
                activate = in.activate;
                int k = scale();
                Vector2 mouse = pointer;
                Vector2 point = { (mouse.x - (GetScreenWidth() - WIDTH * k) / 2) / k,
                    (mouse.y - (GetScreenHeight() - HEIGHT * k) / 2) / k };
                Vector2 moved = in.pointer_delta;
                for (int i = 0; i < row_count(&t); ++i)
                    if (CheckCollisionPointRec(point, row_bounds(&t, i))) {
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
            // A resolution change reallocates the title target immediately; if it fails, keep the
            // previous one and the setting that matches it.
            if (s->resolution != t.resolution && !title_set_resolution(&t, s->resolution))
                s->resolution = t.resolution;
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
        }
        char status[128];
        snprintf(status, sizeof(status), "CONNECTING TO %s ...", s->address);
        if (choice == BOAT_TITLE_HOST)
            snprintf(status, sizeof(status), "STARTING THE ROOM ...");
        draw_screen(&t, s, choice == BOAT_TITLE_JOIN || choice == BOAT_TITLE_HOST ? status : NULL);
        present(&t);
    }
    close_title(&t);
    return choice;
}

bool boat_title_screenshot_panel(
    const BoatTitleSettings *settings, double time, const char *path, const BoatTitleCapture *cap)
{
    Title t;
    bool ok = false;
    if (open_title(&t, settings->resolution, settings->touch, true)) {
        t.time = time;
        if (cap->nordic)
            t.panel = PANEL_NORDIC;
        else if (cap->graphics)
            open_graphics(&t);
        else if (cap->solo || cap->ask) {
            t.panel = PANEL_SINGLE;
            solo_refresh(&t, settings);
            t.selected = solo_index(&t, t.solo_save ? ROW_SOLO_SAVE : ROW_SOLO_START);
            for (int i = 0; i < 3 && t.solo_save && (int)t.save.mode != cap->save_mode; ++i)
                boat_save_row_turn(&t.save, 1);
            if (cap->ask && t.save.mode == BOAT_SAVE_DELETE)
                boat_save_row_press(&t.save);
            else if (cap->ask)
                boat_save_row_start(&t.save);
            if (t.touch && t.save.confirming) {
                t.sheet = SHEET_SAVE;
                t.sheet_panel = PANEL_SINGLE;
                t.sheet_row = ROW_SOLO_SAVE;
            }
        }
        draw_screen(&t, settings, NULL);
        if (!t.touch && t.resolution != BOAT_RESOLUTION_LOW)
            composite_high(&t);
        RenderTexture2D shown
            = !t.touch && t.resolution != BOAT_RESOLUTION_LOW ? t.frame : t.target;
        Image image = LoadImageFromTexture(shown.texture);
        ImageFlipVertical(&image);
        ok = ExportImage(image, path);
        UnloadImage(image);
    }
    close_title(&t);
    return ok;
}

bool boat_title_screenshot(const BoatTitleSettings *settings, double time, const char *path)
{
    Title t;
    bool ok = false;
    if (open_title(&t, settings->resolution, settings->touch, true)) {
        t.time = time;
        draw_screen(&t, settings, NULL);
        if (!t.touch && t.resolution != BOAT_RESOLUTION_LOW)
            composite_high(&t);
        RenderTexture2D shown
            = !t.touch && t.resolution != BOAT_RESOLUTION_LOW ? t.frame : t.target;
        Image image = LoadImageFromTexture(shown.texture);
        ImageFlipVertical(&image);
        ok = ExportImage(image, path);
        UnloadImage(image);
    }
    close_title(&t);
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
#if defined(__EMSCRIPTEN__)
    snprintf(s->address, sizeof(s->address), "ws://127.0.0.1:24682");
#else
    snprintf(s->address, sizeof(s->address), "127.0.0.1:%d", BOAT_NET_PORT);
#endif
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
    char path[4096];
    if (!settings_path(path, sizeof(path)))
        return;
    MakeDirectory(GetDirectoryPath(path));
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
