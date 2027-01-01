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
#include "wake_velocity/wake_language.h"
#include "wake_velocity/wake_sdl_host.h"
#include "wake_velocity/wake_title_view.h"
#include "wake_velocity/wake_touch_controls.h"
#include "wake_velocity/wake_velocity_app.h"
#include "wake_velocity/wake_velocity_input.h"
#include "wake_velocity/wake_velocity_servers.h"
#include "wake_velocity/wake_world_job.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum { WIDTH = 320, HEIGHT = 200, ROW_HEIGHT = 16, HIGH_UI_SCALE = 2 };
#define TITLE_FRAME_WIDTH (WIDTH * BOAT_SCREEN_HIGH_SCALE)
#define TITLE_FRAME_HEIGHT (HEIGHT * BOAT_SCREEN_HIGH_SCALE)

typedef enum {
    ROW_SET_SAIL,
    ROW_WORLDS,
    ROW_MULTI,
    ROW_SETTINGS,
    ROW_CREDITS,
    ROW_EXIT,
    MAIN_ROWS
} MainRow;
typedef enum {
    ROW_PUBLIC_SERVER,
#ifndef WAKE_JOIN_ONLY
    ROW_HOST_ROOM,
    ROW_LAN,
#endif
    ROW_JOIN_NAME,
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
    ROW_MUSIC,
    ROW_MOUSE,
    ROW_LANGUAGE,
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
    ROW_WORLDS_HALVFEM,
    ROW_WORLDS_YOUR,
    ROW_WORLDS_OTHER,
    ROW_WORLDS_BACK,
    WORLDS_ROWS
} WorldsRow;
typedef enum { ROW_HALVFEM_SAIL, ROW_HALVFEM_RESET, ROW_HALVFEM_BACK, HALVFEM_ROWS } HalvfemRow;
typedef enum {
    ROW_YOUR_WORLD,
    ROW_YOUR_SAIL,
    ROW_YOUR_RENAME,
    ROW_YOUR_DELETE,
    ROW_YOUR_NEW,
    ROW_YOUR_BACK,
    YOUR_WORLDS_ROWS
} YourWorldsRow;
typedef enum {
    ROW_OTHER_PLACE,
    ROW_OTHER_CONTENT,
    ROW_OTHER_SAVE,
    ROW_OTHER_WATER,
    ROW_OTHER_BOAT,
    ROW_OTHER_START,
    ROW_OTHER_BACK,
    OTHER_ROWS
} OtherRow;
typedef enum {
    ROW_MAKE_NAME,
    ROW_MAKE_SEED,
    ROW_MAKE_MOUNTAINS,
    ROW_MAKE_VILLAGES,
    ROW_MAKE_START,
    ROW_MAKE_BACK,
    MAKE_ROWS
} MakeRow;
typedef enum {
    PANEL_MAIN,
    PANEL_WORLDS,
    PANEL_HALVFEM,
    PANEL_YOUR_WORLDS,
    PANEL_OTHER,
    PANEL_JOIN,
    PANEL_HOST,
    PANEL_SETTINGS,
    PANEL_GRAPHICS,
    PANEL_NORDIC,
    PANEL_CREDITS,
    PANEL_MAKE
} Panel;

// A touch chooser floats above its panel: a value list, a save question, the question that
// deletes a made world, the HALVFEM reset question, or the leave question.
typedef enum {
    SHEET_NONE,
    SHEET_OPTIONS,
    SHEET_SAVE,
    SHEET_DELETE,
    SHEET_RESET_HALVFEM,
    SHEET_LEAVE
} TouchSheet;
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
enum { SEEDS = 999999 }; // As many as the title rolls or takes.
enum { TOUCH_PLACES = 7 }; // On one page of a PLACE sheet that is too long, before MORE.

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
    bool touch; // Coarse pointer: the adaptive full-viewport touch menu replaces the composition.
    int width, height; // Logical frame: 320x200 on desktop, the page viewport on touch.
    TouchSheet sheet; // A touch chooser over the panel; SHEET_NONE otherwise.
    int sheet_panel, sheet_row; // What the open sheet belongs to.
    int sheet_page; // Of a long PLACE sheet.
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
    unsigned tagline; // Index into taglines[]; 0 for deterministic captures/tests.
    bool worlds_halvfem; // HALVFEM (lofoten) is offered.
    bool halvfem_has_save; // HALVFEM has saved favours or chart data.
    bool worlds_has_mine; // At least one offered world other than lofoten.
    bool worlds_can_manage; // Currently shown YOUR WORLDS entry is player-made.
    unsigned worlds_pick; // Index into s->worlds->worlds[] for YOUR WORLDS.
    unsigned other_location; // Built-in place (0..BOAT_LOCATION_COUNT) in OTHER WATERS.
    bool other_dirty; // Whether PLACE was changed in OTHER WATERS.
    bool solo_content; // The outer content row is visible in OTHER WATERS.
    bool solo_save; // WORKING HARBOUR: the SAVE row replaces the WATER row.
    bool asking, yes; // Delete it? Starts at NO.
    char world_name[BOAT_MADE_NAME]; // Being typed.
    BoatTitleSave slot; // The working-harbour save slot as last scanned.
    BoatSaveRow save; // The SAVE row's mode and open question.
    int confirm_row; // The row that was selected when the question opened.
    // NEW WORLD: the page's choices, and then the world being made. FILM is open for as long as the
    // making is on the screen, and JOB until its world is kept.
    uint32_t seed;
    char seed_text[10]; // SEED as shown and typed.
    char make_name[BOAT_MADE_NAME];
    bool named; // By the player: another seed does not change it.
    int mountains, villages; // StyleMountains and StyleVillages.
    WakeWorldJob *job;
    WakeFilm *film;
    bool stopping, kept;
    FramePacer pacer;
} Title;

static void draw_touch_ui_canvas(
    BoatUiCanvas *canvas, const Title *t, const BoatTitleSettings *s, const char *status);
static void open_make(Title *t, const BoatTitleSettings *s);
static void roll_seed(Title *t, const BoatTitleSettings *s);
static bool start_make(Title *t, BoatTitleSettings *s);
static void end_making(Title *t);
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
    t->ui_scale = t->touch ? 1 : title_ui_scale(resolution);
}

// The touch title fills the window and always composes at one logical pixel.
static void title_size_touch(Title *t)
{
    wake_touch_frame(t->window->width, t->window->height, &t->width, &t->height);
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

static void draw_text_shadow_c(BoatUiCanvas *canvas, bool small, const char *text, int x, int y,
    BoatColor ink, BoatColor shadow)
{
    draw_text_c(canvas, small, text, x + 1, y + 1, shadow);
    draw_text_c(canvas, small, text, x, y, ink);
}

static void draw_pennant(
    BoatUiCanvas *canvas, int x, int cy, BoatColor flag, BoatColor pole, BoatColor shadow)
{
    boat_ui_canvas_draw_line_i(canvas, x + 1, cy - 2, x + 1, cy + 4, shadow);
    for (int col = 0; col < 5; ++col) {
        int half = (5 - col) / 2;
        boat_ui_canvas_draw_line_i(
            canvas, x + 2 + col, cy - half + 1, x + 2 + col, cy + half + 1, shadow);
    }
    boat_ui_canvas_draw_line_i(canvas, x, cy - 3, x, cy + 3, pole);
    for (int col = 0; col < 5; ++col) {
        int half = (5 - col) / 2;
        boat_ui_canvas_draw_line_i(canvas, x + 1 + col, cy - half, x + 1 + col, cy + half, flag);
    }
}

static const char *const taglines[] = {
    "HALF PAST FOUR SOMEWHERE",
    "MIND THE COD",
    "ELEVEN DOORS LONG",
    "SEVEN BOWLS OF SOUP",
    "NO WORMS NEEDED",
};
enum { TAGLINE_COUNT = (int)(sizeof(taglines) / sizeof(taglines[0])) };

typedef struct {
    int width;
    int height;
    const char *const *rows;
} LogoGlyph;

static bool logo_glyph_hit(const LogoGlyph *g, int x, int y)
{
    return x >= 0 && x < g->width && y >= 0 && y < g->height && g->rows[y][x] == '#';
}

static bool logo_glyph_outline(const LogoGlyph *g, int x, int y)
{
    if (logo_glyph_hit(g, x, y))
        return false;
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx)
            if ((dx || dy) && logo_glyph_hit(g, x + dx, y + dy))
                return true;
    return false;
}

static void logo_pixel(BoatUiCanvas *canvas, int x, int y, int scale, BoatColor color)
{
    boat_ui_canvas_fill_rect_i(canvas, x, y, scale, scale, color);
}

static void draw_logo_word(BoatUiCanvas *canvas, int origin_x, int origin_y, int scale,
    const LogoGlyph *glyphs, const int *jaunt, int count, int gap, int phase_offset, double time)
{
    static const BoatColor shadow = { 14, 30, 48, 220 };
    static const BoatColor outline = { 20, 42, 64, 255 };
    static const BoatColor hi = { 255, 250, 224, 255 };
    static const BoatColor mid = { 255, 218, 86, 255 };
    static const BoatColor low = { 235, 168, 48, 255 };

    int xs[12];
    int ys[12];
    int cursor = origin_x;
    for (int i = 0; i < count; ++i) {
        int wave = (int)lround(sin(time * 1.4 + (double)(i + phase_offset) * 0.7) * 0.65 * scale);
        xs[i] = cursor * scale;
        ys[i] = (origin_y + jaunt[i]) * scale + wave;
        cursor += glyphs[i].width + gap;
    }

    // Pass 1: 1-logical-px offset drop shadow behind the silhouette.
    for (int i = 0; i < count; ++i) {
        const LogoGlyph *g = &glyphs[i];
        for (int y = -1; y <= g->height; ++y)
            for (int x = -1; x <= g->width; ++x)
                if (logo_glyph_hit(g, x, y) || logo_glyph_outline(g, x, y))
                    logo_pixel(
                        canvas, xs[i] + (x + 1) * scale, ys[i] + (y + 1) * scale, scale, shadow);
    }

    // Pass 2: crisp 1-logical-px harbour-navy outline.
    for (int i = 0; i < count; ++i) {
        const LogoGlyph *g = &glyphs[i];
        for (int y = -1; y <= g->height; ++y)
            for (int x = -1; x <= g->width; ++x)
                if (logo_glyph_outline(g, x, y))
                    logo_pixel(canvas, xs[i] + x * scale, ys[i] + y * scale, scale, outline);
    }

    // Pass 3: warm sunlit three-band interior fill.
    for (int i = 0; i < count; ++i) {
        const LogoGlyph *g = &glyphs[i];
        for (int y = 0; y < g->height; ++y) {
            BoatColor ink = y < 2 ? hi : (y >= g->height - 2 ? low : mid);
            for (int x = 0; x < g->width; ++x)
                if (logo_glyph_hit(g, x, y))
                    logo_pixel(canvas, xs[i] + x * scale, ys[i] + y * scale, scale, ink);
        }
    }
}

static void draw_logo_bunting(
    BoatUiCanvas *canvas, int x0, int x1, int top_y, int scale, double time)
{
    static const BoatColor mast_dark = { 28, 38, 52, 230 };
    static const BoatColor mast_wood = { 124, 88, 56, 255 };
    static const BoatColor mast_cap = { 250, 244, 220, 255 };
    static const BoatColor rope = { 34, 48, 66, 235 };
    static const BoatColor flag_shadow = { 20, 42, 64, 155 };
    static const BoatColor palette[4] = {
        { 216, 68, 58, 255 }, // Nordic red
        { 250, 244, 220, 255 }, // Cream
        { 72, 142, 198, 255 }, // Harbour blue
        { 242, 194, 72, 255 }, // Ochre
    };

    // Two tiny weathered wooden mast tips anchoring the bunting line.
    int masts[2] = { x0, x1 };
    for (int m = 0; m < 2; ++m) {
        int mx = masts[m];
        for (int dy = 0; dy < 7; ++dy) {
            logo_pixel(canvas, (mx + 1) * scale, (top_y + dy) * scale, scale, mast_dark);
            logo_pixel(
                canvas, mx * scale, (top_y + dy) * scale, scale, dy == 0 ? mast_cap : mast_wood);
        }
    }

    int span = x1 - x0;
    if (span <= 2)
        return;

    // Hang 6 miniature triangular pennants along the catenary rope.
    enum { PENNANTS = 6 };
    for (int i = 0; i < PENNANTS; ++i) {
        float u = (0.11f + 0.78f * ((float)i / (float)(PENNANTS - 1)));
        int px_l = x0 + (int)lroundf(u * (float)span);
        int sag = (int)lroundf(3.2f * 4.0f * u * (1.0f - u));
        int py_l = top_y + 1 + sag;
        int flutter = (int)lround(sin(time * 2.6 + (double)i * 1.15) * 1.05);
        BoatColor ink = palette[i % 4];

        // Tapered triangle: widths 5, 3, 2, 1 with gentle breeze flutter on lower rows.
        static const int row_left[4] = { -2, -1, -1, 0 };
        static const int row_right[4] = { 2, 1, 0, 0 };
        for (int r = 0; r < 4; ++r) {
            int shift = r >= 2 ? flutter : (r == 1 && flutter != 0 ? (flutter > 0 ? 1 : 0) : 0);
            for (int dx = row_left[r]; dx <= row_right[r]; ++dx)
                logo_pixel(canvas, (px_l + dx + shift + 1) * scale, (py_l + 1 + r + 1) * scale,
                    scale, flag_shadow);
        }
        for (int r = 0; r < 4; ++r) {
            int shift = r >= 2 ? flutter : (r == 1 && flutter != 0 ? (flutter > 0 ? 1 : 0) : 0);
            for (int dx = row_left[r]; dx <= row_right[r]; ++dx)
                logo_pixel(canvas, (px_l + dx + shift) * scale, (py_l + 1 + r) * scale, scale, ink);
        }
    }

    // Delicate dark-rope catenary curve across the top of the pennants.
    for (int x = x0; x <= x1; ++x) {
        float u = (float)(x - x0) / (float)span;
        int sag = (int)lroundf(3.2f * 4.0f * u * (1.0f - u));
        logo_pixel(canvas, x * scale, (top_y + 1 + sag) * scale, scale, rope);
    }
}

static void draw_logo_wake(BoatUiCanvas *canvas, int x0, int x1, int base_y, int scale, double time)
{
    static const BoatColor shadow = { 14, 30, 48, 155 };
    static const BoatColor aqua = { 168, 224, 236, 185 };
    static const BoatColor foam = { 248, 252, 255, 235 };

    int span = x1 - x0;
    if (span <= 4)
        return;

    for (int x = x0; x <= x1; ++x) {
        float u = (float)(x - x0) / (float)span;
        float ripple = sinf((float)(x - x0) * 0.24f - (float)time * 1.9f);
        // Subtle upward curl at the two ends of the wake stroke.
        float curl = (u < 0.08f || u > 0.92f) ? -1.0f : 0.0f;
        int dy = (int)lroundf(ripple * 0.7f + curl);
        int wy = base_y + dy;
        logo_pixel(canvas, x * scale, (wy + 1) * scale, scale, shadow);
        logo_pixel(canvas, x * scale, wy * scale, scale, (x - x0) % 5 == 0 ? aqua : foam);
    }

    // Two tiny trailing foam flecks at the outer tips.
    logo_pixel(canvas, (x0 - 3) * scale, base_y * scale, scale, aqua);
    logo_pixel(canvas, (x1 + 3) * scale, base_y * scale, scale, aqua);
}

// Hand-crafted chunky HALVFEM pixel wordmark with animated bunting and wake flourish.
static void draw_logo(BoatUiCanvas *canvas, const Title *t)
{
    static const char *const wake_w[12] = {
        ".##........##.",
        "###........###",
        "###........###",
        ".###..##..###.",
        ".###..##..###.",
        ".###.####.###.",
        ".###.####.###.",
        "..##########..",
        "..####..####..",
        "..####..####..",
        "...###..###...",
        "...##....##...",
    };
    static const char *const wake_a[12] = {
        "....###....",
        "...#####...",
        "..#######..",
        "..###.###..",
        ".###...###.",
        ".###...###.",
        ".###...###.",
        ".#########.",
        "###########",
        "###.....###",
        "###.....###",
        ".##.....##.",
    };
    static const char *const wake_k[12] = {
        ".##....##.",
        "###...###.",
        "###..###..",
        "###.###...",
        "######....",
        "#####.....",
        "######....",
        "###.###...",
        "###..###..",
        "###...###.",
        "###...###.",
        ".##....##.",
    };
    static const char *const wake_e[12] = {
        ".#######.",
        "#########",
        "###......",
        "###......",
        "###......",
        "#######..",
        "#######..",
        "###......",
        "###......",
        "###......",
        "#########",
        ".#######.",
    };
    static const LogoGlyph wake_glyphs[4] = {
        { 14, 12, wake_w },
        { 11, 12, wake_a },
        { 10, 12, wake_k },
        { 9, 12, wake_e },
    };
    static const int wake_jaunt[4] = { 0, -1, 1, 0 };

    static const char *const vel_v[9] = {
        "##....##",
        "##....##",
        "##....##",
        ".##..##.",
        ".##..##.",
        "..####..",
        "..####..",
        "...##...",
        "...##...",
    };
    static const char *const vel_e[9] = {
        ".####.",
        "######",
        "##....",
        "#####.",
        "#####.",
        "##....",
        "##....",
        "######",
        ".####.",
    };
    static const char *const vel_l[9] = {
        "##....",
        "##....",
        "##....",
        "##....",
        "##....",
        "##....",
        "##....",
        "######",
        ".####.",
    };
    static const char *const vel_o[9] = {
        "..###..",
        ".#####.",
        "##...##",
        "##...##",
        "##...##",
        "##...##",
        "##...##",
        ".#####.",
        "..###..",
    };
    static const char *const vel_c[9] = {
        "..####.",
        ".######",
        "##...##",
        "##.....",
        "##.....",
        "##.....",
        "##...##",
        ".######",
        "..####.",
    };
    static const char *const vel_i[9] = {
        "##",
        "##",
        "##",
        "##",
        "##",
        "##",
        "##",
        "##",
        "##",
    };
    static const char *const vel_t[9] = {
        ".####.",
        "######",
        "..##..",
        "..##..",
        "..##..",
        "..##..",
        "..##..",
        "..##..",
        "..##..",
    };
    static const char *const vel_y[9] = {
        "##....##",
        "##....##",
        ".##..##.",
        "..####..",
        "..####..",
        "...##...",
        "...##...",
        "...##...",
        "...##...",
    };
    static const LogoGlyph vel_glyphs[8] = {
        { 8, 9, vel_v },
        { 6, 9, vel_e },
        { 6, 9, vel_l },
        { 7, 9, vel_o },
        { 7, 9, vel_c },
        { 2, 9, vel_i },
        { 6, 9, vel_t },
        { 8, 9, vel_y },
    };
    static const int vel_jaunt[8] = { 0, 1, 0, -1, 0, 1, 0, -1 };

    const int scale = t->ui_scale;
    const int wake_gap = 4;
    const int vel_gap = 3;
    const int wake_w_total = 14 + 11 + 10 + 9 + 3 * wake_gap; // 56
    const int vel_w_total = 8 + 6 + 6 + 7 + 7 + 2 + 6 + 8 + 7 * vel_gap; // 71

    const int lockup_x = 18;
    const int origin_y = t->panel == PANEL_MAIN ? 7 : 4;
    const int wake_x = lockup_x + (vel_w_total - wake_w_total) / 2;
    const int wake_top = origin_y + 10;
    const int vel_top = wake_top + 17;

    draw_logo_bunting(canvas, lockup_x - 2, lockup_x + vel_w_total + 1, origin_y, scale, t->time);
    draw_logo_word(
        canvas, wake_x, wake_top, scale, wake_glyphs, wake_jaunt, 4, wake_gap, 0, t->time);
    draw_logo_word(canvas, lockup_x, vel_top, scale, vel_glyphs, vel_jaunt, 8, vel_gap, 4, t->time);
    draw_logo_wake(canvas, lockup_x + 2, lockup_x + vel_w_total - 2, vel_top + 12, scale, t->time);

    if (t->panel == PANEL_MAIN) {
        BoatUiThemePalette p = boat_ui_theme_palette();
        const char *line = taglines[t->tagline % TAGLINE_COUNT];
        int tw = text_width_c(canvas, true, line);
        int lockup_w_px = px(t, vel_w_total);
        int tx = tw < lockup_w_px ? px(t, lockup_x) + (lockup_w_px - tw) / 2 : px(t, lockup_x);
        draw_text_shadow_c(canvas, true, line, tx, px(t, vel_top + 17), rgb(250, 244, 224),
            fade_c(p.shadow, 0.94f));
    }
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

static bool title_data_dir(const BoatTitleSettings *s, char *dir, size_t size)
{
    if (s->data_dir) {
        int n = snprintf(dir, size, "%s", s->data_dir);
        return n > 0 && (size_t)n < size;
    }
    return boat_replay_data_directory(dir, size);
}

// The folder of the made worlds, beside the saves.
static bool made_folder(const BoatTitleSettings *s, char *folder, size_t size)
{
    char data[1024];
    return title_data_dir(s, data, sizeof(data)) && boat_made_worlds_folder(data, folder, size);
}

static bool halvfem_has_save(const BoatTitleSettings *s)
{
    char data[1024], path[1100], bak[1120];
    if (!title_data_dir(s, data, sizeof(data)))
        return false;
    static const char *const exts[] = { BOAT_MADE_FAVOURS, BOAT_MADE_CHART };
    for (size_t i = 0; i < sizeof(exts) / sizeof(exts[0]); ++i) {
        if (!boat_world_file(data, "lofoten", false, exts[i], path, sizeof(path)))
            continue;
        if (boat_file_exists(path))
            return true;
        int n = snprintf(bak, sizeof(bak), "%s.bak", path);
        if (n > 0 && (size_t)n < sizeof(bak) && boat_file_exists(bak))
            return true;
    }
    return false;
}

static bool halvfem_reset_save(const BoatTitleSettings *s)
{
    char data[1024], path[1100];
    if (!title_data_dir(s, data, sizeof(data)))
        return false;
    static const char *const exts[] = { BOAT_MADE_FAVOURS, BOAT_MADE_CHART };
    bool ok = true;
    for (size_t i = 0; i < sizeof(exts) / sizeof(exts[0]); ++i)
        if (boat_world_file(data, "lofoten", false, exts[i], path, sizeof(path)))
            ok = boat_file_remove_save(path) && ok;
    return ok;
}

void boat_title_list_worlds(BoatTitleSettings *s)
{
    char folder[1024], id[sizeof(s->worlds->worlds[0].id)] = "";
    if (!s->worlds || !made_folder(s, folder, sizeof(folder)))
        return;
    const WakeWorld *world = boat_title_world(s);
    if (world)
        snprintf(id, sizeof(id), "%s", world->id);
    wake_worlds_made(s->worlds, folder);
    if (world && !boat_title_select_world(s, id))
        s->location = BOAT_LOCATION_OUTER;
}

bool boat_title_rename_world(BoatTitleSettings *s, const char *name)
{
    const WakeWorld *world = boat_title_world(s);
    char folder[1024], made[BOAT_MADE_NAME], id[sizeof(world->id)];
    if (!world || !world->made || !made_folder(s, folder, sizeof(folder)))
        return false;
    BoatMadeStatus status
        = boat_made_worlds_rename(folder, world->id + strlen(WAKE_WORLDS_MADE), name);
    if (status) {
        snprintf(s->message, sizeof(s->message), "%s",
            status == BOAT_MADE_BAD_NAME    ? "A NAME HAS LETTERS, DIGITS AND SINGLE SPACES"
                : status == BOAT_MADE_TAKEN ? "ANOTHER WORLD HAS THAT NAME"
                                            : "COULD NOT RENAME THE WORLD");
        return false;
    }
    boat_made_worlds_id(name, made);
    snprintf(id, sizeof(id), "%s%s", WAKE_WORLDS_MADE, made);
    wake_worlds_made(s->worlds, folder);
    if (!boat_title_select_world(s, id))
        s->location = BOAT_LOCATION_OUTER;
    snprintf(s->message, sizeof(s->message), "WORLD RENAMED");
    boat_title_save(s); // It remembers the world by its name.
    return true;
}

bool boat_title_delete_world(BoatTitleSettings *s)
{
    const WakeWorld *world = boat_title_world(s);
    char folder[1024];
    unsigned index = place_index(s);
    if (!world || !world->made || !made_folder(s, folder, sizeof(folder)))
        return false;
    bool gone = boat_made_worlds_delete(folder, world->id + strlen(WAKE_WORLDS_MADE));
    boat_title_list_worlds(s);
    snprintf(s->message, sizeof(s->message), gone ? "WORLD DELETED" : "COULD NOT DELETE THE WORLD");
    if (!gone)
        return false;
    unsigned last = place_count(s) - 1;
    s->location = place_at(s, index < last ? index : last);
    boat_title_save(s);
    return true;
}

const char *boat_title_place(const BoatTitleSettings *s) { return place_title(s, s->location); }

static void set_sail_subtitle(const BoatTitleSettings *s, char *out, size_t size)
{
    if (s->location == BOAT_LOCATION_OUTER) {
        if (s->outer_content == BOAT_TITLE_OUTER_STANDARD)
            snprintf(out, size, "%s", boat_location(BOAT_LOCATION_OUTER)->title);
        else
            snprintf(out, size, "GOTHENBURG - %s", outer_contents[s->outer_content].label);
    } else
        snprintf(out, size, "%s", boat_title_place(s));
}

static int halvfem_index(const BoatTitleSettings *s)
{
    for (unsigned i = 0; s->worlds && i < s->worlds->count; ++i)
        if (s->worlds->worlds[i].offered && !strcmp(s->worlds->worlds[i].id, "lofoten"))
            return (int)i;
    return -1;
}

static bool is_other_world(const WakeWorld *w) { return w->offered && strcmp(w->id, "lofoten"); }

static unsigned mine_count(const BoatTitleSettings *s)
{
    unsigned n = 0;
    for (unsigned i = 0; s->worlds && i < s->worlds->count; ++i)
        n += is_other_world(&s->worlds->worlds[i]);
    return n;
}

static unsigned mine_at(const BoatTitleSettings *s, unsigned index)
{
    for (unsigned i = 0; s->worlds && i < s->worlds->count; ++i)
        if (is_other_world(&s->worlds->worlds[i]) && !index--)
            return i;
    return 0;
}

static unsigned mine_pos(const BoatTitleSettings *s, unsigned world_idx)
{
    unsigned pos = 0;
    for (unsigned i = 0; s->worlds && i < s->worlds->count; ++i) {
        if (!is_other_world(&s->worlds->worlds[i]))
            continue;
        if (i == world_idx)
            return pos;
        ++pos;
    }
    return 0;
}

static const WakeWorld *picked_world(const Title *t, const BoatTitleSettings *s)
{
    if (!t->worlds_has_mine || !s->worlds || t->worlds_pick >= s->worlds->count)
        return NULL;
    const WakeWorld *w = &s->worlds->worlds[t->worlds_pick];
    return is_other_world(w) ? w : NULL;
}

static bool worlds_visible(const Title *t, int logical)
{
    return logical == ROW_WORLDS_HALVFEM ? t->worlds_halvfem : true;
}

static int worlds_count(const Title *t)
{
    int count = 0;
    for (int i = 0; i < WORLDS_ROWS; ++i)
        count += worlds_visible(t, i);
    return count;
}

static int worlds_row(const Title *t, int visible)
{
    for (int i = 0; i < WORLDS_ROWS; ++i)
        if (worlds_visible(t, i) && visible-- == 0)
            return i;
    return ROW_WORLDS_BACK;
}

static int worlds_index(const Title *t, int logical)
{
    int index = 0;
    for (int i = 0; i < logical; ++i)
        index += worlds_visible(t, i);
    return worlds_visible(t, logical) ? index : -1;
}

static bool halvfem_visible(const Title *t, int logical)
{
    return logical == ROW_HALVFEM_RESET ? t->halvfem_has_save : true;
}

static int halvfem_count(const Title *t)
{
    int count = 0;
    for (int i = 0; i < HALVFEM_ROWS; ++i)
        count += halvfem_visible(t, i);
    return count;
}

static int halvfem_row(const Title *t, int visible)
{
    for (int i = 0; i < HALVFEM_ROWS; ++i)
        if (halvfem_visible(t, i) && visible-- == 0)
            return i;
    return ROW_HALVFEM_BACK;
}

static bool your_worlds_visible(const Title *t, int logical)
{
    return logical == ROW_YOUR_WORLD || logical == ROW_YOUR_SAIL   ? t->worlds_has_mine
        : logical == ROW_YOUR_RENAME || logical == ROW_YOUR_DELETE ? t->worlds_can_manage
        : logical == ROW_YOUR_NEW                                  ? wake_world_job_available()
                                                                   : true;
}

static int your_worlds_count(const Title *t)
{
    int count = 0;
    for (int i = 0; i < YOUR_WORLDS_ROWS; ++i)
        count += your_worlds_visible(t, i);
    return count;
}

static int your_worlds_row(const Title *t, int visible)
{
    for (int i = 0; i < YOUR_WORLDS_ROWS; ++i)
        if (your_worlds_visible(t, i) && visible-- == 0)
            return i;
    return ROW_YOUR_BACK;
}

static int your_worlds_index(const Title *t, int logical)
{
    int index = 0;
    for (int i = 0; i < logical; ++i)
        index += your_worlds_visible(t, i);
    return your_worlds_visible(t, logical) ? index : -1;
}

static bool other_visible(const Title *t, int logical)
{
    return logical == ROW_OTHER_CONTENT ? t->solo_content
        : logical == ROW_OTHER_SAVE     ? t->solo_save
        : logical == ROW_OTHER_WATER    ? !t->solo_save
                                        : true;
}

static int other_count(const Title *t)
{
    int count = 0;
    for (int i = 0; i < OTHER_ROWS; ++i)
        count += other_visible(t, i);
    return count;
}

static int other_row(const Title *t, int visible)
{
    for (int i = 0; i < OTHER_ROWS; ++i)
        if (other_visible(t, i) && visible-- == 0)
            return i;
    return ROW_OTHER_BACK;
}

static int other_index(const Title *t, int logical)
{
    int index = 0;
    for (int i = 0; i < logical; ++i)
        index += other_visible(t, i);
    return other_visible(t, logical) ? index : -1;
}

static int row_count(const Title *t)
{
    return t->panel == PANEL_CREDITS    ? 1
        : t->panel == PANEL_WORLDS      ? worlds_count(t)
        : t->panel == PANEL_HALVFEM     ? halvfem_count(t)
        : t->panel == PANEL_YOUR_WORLDS ? your_worlds_count(t)
        : t->panel == PANEL_OTHER       ? other_count(t)
        : t->panel == PANEL_JOIN        ? JOIN_ROWS
        : t->panel == PANEL_HOST        ? HOST_ROWS
        : t->panel == PANEL_NORDIC      ? NORDIC_ROWS + 1
        : t->panel == PANEL_GRAPHICS    ? GRAPHICS_ROWS
        : t->panel == PANEL_SETTINGS    ? SETTINGS_ROWS
        : t->panel == PANEL_MAKE        ? MAKE_ROWS
                                        : MAIN_ROWS;
}

static void worlds_refresh(Title *t, const BoatTitleSettings *s)
{
    t->worlds_halvfem = halvfem_index(s) >= 0;
    t->halvfem_has_save = halvfem_has_save(s);
    unsigned n = mine_count(s);
    t->worlds_has_mine = n > 0;
    const WakeWorld *cur = boat_title_world(s);
    if (cur && is_other_world(cur)) {
        t->worlds_pick = s->location - (BOAT_LOCATION_COUNT + 1);
    } else if (n > 0) {
        if (!s->worlds || t->worlds_pick >= s->worlds->count
            || !is_other_world(&s->worlds->worlds[t->worlds_pick])) {
            t->worlds_pick = mine_at(s, 0);
            for (unsigned i = 0; i < s->worlds->count; ++i)
                if (is_other_world(&s->worlds->worlds[i]) && s->worlds->worlds[i].made) {
                    t->worlds_pick = i;
                    break;
                }
        }
    } else {
        t->worlds_pick = 0;
    }
    const WakeWorld *picked = picked_world(t, s);
    t->worlds_can_manage = picked != NULL && picked->made;
    t->asking = false;
    if ((t->panel == PANEL_WORLDS || t->panel == PANEL_HALVFEM || t->panel == PANEL_YOUR_WORLDS)
        && t->selected >= row_count(t))
        t->selected = row_count(t) - 1;
}

static void open_halvfem(Title *t, const BoatTitleSettings *s)
{
    t->panel = PANEL_HALVFEM;
    t->halvfem_has_save = halvfem_has_save(s);
    t->asking = false;
    t->selected = 0;
}

static void open_your_worlds(Title *t, BoatTitleSettings *s)
{
    t->panel = PANEL_YOUR_WORLDS;
    boat_title_list_worlds(s);
    worlds_refresh(t, s);
    t->selected = 0;
}

// After the place or content changed (or OTHER WATERS opened): show the right rows and, for
// WORKING HARBOUR, rescan its save slot.
static void other_refresh(Title *t, const BoatTitleSettings *s)
{
    if (t->other_location > BOAT_LOCATION_COUNT)
        t->other_location = BOAT_LOCATION_OUTER;
    t->solo_content = t->other_location == BOAT_LOCATION_OUTER;
    t->solo_save = t->solo_content && s->outer_content == BOAT_TITLE_OUTER_WORKING_HARBOUR;
    t->slot = (BoatTitleSave) { 0 };
    if (t->solo_save)
        wake_work_title_scan(s->data_dir, &t->slot);
    boat_save_row_set(&t->save, t->slot.present, t->slot.available);
    if (t->panel == PANEL_OTHER && t->selected >= row_count(t))
        t->selected = row_count(t) - 1;
}

static void open_other(Title *t, const BoatTitleSettings *s)
{
    t->other_location = s->location <= BOAT_LOCATION_COUNT ? s->location : BOAT_LOCATION_OUTER;
    t->other_dirty = false;
    t->panel = PANEL_OTHER;
    other_refresh(t, s);
    t->selected = other_index(t, ROW_OTHER_START);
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
        if (row == ROW_SET_SAIL)
            return compact ? (BoatRect) { 18, 110, 128, 14 } : (BoatRect) { 18, 92, 128, 20 };
        int stride = compact ? 11 : 14;
        int start = compact ? 127 : 114;
        return (BoatRect) { 18, (float)(start + (row - 1) * stride), 128, compact ? 9 : 12 };
    }
    int rows = row_count(t);
    int height = compact ? 10 : (rows > 6 ? 13 : 15);
    int top = 68 + (96 - rows * height) / 2;
    return (BoatRect) { 44, (float)(top + row * height), 232, (float)(height - 2) };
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
                                : "NORDIC EVERYWHERE EXCEPT SKERRY REACH";
    default:
        return "SAVE GRAPHICS FOR SOLO AND ROOMS";
    }
}

enum { MAKE_CHOICES = 3 };
static const char *const mountain_names[MAKE_CHOICES] = { "NONE", "LOW", "HIGH" };
static const char *const village_names[MAKE_CHOICES] = { "FEW", "SOME", "MANY" };

static const char *panel_title(Panel panel)
{
    switch (panel) {
    case PANEL_WORLDS:
        return "WORLDS & PLACES";
    case PANEL_HALVFEM:
        return "HALVFEM";
    case PANEL_YOUR_WORLDS:
        return "YOUR WORLDS";
    case PANEL_OTHER:
        return "OTHER WATERS";
    case PANEL_JOIN:
        return "MULTIPLAYER";
    case PANEL_HOST:
        return "HOST A ROOM";
    case PANEL_SETTINGS:
        return "SETTINGS";
    case PANEL_GRAPHICS:
        return "GRAPHICS";
    case PANEL_NORDIC:
        return "NORDIC WATER";
    case PANEL_CREDITS:
        return "CREDITS";
    case PANEL_MAKE:
        return "NEW WORLD";
    default:
        return "";
    }
}

static void row_text(const Title *t, const BoatTitleSettings *s, int row, const char **label,
    char *value, size_t size)
{
    *label = "";
    value[0] = 0;
    if (t->panel == PANEL_WORLDS) {
        static const char *labels[WORLDS_ROWS]
            = { "HALVFEM", "YOUR WORLDS", "OTHER WATERS", "BACK" };
        int logical = worlds_row(t, row);
        *label = labels[logical];
        if (logical == ROW_WORLDS_HALVFEM) {
            snprintf(value, size, "%s", t->halvfem_has_save ? "CONTINUE  >" : "SET SAIL  >");
        } else if (logical == ROW_WORLDS_YOUR) {
            unsigned n = mine_count(s);
            if (n == 1)
                snprintf(value, size, "1 WORLD  >");
            else if (n > 1)
                snprintf(value, size, "%u WORLDS  >", n);
            else
                snprintf(value, size, "MAKE ONE  >");
        } else if (logical == ROW_WORLDS_OTHER) {
            snprintf(value, size, "GOTHENBURG, BASIN...  >");
        }
        return;
    }
    if (t->panel == PANEL_HALVFEM) {
        int logical = halvfem_row(t, row);
        if (logical == ROW_HALVFEM_SAIL)
            *label = t->halvfem_has_save ? "CONTINUE" : "SET SAIL";
        else if (logical == ROW_HALVFEM_RESET) {
            *label = "RESET PROGRESS";
            if (t->asking)
                snprintf(value, size, "RESET HALVFEM? < %s >", t->yes ? "YES" : "NO");
        } else
            *label = "BACK";
        return;
    }
    if (t->panel == PANEL_YOUR_WORLDS) {
        static const char *labels[YOUR_WORLDS_ROWS]
            = { "WORLD", "SET SAIL", "RENAME", "DELETE", "NEW WORLD", "BACK" };
        int logical = your_worlds_row(t, row);
        *label = labels[logical];
        if (logical == ROW_YOUR_WORLD) {
            const WakeWorld *w = picked_world(t, s);
            if (w)
                snprintf(value, size, mine_count(s) > 1 ? "< %s >" : "%s", w->title);
        } else if (logical == ROW_YOUR_RENAME && t->editing) {
            snprintf(value, size, "%s", t->editing);
        } else if (logical == ROW_YOUR_DELETE && t->asking) {
            snprintf(value, size, "DELETE IT? < %s >", t->yes ? "YES" : "NO");
        } else if (logical == ROW_YOUR_NEW) {
            snprintf(value, size, "MAKE ONE  >");
        }
        return;
    }
    if (t->panel == PANEL_OTHER) {
        static const char *labels[OTHER_ROWS]
            = { "PLACE", "CONTENT", "SAVE", "WAVES", "BOAT", "START", "BACK" };
        int logical = other_row(t, row);
        *label = labels[logical];
        if (logical == ROW_OTHER_PLACE)
            snprintf(value, size, "< %s >", place_title(s, t->other_location));
        else if (logical == ROW_OTHER_CONTENT)
            snprintf(value, size, "< %s >", outer_contents[s->outer_content].label);
        else if (logical == ROW_OTHER_SAVE)
            boat_save_row_text(&t->save, value, size);
        else if (logical == ROW_OTHER_WATER)
            snprintf(value, size, "< %s >", s->waves ? "ON" : "OFF");
        else if (logical == ROW_OTHER_BOAT) {
            char country[32];
            upper(country, sizeof(country), boat_skin_name(s->skin));
            snprintf(value, size, "< %s >", country);
        }
        return;
    }
    if (t->panel == PANEL_SETTINGS) {
        static const char *labels[SETTINGS_ROWS]
            = { "SOUNDTRACK", "STEERING", "VILLAGERS", "GRAPHICS", "BACK" };
        *label = labels[row];
        if (row == ROW_MUSIC)
            snprintf(value, size, "< %s >", boat_music(s->soundtrack)->label);
        else if (row == ROW_MOUSE)
            snprintf(value, size, "< %s >", s->mouse_steering ? "MOUSE" : "KEYBOARD");
        else if (row == ROW_LANGUAGE)
            snprintf(value, size, "< %s >", wake_language(s->language)->label);
        else if (row == ROW_GRAPHICS)
            snprintf(value, size, "%s  >", resolutions[s->resolution]);
        return;
    }
    if (t->panel == PANEL_MAKE) {
        static const char *labels[MAKE_ROWS]
            = { "NAME", "SEED", "MOUNTAINS", "VILLAGES", "MAKE IT", "BACK" };
        *label = labels[row];
        if (row == ROW_MAKE_NAME)
            snprintf(value, size, "%s", t->make_name);
        else if (row == ROW_MAKE_SEED)
            snprintf(value, size, t->editing ? "%s" : "< %s >", t->seed_text);
        else if (row == ROW_MAKE_MOUNTAINS)
            snprintf(value, size, "< %s >", mountain_names[t->mountains]);
        else if (row == ROW_MAKE_VILLAGES)
            snprintf(value, size, "< %s >", village_names[t->villages]);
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
            [ROW_JOIN_NAME] = "NAME",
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
        if (row == ROW_JOIN_NAME) {
            snprintf(value, size, "%s", s->name);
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
        = { "SET SAIL", "WORLDS & PLACES", "MULTIPLAYER", "SETTINGS", "CREDITS",
#ifdef WAKE_JOIN_ONLY
              "BACK TO LAUNCHER"
#else
              "QUIT"
#endif
          };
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
    BoatUiThemePalette p = boat_ui_theme_palette();
    bool main = t->panel == PANEL_MAIN;
    BoatRect first = row_bounds(t, 0), last = row_bounds(t, row_count(t) - 1);
    int top_l = (int)first.y - 5, height_l = (int)(last.y + last.height - first.y) + 10;

    if (main) {
        BoatColor shadow_ink = fade_c(p.shadow, 0.94f);
        char subtitle[96];
        set_sail_subtitle(s, subtitle, sizeof(subtitle));
        for (int i = 0; i < row_count(t); ++i) {
            BoatRect row = row_bounds(t, i);
            BoatRect shown_row = scaled_rect(t, row);
            bool active = i == t->selected;
            const char *label;
            char value[96];
            row_text(t, s, i, &label, value, sizeof(value));
            int text_x = px(t, 28);
            int text_y = i == ROW_SET_SAIL
                ? (int)shown_row.y + (t->ui_scale == 1 ? 2 : 4)
                : (int)shown_row.y + (t->ui_scale == 1 ? 2 : (int)((shown_row.height - 7) / 2));
            if (active)
                draw_pennant(canvas, px(t, 19), text_y + 3, p.accent, p.text, shadow_ink);
            draw_text_shadow_c(
                canvas, false, label, text_x, text_y, active ? p.selected : p.text, shadow_ink);
            if (i == ROW_SET_SAIL) {
                int sub_y = text_y + (t->ui_scale == 1 ? 9 : 11);
                draw_text_shadow_c(
                    canvas, true, subtitle, text_x, sub_y, active ? p.edge : p.hint, shadow_ink);
            }
        }
        const char *hint = status ? status : (s->message[0] ? s->message : NULL);
        if (hint) {
            const char *shown = fit_c(canvas, true, hint, px(t, WIDTH - 12));
            int width = text_width_c(canvas, true, shown);
            int x = (px(t, WIDTH) - width) / 2;
            int y = px(t, 76);
            boat_ui_canvas_fill_rect_i(canvas, x - 3, y - 1, width + 6, 9, p.shadow);
            draw_text_c(canvas, true, shown, x, y + 1, status ? rgb(255, 236, 175) : p.hint);
        }
        return;
    }

    int header_l = 15;
    top_l = (int)first.y - header_l - 4;
    height_l = (int)(last.y + last.height - first.y) + header_l + 10;
    int top = px(t, top_l), height = px(t, height_l);
    int left = px(t, 36), width = px(t, 248);
    boat_ui_canvas_fill_rect_i(canvas, left, top, width, height, fade_c(p.panel, 0.86f));
    boat_ui_canvas_stroke_rect_i(canvas, left, top, width, height, p.shadow);
    boat_ui_canvas_stroke_rect_i(canvas, left + 2, top + 2, width - 4, height - 4, p.border);
    int dot = t->ui_scale > 1 ? 3 : 2;
    boat_ui_canvas_fill_rect_i(canvas, left + 2, top + 2, dot, dot, p.edge);
    boat_ui_canvas_fill_rect_i(canvas, left + width - 2 - dot, top + 2, dot, dot, p.edge);
    boat_ui_canvas_fill_rect_i(canvas, left + 2, top + height - 2 - dot, dot, dot, p.edge);
    boat_ui_canvas_fill_rect_i(
        canvas, left + width - 2 - dot, top + height - 2 - dot, dot, dot, p.edge);
    const char *heading = panel_title(t->panel);
    int hw = text_width_c(canvas, false, heading);
    int head_y = top + (px(t, header_l) - 7) / 2 + 1;
    draw_text_shadow_c(canvas, false, heading, left + (width - hw) / 2, head_y, p.edge, p.shadow);
    boat_ui_canvas_draw_line_i(canvas, left + px(t, 10), top + px(t, header_l),
        left + width - px(t, 10), top + px(t, header_l), fade_c(p.border, 0.6f));

    for (int i = 0; i < row_count(t); ++i) {
        BoatRect row = row_bounds(t, i);
        BoatRect shown_row = scaled_rect(t, row);
        bool active = i == t->selected;
        int text_y = (int)shown_row.y + (t->ui_scale == 1 ? 3 : (int)((shown_row.height - 7) / 2));
        if (active) {
            boat_ui_canvas_fill_rect(canvas, shown_row, p.selected);
            draw_pennant(
                canvas, px(t, 48), text_y + 3, p.accent, p.selected_text, fade_c(p.shadow, 0.35f));
        }
        BoatColor ink = active ? p.selected_text : p.text;
        if (!active && t->panel == PANEL_GRAPHICS && i != ROW_GRAPHICS_BACK
            && (i == ROW_NORDIC ? s->classic_water : !graphics_count(s, i)))
            ink = p.hint;
        const char *label;
        char value[96];
        row_text(t, s, i, &label, value, sizeof(value));
        draw_text_c(canvas, false, label, px(t, 60), text_y, ink);
        if (value[0] || (t->editing && active)) {
            int value_x = px(t,
                t->panel == PANEL_JOIN && i == ROW_ADDRESS                   ? 122
                    : t->panel == PANEL_NORDIC || t->panel == PANEL_GRAPHICS ? 154
                                                                             : 142);
            const char *shown = fit_c(canvas, false, value, px(t, 272) - value_x);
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
    if (!hint && t->panel == PANEL_SETTINGS && t->selected == ROW_MOUSE)
        hint = "REMEMBERED; ESC MENU OR M SWITCHES IN GAME";
    if (!hint && t->panel == PANEL_SETTINGS && t->selected == ROW_MUSIC)
        hint = s->soundtrack == BOAT_MUSIC_OFF      ? "OFF: ENGINE AND WATER ONLY"
            : s->soundtrack == BOAT_MUSIC_ACID_WAKE ? "ACID TECHNO, EVERYWHERE"
                                                    : "AUTO: THE PLACE'S MUSIC, OR A LITTLE BOAT";
    if (!hint && t->panel == PANEL_SETTINGS && t->selected == ROW_LANGUAGE)
        hint = "WHAT PEOPLE SPEAK IN THE VILLAGES";
    if (!hint && t->panel == PANEL_SETTINGS && t->selected == ROW_GRAPHICS)
        hint = "GRAPHICS FOR SINGLE PLAYER AND ROOMS";
    if (!hint && t->panel == PANEL_NORDIC)
        hint = nordic_hint(t->selected);
    if (!hint && t->panel == PANEL_GRAPHICS)
        hint = graphics_hint(s, t->selected);
    if (!hint && t->panel == PANEL_WORLDS) {
        int wr = worlds_row(t, t->selected);
        if (wr == ROW_WORLDS_HALVFEM) {
            int hi = halvfem_index(s);
            if (hi >= 0)
                hint = s->worlds->worlds[hi].description;
        } else if (wr == ROW_WORLDS_YOUR)
            hint = mine_count(s) > 0 ? "YOUR GENERATED ARCHIPELAGOS"
                                     : "PULL A NEW ARCHIPELAGO OUT OF THE SEA";
        else if (wr == ROW_WORLDS_OTHER)
            hint = "GOTHENBURG HARBOUR, SKERRY REACH AND THE BASIN";
    }
    if (!hint && t->panel == PANEL_HALVFEM) {
        int hr = halvfem_row(t, t->selected);
        if (hr == ROW_HALVFEM_SAIL) {
            int hi = halvfem_index(s);
            if (hi >= 0)
                hint = s->worlds->worlds[hi].description;
        } else if (hr == ROW_HALVFEM_RESET)
            hint = t->asking ? "CLEARS FAVOURS, CHART AND SAVED MOORING"
                             : "START HALVFEM FRESH AT SALTVIKA";
        else if (hr == ROW_HALVFEM_BACK)
            hint = "BACK TO WORLDS & PLACES";
    }
    if (!hint && t->panel == PANEL_YOUR_WORLDS) {
        int yr = your_worlds_row(t, t->selected);
        if ((yr == ROW_YOUR_WORLD || yr == ROW_YOUR_SAIL) && picked_world(t, s))
            hint = picked_world(t, s)->description;
        else if (yr == ROW_YOUR_RENAME)
            hint = "GIVE THIS WORLD ANOTHER NAME";
        else if (yr == ROW_YOUR_DELETE)
            hint = t->asking ? "REMOVES THE WORLD FROM THIS COMPUTER" : "DELETE THIS WORLD";
        else if (yr == ROW_YOUR_NEW)
            hint = "PULL A NEW ARCHIPELAGO OUT OF THE SEA";
        else if (yr == ROW_YOUR_BACK)
            hint = "BACK TO WORLDS & PLACES";
    }
    char work_text[96];
    int other = t->panel == PANEL_OTHER ? other_row(t, t->selected) : -1;
    if (!hint && t->solo_save && (other == ROW_OTHER_SAVE || other == ROW_OTHER_START))
        hint = work_hint(t, work_text, sizeof(work_text));
    if (!hint && other == ROW_OTHER_CONTENT)
        hint = outer_contents[s->outer_content].hint;
    if (!hint && other == ROW_OTHER_BOAT)
        hint = s->skin == BOAT_SKIN_EXPLORER ? "FASTER ENGINE WHEN FREE RIDING SOLO"
            : s->skin == BOAT_SKIN_CABIN     ? "25 KNOTS WHEN FREE RIDING SOLO"
            : s->skin == BOAT_SKIN_GRODAN    ? "15 M CANAL TOUR BOAT, SOLO ONLY"
                                             : "SINGLE PLAYER; ROOMS COLOUR BOATS BY SLOT";
    if (!hint && t->panel == PANEL_MAKE) {
        static const char *const hints[MAKE_ROWS] = { "ENTER TO TYPE ANOTHER NAME",
            "THE SAME SEED AND CHOICES GIVE THE SAME WORLD", "HOW HIGH THE LAND RISES",
            "HOW MANY PLACES PEOPLE LIVE IN", "TAKES 15 TO 30 SECONDS", "BACK TO YOUR WORLDS" };
        hint = hints[t->selected];
    }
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
    if (!hint && t->panel == PANEL_JOIN && t->selected == ROW_JOIN_NAME)
        hint = "YOUR NAME IN MULTIPLAYER ROOMS";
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
        int y = px(t, top_l + height_l + 3);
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

static int touch_text_width_c(const BoatUiCanvas *canvas, bool small, const char *text, int scale)
{
    const BoatUiFont *f = title_font(canvas, small);
    if (!f)
        return boat_ui_canvas_text_width(canvas, text, 8 * scale);
    return boat_ui_font_measure(f, text, scale, 0).width;
}

static void touch_text_c(
    BoatUiCanvas *canvas, bool small, const char *text, int x, int y, int scale, BoatColor ink)
{
    const BoatUiFont *f = title_font(canvas, small);
    if (!f) {
        boat_ui_canvas_text(canvas, text, x, y, 8 * scale, ink);
        return;
    }
    boat_ui_font_draw(canvas, f, text, x, y - f->cap_top * scale, scale, 0, ink);
}

static void touch_text_right_c(
    BoatUiCanvas *canvas, bool small, const char *text, int right, int y, int scale, BoatColor ink)
{
    touch_text_c(
        canvas, small, text, right - touch_text_width_c(canvas, small, text, scale), y, scale, ink);
}

static const char *touch_fit_c(
    const BoatUiCanvas *canvas, bool small, const char *text, int scale, int width)
{
    while (*text && touch_text_width_c(canvas, small, text, scale) > width)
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

static void fill_gradient_v(
    BoatUiCanvas *canvas, int x, int y, int width, int height, BoatColor top, BoatColor bottom)
{
    if (height <= 0 || width <= 0)
        return;
    int bands = height > 64 ? 64 : height;
    for (int i = 0; i < bands; ++i) {
        int y0 = y + (i * height) / bands;
        int y1 = y + ((i + 1) * height) / bands;
        float frac = bands > 1 ? (float)i / (float)(bands - 1) : 0.0f;
        BoatColor c = {
            (uint8_t)roundf(top.r + (bottom.r - top.r) * frac),
            (uint8_t)roundf(top.g + (bottom.g - top.g) * frac),
            (uint8_t)roundf(top.b + (bottom.b - top.b) * frac),
            (uint8_t)roundf(top.a + (bottom.a - top.a) * frac),
        };
        boat_ui_canvas_fill_rect_i(canvas, x, y0, width, y1 - y0, c);
    }
}

static void touch_backdrop(BoatUiCanvas *canvas, const Title *t, const TouchLayout *l)
{
    BoatUiThemePalette p = boat_ui_theme_palette();
    if (l->wide) {
        float scale = fmaxf((float)t->width / 320.0f, (float)t->height / 200.0f);
        float sw = (float)t->width / scale, sh = (float)t->height / scale;
        boat_ui_canvas_draw_texture(canvas, t->art.backdrop,
            (BoatRect) { (320.0f - sw) / 2, (200.0f - sh) / 2, sw, sh },
            (BoatRect) { 0, 0, (float)t->width, (float)t->height }, rgb(255, 255, 255), false);
        boat_ui_canvas_fill_rect_i(canvas, 0, 0, t->width, t->height, fade_c(p.shadow, .38f));
        return;
    }
    int hero = t->width * 200 / 320;
    boat_ui_canvas_draw_texture(canvas, t->art.backdrop, (BoatRect) { 0, 0, 320, 200 },
        (BoatRect) { 0, 0, (float)t->width, (float)hero }, rgb(255, 255, 255), false);
    fill_gradient_v(canvas, 0, hero, t->width, t->height - hero, p.shadow, p.panel);
    boat_ui_canvas_fill_rect_i(canvas, 0, hero - 2, t->width, 4, fade_c(p.panel, .55f));
}

static void touch_logo(BoatUiCanvas *canvas, const Title *t, const TouchLayout *l)
{
    if (!boat_ui_texture_valid(t->art.wordmark))
        return;
    int y = l->margin;
    int width = t->width - 2 * l->margin;
    BoatRect src = { 0, 0, (float)t->art.wordmark.width, (float)t->art.wordmark.height };
    if (t->art.wordmark.width > width) {
        int height = t->art.wordmark.height * width / t->art.wordmark.width;
        boat_ui_canvas_draw_texture(canvas, t->art.wordmark, src,
            (BoatRect) { (float)l->margin, (float)y, (float)width, (float)height },
            rgb(255, 255, 255), false);
        return;
    }
    boat_ui_canvas_draw_texture(canvas, t->art.wordmark, src,
        (BoatRect) { (float)((t->width - t->art.wordmark.width) / 2), (float)y,
            (float)t->art.wordmark.width, (float)t->art.wordmark.height },
        rgb(255, 255, 255), false);
}

static int touch_chevron_size(const TouchLayout *l) { return l->row / 2 + l->font * 2; }

static void touch_chevron_right(BoatUiCanvas *canvas, int x, int y, int size, BoatColor ink)
{
    int arm = size / 4;
    boat_ui_canvas_draw_line_i(canvas, x, y - arm, x + arm, y, ink);
    boat_ui_canvas_draw_line_i(canvas, x, y + arm, x + arm, y, ink);
    boat_ui_canvas_draw_line_i(canvas, x + 1, y - arm, x + arm + 1, y, ink);
    boat_ui_canvas_draw_line_i(canvas, x + 1, y + arm, x + arm + 1, y, ink);
}

static void touch_chevron_left(BoatUiCanvas *canvas, int x, int y, int size, BoatColor ink)
{
    int arm = size / 4;
    boat_ui_canvas_draw_line_i(canvas, x + arm, y - arm, x, y, ink);
    boat_ui_canvas_draw_line_i(canvas, x + arm, y + arm, x, y, ink);
    boat_ui_canvas_draw_line_i(canvas, x + arm + 1, y - arm, x + 1, y, ink);
    boat_ui_canvas_draw_line_i(canvas, x + arm + 1, y + arm, x + 1, y, ink);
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

static BoatRect touch_main_bounds(const Title *t, const TouchLayout *l, int row)
{
    int width;
    int left = touch_menu_left(t, l, &width);
    int half = (width - l->gap) / 2;
    int footer = t->height - l->margin - l->row;
    if (row == TOUCH_CREDITS)
        return (BoatRect) { left, footer, half, l->row };
    if (row == TOUCH_LEAVE)
        return (BoatRect) { left + half + l->gap, footer, half, l->row };
    int y = footer - l->gap - l->row;
    if (row == TOUCH_OPTIONS)
        return (BoatRect) { left, y, width, l->row };
    y -= l->gap + l->row;
    if (row == TOUCH_ROOMS)
        return (BoatRect) { left, y, width, l->row };
    y -= l->gap + l->row;
    if (row == TOUCH_SETUP)
        return (BoatRect) { left, y, width, l->row };
    int play_height = l->wide ? l->row : l->row * 3 / 2;
    y -= l->gap + play_height;
    return (BoatRect) { left, y, width, play_height };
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
    BoatUiCanvas *canvas, const Title *t, const BoatTitleSettings *s, const TouchLayout *l)
{
    BoatUiThemePalette p = boat_ui_theme_palette();
    static const char *const labels[TOUCH_MAIN_ROWS]
        = { "PLAY", "SETUP", "ROOMS", "OPTIONS", "CREDITS", "QUIT" };
    BoatRect first = touch_main_bounds(t, l, TOUCH_PLAY);
    int top = (int)first.y - l->gap * 2;
    boat_ui_canvas_fill_rect_i(canvas, 0, top, t->width, t->height - top, fade_c(p.shadow, .58f));
    char subtitle[96];
    touch_play_subtitle(s, subtitle, sizeof(subtitle));
    for (int row = 0; row < TOUCH_MAIN_ROWS; ++row) {
        BoatRect r = touch_main_bounds(t, l, row);
        bool primary = row == TOUCH_PLAY;
        bool footer = row == TOUCH_CREDITS || row == TOUCH_LEAVE;
        bool chevron = row == TOUCH_SETUP || row == TOUCH_ROOMS || row == TOUCH_OPTIONS;
        BoatColor ink = primary ? p.selected_text : p.text;
        boat_ui_canvas_fill_rect(canvas, r, primary ? p.selected : (footer ? p.shadow : p.panel));
        boat_ui_canvas_stroke_rect(canvas, r, 1, primary ? p.accent : p.border);
        int x = (int)r.x + l->row / 2;
        int text_y = (int)r.y + (int)((r.height - 7 * l->font) / 2);
        if (footer) {
            int width = touch_text_width_c(canvas, false, labels[row], l->small);
            touch_text_c(canvas, false, labels[row], (int)(r.x + (r.width - width) / 2),
                (int)r.y + (int)((r.height - 7 * l->small) / 2), l->small, p.text);
            continue;
        }
        if (primary) {
            int arm = l->font * 3;
            int cy = (int)(r.y + r.height / 2);
            boat_ui_canvas_fill_triangle(canvas, (BoatVec2) { (float)x, (float)(cy - arm) },
                (BoatVec2) { (float)x, (float)(cy + arm) },
                (BoatVec2) { (float)(x + arm), (float)cy }, ink);
            x += arm + l->gap;
            if (l->wide) {
                touch_text_c(canvas, false, labels[row], x, text_y, l->font, ink);
                int room = (int)(r.x + r.width) - x
                    - touch_text_width_c(canvas, false, labels[row], l->font) - l->gap * 2;
                const char *shown = touch_fit_c(canvas, true, subtitle, l->small, room);
                touch_text_right_c(canvas, true, shown, (int)(r.x + r.width) - l->gap, text_y,
                    l->small, fade_c(ink, .8f));
            } else {
                touch_text_c(canvas, false, labels[row], x, (int)r.y + l->gap, l->font, ink);
                touch_text_c(canvas, true, subtitle, x, (int)r.y + l->gap + 8 * l->font + 2,
                    l->small, fade_c(ink, .8f));
            }
        } else {
            touch_text_c(canvas, false, labels[row], x, text_y, l->font, ink);
            if (chevron)
                touch_chevron_right(canvas, (int)(r.x + r.width - l->row / 2),
                    (int)(r.y + r.height / 2), touch_chevron_size(l), p.hint);
        }
    }
    int version_y = t->height - l->margin + 1;
    touch_text_c(
        canvas, true, PROTEUS_VERSION, l->margin, version_y, l->small, fade_c(p.hint, .8f));
}

static int touch_panel_rows(const Title *t, TouchRow *rows, int capacity)
{
    int count = 0;
    if (t->panel == PANEL_WORLDS) {
        int visible = worlds_count(t);
        for (int i = 0; i < visible && count < capacity; ++i) {
            int logical = worlds_row(t, i);
            if (logical != ROW_WORLDS_BACK)
                rows[count++] = (TouchRow) { i, logical };
        }
        return count;
    }
    if (t->panel == PANEL_HALVFEM) {
        int visible = halvfem_count(t);
        for (int i = 0; i < visible && count < capacity; ++i) {
            int logical = halvfem_row(t, i);
            if (logical != ROW_HALVFEM_BACK)
                rows[count++] = (TouchRow) { i, logical };
        }
        return count;
    }
    if (t->panel == PANEL_YOUR_WORLDS) {
        int visible = your_worlds_count(t);
        for (int i = 0; i < visible && count < capacity; ++i) {
            int logical = your_worlds_row(t, i);
            if (logical != ROW_YOUR_RENAME && logical != ROW_YOUR_BACK)
                rows[count++] = (TouchRow) { i, logical };
        }
        return count;
    }
    if (t->panel == PANEL_OTHER) {
        int visible = other_count(t);
        for (int i = 0; i < visible && count < capacity; ++i) {
            int logical = other_row(t, i);
            if (logical != ROW_OTHER_BACK)
                rows[count++] = (TouchRow) { i, logical };
        }
        return count;
    }
    int total = row_count(t);
    for (int i = 0; i < total && count < capacity; ++i) {
        // The villagers are not to be reached by touch yet, whatever they speak.
        if (t->panel == PANEL_SETTINGS && (i == ROW_MOUSE || i == ROW_LANGUAGE || i == ROW_DONE))
            continue;
        // The name/address fields need a soft keyboard; touch joins from the server/LAN chooser.
        if (t->panel == PANEL_JOIN
            && (i == ROW_JOIN_NAME || i == ROW_ADDRESS || i == ROW_CONNECT || i == ROW_BACK))
            continue;
        if (t->panel == PANEL_NORDIC && i == NORDIC_ROWS)
            continue;
        if (t->panel == PANEL_GRAPHICS && i == ROW_GRAPHICS_BACK)
            continue;
        if (t->panel == PANEL_HOST && i == ROW_HOST_BACK)
            continue;
        if (t->panel == PANEL_MAKE && i == ROW_MAKE_BACK)
            continue;
        rows[count++] = (TouchRow) { i, i };
    }
    return count;
}

static bool touch_action_row(int panel, int logical)
{
    return (panel == PANEL_HALVFEM && logical == ROW_HALVFEM_SAIL)
        || (panel == PANEL_YOUR_WORLDS && logical == ROW_YOUR_SAIL)
        || (panel == PANEL_OTHER && logical == ROW_OTHER_START)
        || (panel == PANEL_HOST && logical == ROW_START)
        || (panel == PANEL_JOIN && logical == ROW_CONNECT)
        || (panel == PANEL_MAKE && logical == ROW_MAKE_START);
}

static bool touch_opens_sheet(int panel, int logical)
{
    if (panel == PANEL_HALVFEM)
        return logical == ROW_HALVFEM_RESET;
    if (panel == PANEL_YOUR_WORLDS)
        return logical == ROW_YOUR_WORLD || logical == ROW_YOUR_DELETE;
    if (panel == PANEL_OTHER)
        return logical <= ROW_OTHER_BOAT;
    if (panel == PANEL_MAKE)
        return logical == ROW_MAKE_MOUNTAINS || logical == ROW_MAKE_VILLAGES;
    if (panel == PANEL_SETTINGS)
        return logical == ROW_MUSIC;
    if (panel == PANEL_GRAPHICS || panel == PANEL_NORDIC)
        return true;
    if (panel == PANEL_JOIN)
        return logical == ROW_PUBLIC_SERVER || logical == ROW_LAN;
    if (panel == PANEL_HOST)
        return logical <= ROW_WATER;
    return false;
}

static BoatRect touch_row_bounds(const Title *t, const TouchLayout *l, int position, int count)
{
    int columns = l->wide ? 2 : 1;
    if (count > 8)
        columns = l->wide ? 6 : 4;
    int line = position / columns, column = position % columns;
    int width = (t->width - 2 * l->margin - (columns - 1) * l->gap) / columns;
    int header = l->margin + l->row + l->gap;
    return (BoatRect) { l->margin + column * (width + l->gap),
        (float)(header + line * (l->row + l->gap)), (float)width, (float)l->row };
}

// START/CONNECT sits on the bottom edge, where a thumb reaches it, rather than after the values.
static BoatRect touch_panel_bounds(
    const Title *t, const TouchLayout *l, int position, int count, bool sticky_last)
{
    if (sticky_last && position == count - 1)
        return (BoatRect) { l->margin, t->height - l->margin - l->row, t->width - 2 * l->margin,
            l->row };
    return touch_row_bounds(t, l, position, count);
}

static void touch_draw_header(
    BoatUiCanvas *canvas, const Title *t, const TouchLayout *l, const char *title, BoatRect *back)
{
    BoatUiThemePalette p = boat_ui_theme_palette();
    *back = (BoatRect) { l->margin, l->margin, l->row, l->row };
    boat_ui_canvas_fill_rect(canvas, *back, p.panel);
    boat_ui_canvas_stroke_rect(canvas, *back, 2, p.edge);
    touch_chevron_left(canvas, (int)back->x + l->row / 4, (int)(back->y + back->height / 2),
        touch_chevron_size(l), p.text);
    int left = (int)(back->x + back->width) + l->gap;
    int available = t->width - l->margin - left;
    bool use_small = false;
    int scale = l->font;
    if (touch_text_width_c(canvas, use_small, title, scale) > available) {
        use_small = true;
        scale = l->small;
    }
    const char *shown = touch_fit_c(canvas, use_small, title, scale, available);
    int width = touch_text_width_c(canvas, use_small, shown, scale);
    touch_text_c(canvas, use_small, shown, left + (available - width) / 2,
        l->margin + (int)((l->row - 7 * scale) / 2), scale, p.text);
}

// Greedy word wrap in the compact face, at most MAX_LINES lines. Notes and connection messages
// are not cut from the left the way a value is.
static int touch_paragraph(BoatUiCanvas *canvas, const Title *t, const TouchLayout *l,
    const char *text, int y, int max_lines)
{
    BoatUiThemePalette p = boat_ui_theme_palette();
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
            if (touch_text_width_c(canvas, true, buffer, l->small) > max_width && best)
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
        int width = touch_text_width_c(canvas, true, buffer, l->small);
        touch_text_c(canvas, true, buffer, (t->width - width) / 2, y + line * (8 * l->small + 2),
            l->small, p.hint);
        ++line;
        at = line_end;
        while (*at == ' ')
            ++at;
    }
    return line;
}

static void touch_draw_message_at(
    BoatUiCanvas *canvas, const Title *t, const TouchLayout *l, const char *text, int y)
{
    BoatUiThemePalette p = boat_ui_theme_palette();
    boat_ui_canvas_fill_rect_i(canvas, l->margin - 3, y - 2, t->width - 2 * l->margin + 6,
        2 * (8 * l->small + 2) + 2, p.shadow);
    touch_paragraph(canvas, t, l, text, y, 2);
}

static void touch_draw_message(
    BoatUiCanvas *canvas, const Title *t, const TouchLayout *l, const char *text)
{
    touch_draw_message_at(
        canvas, t, l, text, t->height - l->margin - l->row - l->gap - 2 * (8 * l->small + 2));
}

static void touch_draw_panel(
    BoatUiCanvas *canvas, const Title *t, const BoatTitleSettings *s, const TouchLayout *l)
{
    BoatUiThemePalette p = boat_ui_theme_palette();
    static const char *const titles[]
        = { "", "WORLDS & PLACES", "HALVFEM", "YOUR WORLDS", "OTHER WATERS", "ROOMS", "HOST A ROOM",
              "OPTIONS", "GRAPHICS", "NORDIC WATER", "CREDITS", "NEW WORLD" };
    boat_ui_canvas_fill_rect_i(canvas, 0, 0, t->width, t->height, fade_c(p.shadow, .55f));
    BoatRect back;
    touch_draw_header(canvas, t, l, titles[t->panel], &back);
    TouchRow rows[TOUCH_OPTION_MAX];
    int count = touch_panel_rows(t, rows, TOUCH_OPTION_MAX);
    bool sticky_last = count > 0 && touch_action_row(t->panel, rows[count - 1].logical);
    for (int i = 0; i < count; ++i) {
        BoatRect r = touch_panel_bounds(t, l, i, count, sticky_last);
        const char *label;
        char value[96];
        row_text(t, s, rows[i].index, &label, value, sizeof(value));
        bool action = touch_action_row(t->panel, rows[i].logical);
        bool opens = touch_opens_sheet(t->panel, rows[i].logical);
        bool graphics = t->panel == PANEL_SETTINGS && rows[i].logical == ROW_GRAPHICS;
        bool disabled = t->panel == PANEL_GRAPHICS
            && (rows[i].logical == ROW_NORDIC ? s->classic_water
                                              : !graphics_count(s, rows[i].logical));
        BoatColor ink = disabled ? p.hint : action ? p.selected_text : p.text;
        boat_ui_canvas_fill_rect(canvas, r, action ? p.selected : p.panel);
        boat_ui_canvas_stroke_rect(canvas, r, 1, action ? p.accent : p.border);
        int x = (int)r.x + l->gap;
        int text_y = (int)r.y + (int)((r.height - 7 * l->font) / 2);
        int available = (int)r.width - 2 * l->gap;
        // Without a keyboard, a tap on the name or the seed throws the dice again.
        bool making = t->panel == PANEL_WORLDS
            || (t->panel == PANEL_YOUR_WORLDS && rows[i].logical == ROW_YOUR_NEW)
            || (t->panel == PANEL_MAKE && !action);
        if (opens || graphics || making) {
            char plain[96];
            if (t->panel == PANEL_GRAPHICS && rows[i].logical == ROW_NORDIC)
                snprintf(plain, sizeof(plain), "%s", disabled ? "OFF" : "ADJUST");
            else if (graphics)
                snprintf(plain, sizeof(plain), "%s", resolutions[s->resolution]);
            else
                touch_plain_value(value, plain, sizeof(plain));
            int chevron_x = (int)(r.x + r.width - l->gap - l->font * 4);
            int value_width = touch_text_width_c(canvas, true, plain, l->small);
            int label_width = touch_text_width_c(canvas, false, label, l->font);
            if (label_width + value_width + l->font * 8 > available) {
                touch_text_c(canvas, true, label, x, text_y, l->small, ink);
                touch_text_right_c(
                    canvas, true, plain, chevron_x - l->gap, text_y, l->small, fade_c(ink, .85f));
            } else {
                touch_text_c(canvas, false, label, x, text_y, l->font, ink);
                touch_text_right_c(
                    canvas, true, plain, chevron_x - l->gap, text_y, l->small, fade_c(ink, .85f));
            }
            if (!disabled)
                touch_chevron_right(
                    canvas, chevron_x, (int)(r.y + r.height / 2), touch_chevron_size(l), p.hint);
        } else {
            const char *shown = touch_fit_c(canvas, false, label, l->font, available);
            touch_text_c(canvas, false, shown, x, text_y, l->font, ink);
        }
    }
}

// Whether YOUR WORLDS takes more than one page of a touch sheet, each ending in MORE.
static bool long_worlds(const BoatTitleSettings *s) { return mine_count(s) > TOUCH_PLACES + 1; }

static bool touch_more(const BoatTitleSettings *s, int panel, int row, int index, int count)
{
    return panel == PANEL_YOUR_WORLDS && row == ROW_YOUR_WORLD && long_worlds(s)
        && index == count - 1;
}

static int touch_option_count(const Title *t, const BoatTitleSettings *s, int panel, int row)
{
    if (panel == PANEL_YOUR_WORLDS) {
        if (row == ROW_YOUR_WORLD) {
            int left = (int)mine_count(s);
            if (!long_worlds(s))
                return left;
            left -= t->sheet_page * TOUCH_PLACES;
            return (left < TOUCH_PLACES ? left : TOUCH_PLACES) + 1;
        }
        return 0;
    }
    if (panel == PANEL_OTHER) {
        if (row == ROW_OTHER_PLACE)
            return BOAT_LOCATION_COUNT + 1;
        if (row == ROW_OTHER_CONTENT)
            return (int)content_count();
        if (row == ROW_OTHER_WATER)
            return 2;
        if (row == ROW_OTHER_BOAT)
            return BOAT_SKIN_COUNT;
        return 0;
    }
    if (panel == PANEL_SETTINGS) {
        if (row == ROW_MUSIC)
            return BOAT_MUSIC_COUNT;
        return 0;
    }
    if (panel == PANEL_NORDIC)
        return NORDIC_CHOICES;
    if (panel == PANEL_MAKE)
        return MAKE_CHOICES;
    if (panel == PANEL_GRAPHICS)
        return graphics_count(s, row);
    if (panel == PANEL_JOIN) {
        if (row == ROW_PUBLIC_SERVER)
            return wake_servers_count();
        if (row == ROW_LAN)
            return (int)t->found.count;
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
    if (panel == PANEL_YOUR_WORLDS) {
        if (row == ROW_YOUR_WORLD) {
            int index = (int)mine_pos(s, t->worlds_pick) - t->sheet_page * TOUCH_PLACES;
            return long_worlds(s) && index >= TOUCH_PLACES ? -1 : index;
        }
    } else if (panel == PANEL_OTHER) {
        if (row == ROW_OTHER_PLACE)
            return (int)t->other_location;
        if (row == ROW_OTHER_CONTENT)
            return (int)s->outer_content;
        if (row == ROW_OTHER_WATER)
            return s->waves ? 0 : 1;
        if (row == ROW_OTHER_BOAT)
            return (int)s->skin;
    } else if (panel == PANEL_SETTINGS) {
        if (row == ROW_MUSIC)
            return (int)s->soundtrack;
    } else if (panel == PANEL_GRAPHICS) {
        return graphics_current(s, row);
    } else if (panel == PANEL_NORDIC) {
        return s->nordic.value[row];
    } else if (panel == PANEL_MAKE) {
        return row == ROW_MAKE_MOUNTAINS ? t->mountains : t->villages;
    } else if (panel == PANEL_JOIN) {
        if (row == ROW_PUBLIC_SERVER)
            return (int)t->public_shown;
        if (row == ROW_LAN)
            return (int)t->shown;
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
    out[0] = 0;
    if (panel == PANEL_YOUR_WORLDS) {
        if (touch_more(s, panel, row, index, touch_option_count(t, s, panel, row)))
            snprintf(out, size, "MORE");
        else if (row == ROW_YOUR_WORLD) {
            unsigned wi = mine_at(s, (unsigned)(t->sheet_page * TOUCH_PLACES + index));
            snprintf(out, size, "%s", s->worlds->worlds[wi].title);
        }
        return;
    }
    if (panel == PANEL_OTHER) {
        if (row == ROW_OTHER_PLACE)
            snprintf(out, size, "%s", place_title(s, (unsigned)index));
        else if (row == ROW_OTHER_CONTENT)
            snprintf(out, size, "%s", outer_contents[index].label);
        else if (row == ROW_OTHER_WATER)
            snprintf(out, size, "%s", index == 0 ? "ON" : "OFF");
        else if (row == ROW_OTHER_BOAT) {
            char name[32];
            upper(name, sizeof(name), boat_skin_name(index));
            snprintf(out, size, "%s", name);
        }
        return;
    }
    if (panel == PANEL_SETTINGS) {
        if (row == ROW_MUSIC)
            snprintf(out, size, "%s", boat_music(index)->label);
        return;
    }
    if (panel == PANEL_MAKE) {
        snprintf(out, size, "%s",
            row == ROW_MAKE_MOUNTAINS ? mountain_names[index] : village_names[index]);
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
        } else if (row == ROW_LAN) {
            boat_net_lan_endpoint(&t->found.rooms[index], name, sizeof(name));
            if (t->found.rooms[index].name[0])
                snprintf(name, sizeof(name), "%s", t->found.rooms[index].name);
            upper(out, size, name);
        }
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
        s->location = BOAT_LOCATION_OUTER;
        s->work_new = action == BOAT_SAVE_START_NEW;
        *choice = BOAT_TITLE_SINGLE;
        *chosen = true;
    } else if (action == BOAT_SAVE_DELETE_FILE) {
        bool ok = wake_work_title_delete(&t->slot);
        other_refresh(t, s);
        snprintf(s->message, sizeof(s->message), "%s",
            ok ? "SAVE DELETED" : "COULD NOT DELETE THE SAVE");
    }
}

static void touch_option_apply(Title *t, BoatTitleSettings *s, int panel, int row, int index,
    BoatTitleChoice *choice, bool *chosen)
{
    if (panel == PANEL_YOUR_WORLDS) {
        if (row == ROW_YOUR_WORLD) {
            t->worlds_pick = mine_at(s, (unsigned)(t->sheet_page * TOUCH_PLACES + index));
            s->location = BOAT_LOCATION_COUNT + 1 + t->worlds_pick;
            worlds_refresh(t, s);
        }
    } else if (panel == PANEL_OTHER) {
        if (row == ROW_OTHER_PLACE) {
            t->other_location = (unsigned)index;
            t->other_dirty = true;
            s->location = t->other_location;
            other_refresh(t, s);
        } else if (row == ROW_OTHER_CONTENT) {
            s->outer_content = (unsigned)index;
            other_refresh(t, s);
        } else if (row == ROW_OTHER_WATER)
            s->waves = index == 0;
        else if (row == ROW_OTHER_BOAT)
            s->skin = (unsigned)index;
    } else if (panel == PANEL_SETTINGS) {
        if (row == ROW_MUSIC)
            s->soundtrack = (unsigned)index;
    } else if (panel == PANEL_GRAPHICS) {
        graphics_apply(s, row, index);
    } else if (panel == PANEL_NORDIC) {
        s->nordic.value[row] = index;
    } else if (panel == PANEL_MAKE) {
        *(row == ROW_MAKE_MOUNTAINS ? &t->mountains : &t->villages) = index;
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
        } else if (row == ROW_LAN) {
            boat_net_lan_endpoint(&t->found.rooms[index], s->address, sizeof(s->address));
            t->shown = (unsigned)index;
            *choice = BOAT_TITLE_JOIN;
            *chosen = true;
        }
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
    t->sheet_page = 0;
    if (t->panel == PANEL_YOUR_WORLDS && row == ROW_YOUR_WORLD && long_worlds(s))
        t->sheet_page = (int)mine_pos(s, t->worlds_pick) / TOUCH_PLACES;
    if (t->panel == PANEL_HALVFEM && row == ROW_HALVFEM_RESET) {
        t->sheet = SHEET_RESET_HALVFEM;
        t->sheet_panel = t->panel;
        t->sheet_row = row;
        return;
    }
    if (t->panel == PANEL_YOUR_WORLDS && row == ROW_YOUR_DELETE) {
        t->sheet = SHEET_DELETE;
        t->sheet_panel = t->panel;
        t->sheet_row = row;
        return;
    }
    if (t->panel == PANEL_OTHER && row == ROW_OTHER_SAVE) {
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
    if (t->sheet == SHEET_LEAVE || t->sheet == SHEET_DELETE || t->sheet == SHEET_RESET_HALVFEM)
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
    if (t->sheet == SHEET_LEAVE || t->sheet == SHEET_DELETE || t->sheet == SHEET_RESET_HALVFEM) {
        snprintf(out, size, "%s",
            index                                 ? "CANCEL"
                : t->sheet == SHEET_LEAVE         ? "LEAVE"
                : t->sheet == SHEET_RESET_HALVFEM ? "RESET"
                                                  : "DELETE");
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
    if (t->sheet == SHEET_DELETE)
        return "DELETE WORLD?";
    if (t->sheet == SHEET_RESET_HALVFEM)
        return "RESET HALVFEM?";
    if (t->sheet == SHEET_SAVE)
        return t->save.confirming
            ? (t->save.pending == BOAT_SAVE_DELETE_FILE ? "DELETE SAVE?" : "START OVER?")
            : "SAVE";
    const char *label = "CHOOSE";
    if (t->panel == PANEL_GRAPHICS)
        label = graphics_labels[t->sheet_row];
    else if (t->panel == PANEL_NORDIC)
        label = nordic[t->sheet_row].label;
    else if (t->panel == PANEL_MAKE)
        label = t->sheet_row == ROW_MAKE_MOUNTAINS ? "MOUNTAINS" : "VILLAGES";
    else if (t->panel == PANEL_SETTINGS)
        label = "SOUNDTRACK";
    else if (t->panel == PANEL_YOUR_WORLDS && t->sheet_row == ROW_YOUR_WORLD)
        label = "YOUR WORLDS";
    else if (t->panel == PANEL_OTHER && t->sheet_row == ROW_OTHER_PLACE)
        label = "PLACE";
    else if (t->panel == PANEL_OTHER && t->sheet_row == ROW_OTHER_CONTENT)
        label = "CONTENT";
    else if (t->panel == PANEL_OTHER && t->sheet_row == ROW_OTHER_WATER)
        label = "WAVES";
    else if (t->panel == PANEL_OTHER && t->sheet_row == ROW_OTHER_BOAT)
        label = "BOAT";
    else if (t->panel == PANEL_JOIN && t->sheet_row == ROW_PUBLIC_SERVER)
        label = "SERVER";
    else if (t->panel == PANEL_JOIN && t->sheet_row == ROW_LAN)
        label = "LAN";
    else if (t->panel == PANEL_HOST && t->sheet_row == ROW_MODE)
        label = "MODE";
    else if (t->panel == PANEL_HOST && t->sheet_row == ROW_PLACE)
        label = "PLACE";
    else if (t->panel == PANEL_HOST && t->sheet_row == ROW_WATER)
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
    if (t->sheet == SHEET_DELETE) {
        t->sheet = SHEET_NONE;
        if (index == 0) {
            if (picked_world(t, s))
                s->location = BOAT_LOCATION_COUNT + 1 + t->worlds_pick;
            boat_title_delete_world(s);
            worlds_refresh(t, s);
        }
        return;
    }
    if (t->sheet == SHEET_RESET_HALVFEM) {
        t->sheet = SHEET_NONE;
        if (index == 0) {
            bool ok = halvfem_reset_save(s);
            t->halvfem_has_save = halvfem_has_save(s);
            snprintf(s->message, sizeof(s->message), "%s",
                ok ? "HALVFEM PROGRESS RESET" : "COULD NOT RESET HALVFEM");
            char data[1024];
            wake_title_view_refresh_scene(
                t->view, title_data_dir(s, data, sizeof(data)) ? data : NULL);
        }
        return;
    }
    int panel = t->sheet_panel, row = t->sheet_row;
    if (touch_more(s, panel, row, index, touch_option_count(t, s, panel, row))) {
        int pages = ((int)mine_count(s) + TOUCH_PLACES - 1) / TOUCH_PLACES;
        t->sheet_page = (t->sheet_page + 1) % pages;
        return;
    }
    t->sheet = SHEET_NONE;
    touch_option_apply(t, s, panel, row, index, choice, chosen);
}

static void touch_draw_sheet(
    BoatUiCanvas *canvas, const Title *t, const BoatTitleSettings *s, const TouchLayout *l)
{
    BoatUiThemePalette p = boat_ui_theme_palette();
    BoatColor cover = p.shadow;
    cover.a = 255; // A chooser is a foreground surface, not a veil over another title.
    boat_ui_canvas_fill_rect_i(canvas, 0, 0, t->width, t->height, cover);
    BoatRect back;
    touch_draw_header(canvas, t, l, touch_sheet_title(t, s), &back);
    const char *note = NULL;
    char work_text[160];
    if (t->sheet == SHEET_SAVE) {
        note = work_hint(t, work_text, sizeof(work_text));
    } else if (t->sheet == SHEET_LEAVE) {
        note = "YOUR PROGRESS IS SAVED";
    } else if (t->sheet == SHEET_DELETE) {
        const WakeWorld *w = picked_world(t, s);
        note = w ? w->title : boat_title_place(s);
    } else if (t->sheet == SHEET_RESET_HALVFEM) {
        note = "CLEARS FAVOURS, CHART AND SAVED MOORING";
    }
    if (note)
        touch_draw_message(canvas, t, l, note);
    int count = touch_sheet_count(t, s);
    int current = touch_sheet_current(t, s);
    bool grid = count > 8;
    for (int i = 0; i < count; ++i) {
        BoatRect r = touch_row_bounds(t, l, i, count);
        char label[96];
        touch_sheet_label(t, s, i, label, sizeof(label));
        bool picked = i == current;
        boat_ui_canvas_fill_rect(canvas, r, picked ? p.selected : p.panel);
        boat_ui_canvas_stroke_rect(canvas, r, 1, picked ? p.accent : p.border);
        BoatColor ink = picked ? p.selected_text : p.text;
        int available = (int)r.width - l->gap;
        bool use_small = false;
        int scale = l->font;
        if (touch_text_width_c(canvas, use_small, label, scale) > available) {
            use_small = true;
            scale = l->small;
        }
        const char *shown = touch_fit_c(canvas, use_small, label, scale, available);
        int width = touch_text_width_c(canvas, use_small, shown, scale);
        int y = (int)r.y + (int)((r.height - 7 * scale) / 2);
        if (grid)
            touch_text_c(
                canvas, use_small, shown, (int)(r.x + (r.width - width) / 2), y, scale, ink);
        else
            touch_text_c(canvas, use_small, shown, (int)r.x + l->gap, y, scale, ink);
    }
}

static void touch_draw_credits(BoatUiCanvas *canvas, const Title *t, const TouchLayout *l)
{
    BoatUiThemePalette p = boat_ui_theme_palette();
    static const char *const lines[] = { "THANKS TO", "erik", "bjoto", "w", "", "", "FONTS",
        "Daniel Linssen", "m5x7 / m3x6", "", "", "MUSIC", "Fjords by Pip Malt", "CC BY", "", "",
        "MAP DATA", "OpenStreetMap contributors", "ODbL 1.0", "", "", "LIBRARIES", "SDL3", "SunVox",
        "ENet", "libcurl", "", "", "A PROTEUS GAME" };
    boat_ui_canvas_fill_rect_i(canvas, 0, 0, t->width, t->height, fade_c(p.shadow, .62f));
    BoatRect back;
    touch_draw_header(canvas, t, l, "CREDITS", &back);
    int top = l->margin + l->row + l->gap, bottom = t->height - l->margin;
    int line_height = 14 * l->small;
    int total = (int)(sizeof(lines) / sizeof(lines[0])) * line_height + 4 * line_height;
    int offset = (int)fmod((t->time - t->credits_started) * 10, (double)total);
    boat_ui_canvas_begin_scissor(
        canvas, (BoatRect) { 0, (float)top, (float)t->width, (float)(bottom - top) });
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
            int width = touch_text_width_c(canvas, false, lines[i], l->font);
            touch_text_c(canvas, false, lines[i], (t->width - width) / 2, y, l->font,
                heading ? p.selected : p.text);
        }
    boat_ui_canvas_end_scissor(canvas);
}

static void draw_touch_ui_canvas(
    BoatUiCanvas *canvas, const Title *t, const BoatTitleSettings *s, const char *status)
{
    TouchLayout l = touch_metrics(t);
    touch_backdrop(canvas, t, &l);
    if (t->panel == PANEL_MAIN)
        touch_logo(canvas, t, &l);
    if (t->panel == PANEL_CREDITS)
        touch_draw_credits(canvas, t, &l);
    else if (t->panel == PANEL_MAIN)
        touch_draw_main(canvas, t, s, &l);
    else
        touch_draw_panel(canvas, t, s, &l);
    if (t->sheet != SHEET_NONE) {
        touch_draw_sheet(canvas, t, s, &l);
    }
    if (status) {
        BoatUiThemePalette p = boat_ui_theme_palette();
        const char *shown = touch_fit_c(canvas, false, status, l.font, t->width - 2 * l.margin);
        int width = touch_text_width_c(canvas, false, shown, l.font);
        int x = (t->width - width) / 2, y = t->height / 2;
        boat_ui_canvas_fill_rect_i(
            canvas, x - l.row / 2, y - l.row / 2, width + l.row, l.row * 2, p.shadow);
        boat_ui_canvas_stroke_rect(canvas,
            (BoatRect) { (float)(x - l.row / 2), (float)(y - l.row / 2), (float)(width + l.row),
                (float)(l.row * 2) },
            1, p.edge);
        touch_text_c(canvas, false, shown, x, y, l.font, p.selected);
    } else if ((t->panel == PANEL_GRAPHICS || t->panel == PANEL_NORDIC) && t->sheet == SHEET_NONE) {
        int count = row_count(t) - 1;
        BoatRect last = touch_row_bounds(t, &l, count - 1, count);
        int y = t->height - l.margin - 2 * (8 * l.small + 2);
        if (y >= last.y + last.height + l.gap)
            touch_draw_message_at(canvas, t, &l,
                t->panel == PANEL_NORDIC ? nordic_hint(t->selected) : graphics_hint(s, t->selected),
                y);
    } else if (s->message[0] && t->sheet == SHEET_NONE) {
        if (t->panel == PANEL_MAIN) {
            BoatRect first = touch_main_bounds(t, &l, TOUCH_PLAY);
            int y = (int)first.y - 2 * (8 * l.small + 2) - l.gap;
            if (y < l.margin)
                y = t->height / 2; // Landscape has no room above the list; use a toast.
            touch_draw_message_at(canvas, t, &l, s->message, y);
        } else {
            touch_draw_message(canvas, t, &l, s->message);
        }
    }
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
    } else if (t->panel == PANEL_OTHER) {
        boat_save_row_cancel(&t->save);
        boat_title_save(s);
        t->panel = PANEL_WORLDS;
        worlds_refresh(t, s);
    } else if (t->panel == PANEL_HALVFEM) {
        t->panel = PANEL_WORLDS;
        worlds_refresh(t, s);
    } else if (t->panel == PANEL_YOUR_WORLDS) {
        boat_title_save(s);
        t->panel = PANEL_WORLDS;
        worlds_refresh(t, s);
    } else if (t->panel == PANEL_WORLDS) {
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
    } else if (t->panel == PANEL_MAKE) {
        t->panel = PANEL_YOUR_WORLDS;
        worlds_refresh(t, s);
    }
}

static void touch_activate_main(
    Title *t, BoatTitleSettings *s, int row, BoatTitleChoice *choice, bool *chosen)
{
    s->message[0] = 0;
    if (row == TOUCH_PLAY) {
        if (s->location == BOAT_LOCATION_OUTER
            && s->outer_content == BOAT_TITLE_OUTER_WORKING_HARBOUR) {
            t->other_location = BOAT_LOCATION_OUTER;
            other_refresh(t, s);
            BoatSaveAction action = boat_save_row_start(&t->save);
            if (t->save.confirming) {
                t->panel = PANEL_OTHER;
                t->sheet = SHEET_SAVE;
                t->sheet_panel = PANEL_OTHER;
                t->sheet_row = ROW_OTHER_SAVE;
                return;
            }
            touch_finish_save(t, s, action, choice, chosen);
            return;
        }
        *choice = BOAT_TITLE_SINGLE;
        *chosen = true;
    } else if (row == TOUCH_SETUP) {
        t->panel = PANEL_WORLDS;
        boat_title_list_worlds(s); // One may have been made since.
        worlds_refresh(t, s);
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
    if (t->panel == PANEL_SETTINGS && row.logical == ROW_GRAPHICS) {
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
    if (t->panel == PANEL_WORLDS && row.logical == ROW_WORLDS_HALVFEM) {
        if (t->halvfem_has_save) {
            open_halvfem(t, s);
        } else {
            boat_title_select_world(s, "lofoten");
            *choice = BOAT_TITLE_SINGLE;
            *chosen = true;
        }
        return;
    }
    if (t->panel == PANEL_HALVFEM && row.logical == ROW_HALVFEM_SAIL) {
        boat_title_select_world(s, "lofoten");
        *choice = BOAT_TITLE_SINGLE;
        *chosen = true;
        return;
    }
    if (t->panel == PANEL_WORLDS && row.logical == ROW_WORLDS_YOUR) {
        open_your_worlds(t, s);
        return;
    }
    if (t->panel == PANEL_WORLDS && row.logical == ROW_WORLDS_OTHER) {
        open_other(t, s);
        return;
    }
    if (t->panel == PANEL_YOUR_WORLDS && row.logical == ROW_YOUR_SAIL) {
        if (picked_world(t, s)) {
            s->location = BOAT_LOCATION_COUNT + 1 + t->worlds_pick;
            *choice = BOAT_TITLE_SINGLE;
            *chosen = true;
        }
        return;
    }
    if (t->panel == PANEL_YOUR_WORLDS && row.logical == ROW_YOUR_NEW) {
        open_make(t, s);
        return;
    }
    if (t->panel == PANEL_MAKE && row.logical <= ROW_MAKE_SEED) {
        t->named = false;
        roll_seed(t, s);
        return;
    }
    if (t->panel == PANEL_MAKE && row.logical == ROW_MAKE_START) {
        start_make(t, s);
        return;
    }
    if (touch_opens_sheet(t->panel, row.logical)) {
        touch_open_sheet(t, s, row.logical);
        return;
    }
    if (t->panel == PANEL_OTHER) {
        if (row.logical == ROW_OTHER_START) {
            s->location = t->other_location;
            if (t->solo_save) {
                BoatSaveAction action = boat_save_row_start(&t->save);
                if (t->save.confirming) {
                    t->sheet = SHEET_SAVE;
                    t->sheet_panel = PANEL_OTHER;
                    t->sheet_row = ROW_OTHER_SAVE;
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
    BoatScreenMetrics layout = boat_screen_metrics(
        BOAT_RESOLUTION_LOW, t->width, t->height, t->window->width, t->window->height);
    BoatVec2 point = { (input->pointer.x - layout.destination.x) / layout.scale,
        (input->pointer.y - layout.destination.y) / layout.scale };
    TouchLayout l = touch_metrics(t);
    if (t->sheet != SHEET_NONE) {
        BoatRect back = { l.margin, l.margin, l.row, l.row };
        if (boat_rect_contains(back, point)) {
            if (t->sheet == SHEET_SAVE)
                boat_save_row_cancel(&t->save);
            t->sheet = SHEET_NONE;
            return;
        }
        int count = touch_sheet_count(t, s);
        for (int i = 0; i < count; ++i)
            if (boat_rect_contains(touch_row_bounds(t, &l, i, count), point)) {
                touch_apply_sheet(t, s, i, choice, chosen);
                return;
            }
        return;
    }
    if (t->panel == PANEL_MAIN) {
        for (int row = 0; row < TOUCH_MAIN_ROWS; ++row)
            if (boat_rect_contains(touch_main_bounds(t, &l, row), point)) {
                touch_activate_main(t, s, row, choice, chosen);
                return;
            }
        return;
    }
    BoatRect back = { l.margin, l.margin, l.row, l.row };
    if (boat_rect_contains(back, point)) {
        touch_back(t, s, choice, chosen);
        return;
    }
    TouchRow rows[TOUCH_OPTION_MAX];
    int count = touch_panel_rows(t, rows, TOUCH_OPTION_MAX);
    bool sticky_last = count > 0 && touch_action_row(t->panel, rows[count - 1].logical);
    for (int i = 0; i < count; ++i)
        if (boat_rect_contains(touch_panel_bounds(t, &l, i, count, sticky_last), point)) {
            touch_activate_panel(t, s, rows[i], choice, chosen);
            return;
        }
}

static void draw_ui_canvas(
    BoatUiCanvas *canvas, const Title *t, const BoatTitleSettings *s, const char *status)
{
    draw_logo(canvas, t);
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

// The film has a grid of its own, as large as whole pixels allow.
static void draw_making(BoatUiCanvas *canvas, Title *t)
{
    const bool tall = canvas->width < canvas->height;
    const int across = canvas->width / (tall ? HEIGHT * 4 / 5 : WIDTH);
    const int down = canvas->height / (tall ? WIDTH : HEIGHT);
    const int least = across < down ? across : down, zoom = least < 1 ? 1 : least;
    BoatUiCanvas view = boat_ui_canvas_view(canvas, 0, 0, (float)zoom);
    const char *help = t->stopping ? "LETTING IT SINK ..."
        : t->kept && t->touch      ? "TAP HERE TO STAY ASHORE"
        : t->kept                  ? "ENTER: SET SAIL    ESC: STAY ASHORE"
        : t->touch                 ? "TAP HERE TO GIVE UP"
                                   : "ENTER: HURRY    ESC: GIVE UP";
    wake_film_draw(t->film, &view, canvas->width / zoom, canvas->height / zoom, help);
}

static void draw_picture(BoatUiCanvas *canvas, const WakeTitleArt *art, void *context)
{
    const TitlePicture *picture = context;
    Title *t = picture->title;
    t->art = *art;
    if (t->film) {
        draw_making(canvas, t);
        return;
    }
    if (t->touch) {
        draw_touch_ui_canvas(canvas, t, picture->settings, picture->status);
        return;
    }
    if (!wake_title_view_has_live_backdrop(t->view) && t->resolution == BOAT_RESOLUTION_LOW)
        boat_ui_canvas_draw_texture(canvas, art->backdrop,
            (BoatRect) { 0, 0, (float)art->backdrop.width, (float)art->backdrop.height },
            (BoatRect) { 0, 0, WIDTH, HEIGHT }, rgb(255, 255, 255), false);
    draw_ui_canvas(canvas, t, picture->settings, picture->status);
}

// The menu's canvas, placed as LAYOUT says. High resolution or a live 3D backdrop puts the
// transparent menu canvas over the backdrop.
static WakeTitleFrame title_frame(const Title *t, const BoatTitleSettings *s, BoatRect destination)
{
    _Static_assert(NORDIC_ROWS == 5, "WakeTitleScene.nordic must match NORDIC_ROWS");
    bool live = wake_title_view_has_live_backdrop(t->view);
    bool desktop_live = !t->touch && !t->film;
    WakeTitleFrame frame = {
        .width = t->width * t->ui_scale,
        .height = t->height * t->ui_scale,
        .destination = destination,
        .layered = desktop_live && (live || t->resolution != BOAT_RESOLUTION_LOW),
        .scene = {
            .resolution = s->resolution,
            .smooth_edges = s->smooth_edges,
            .classic_water = s->classic_water,
            .lighting = s->lighting,
            .time = t->time,
            .active = desktop_live,
        },
    };
    for (int i = 0; i < NORDIC_ROWS; ++i)
        frame.scene.nordic[i] = s->nordic.value[i];
    return frame;
}

static int scale(const WakeWindow *window)
{
    int x = window->width / WIDTH, y = window->height / HEIGHT;
    return x < y ? (x < 1 ? 1 : x) : (y < 1 ? 1 : y);
}

// Draw the title, wait for its turn and show it. False when the window can no longer be drawn.
static bool show(Title *t, const BoatTitleSettings *s, const char *status)
{
    BoatScreenMetrics layout = boat_screen_metrics(t->touch ? BOAT_RESOLUTION_LOW : t->resolution,
        t->width, t->height, t->window->width, t->window->height);
    WakeTitleFrame frame = title_frame(t, s, layout.destination);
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

static bool open_title(
    Title *t, const BoatTitleSettings *s, bool touch, WakeSdlHost *host, bool use_default_data_dir)
{
    *t = (Title) { .touch = touch, .width = WIDTH, .height = HEIGHT };
    title_set_resolution(t, s->resolution);
    char default_data[1024] = "";
    const char *data_dir = s->data_dir;
    if (!data_dir && use_default_data_dir
        && boat_replay_data_directory(default_data, sizeof(default_data)))
        data_dir = default_data;
    t->view = wake_title_view_open(host, data_dir);
    return t->view != NULL;
}

static void close_title(Title *t)
{
    stop_search(t);
    end_making(t);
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

// A world's name as the title draws it: capitals, digits and single spaces.
static void world_letters(char *name)
{
    char *out = name;
    for (const char *c = name; *c; ++c)
        if (isalnum((unsigned char)*c) || (*c == ' ' && out > name && out[-1] != ' '))
            *out++ = (char)toupper((unsigned char)*c);
    *out = 0;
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

// --- Making a world ------------------------------------------------------------------------------

static void end_making(Title *t)
{
    wake_world_job_close(t->job);
    wake_film_close(t->film);
    t->job = NULL;
    t->film = NULL;
}

// Another seed, and the name that goes with it unless the player gave one.
static void set_seed(Title *t, const BoatTitleSettings *s, uint32_t seed)
{
    char folder[1024];
    t->seed = seed < 1 ? SEEDS : seed > SEEDS ? 1 : seed;
    snprintf(t->seed_text, sizeof(t->seed_text), "%u", (unsigned)t->seed);
    if (!t->named && made_folder(s, folder, sizeof(folder)))
        boat_made_worlds_suggest(folder, t->seed, t->make_name);
}

static void roll_seed(Title *t, const BoatTitleSettings *s)
{
    uint32_t mix = (uint32_t)time(NULL) ^ (uint32_t)(wake_app_now() * 1e6) ^ t->seed * 7919u;
    mix = (mix ^ mix >> 16) * 0x45d9f3bu;
    set_seed(t, s, 1 + (mix ^ mix >> 16) % SEEDS);
}

static void open_make(Title *t, const BoatTitleSettings *s)
{
    if (!t->seed) {
        t->mountains = STYLE_HIGH_MOUNTAINS;
        t->villages = STYLE_SOME_VILLAGES;
    }
    t->named = false;
    roll_seed(t, s);
    t->panel = PANEL_MAKE;
    t->selected = ROW_MAKE_START;
}

// What would keep the world from being stored is found out before it is made.
static bool start_make(Title *t, BoatTitleSettings *s)
{
    char folder[1024], id[BOAT_MADE_NAME];
    BoatMadeWorld worlds[BOAT_MADE_WORLDS];
    const char *problem = NULL;
    if (!s->worlds || !made_folder(s, folder, sizeof(folder)))
        problem = "THERE IS NOWHERE TO KEEP A WORLD";
    else if (!boat_made_worlds_id(t->make_name, id))
        problem = "A NAME HAS LETTERS, DIGITS AND SINGLE SPACES";
    const unsigned count = problem ? 0 : boat_made_worlds_list(folder, worlds, BOAT_MADE_WORLDS);
    if (count >= BOAT_MADE_WORLDS)
        problem = "NO ROOM FOR MORE WORLDS; DELETE ONE FIRST";
    for (unsigned i = 0; i < count && !problem; ++i)
        if (!strcmp(worlds[i].id, id))
            problem = "ANOTHER WORLD HAS THAT NAME";
    if (!problem) {
        t->kept = t->stopping = false;
        t->film = wake_film_open(t->make_name, t->seed);
        t->job = t->film ? wake_world_job_start(
                               t->seed, (StyleMountains)t->mountains, (StyleVillages)t->villages)
                         : NULL;
        if (!t->job) {
            end_making(t);
            problem = "COULD NOT START; TOO LITTLE MEMORY";
        }
    }
    snprintf(s->message, sizeof(s->message), "%s", problem ? problem : "");
    return !problem;
}

// Store the finished world and choose it, so that nothing is lost if the window closes now.
static void keep_world(Title *t, BoatTitleSettings *s)
{
    char folder[1024], made[BOAT_MADE_NAME], id[sizeof(s->worlds->worlds[0].id)];
    const void *bytes;
    size_t size;
    const WakeWorldResult result = wake_world_job_result(t->job, &bytes, &size);
    BoatMadeStatus status = BOAT_MADE_FILE;
    if (result == WAKE_WORLD_MADE && made_folder(s, folder, sizeof(folder)))
        status = boat_made_worlds_add(folder, t->make_name, bytes, size);
    if (!status && boat_made_worlds_id(t->make_name, made)) {
        snprintf(id, sizeof(id), "%s%s", WAKE_WORLDS_MADE, made);
        boat_title_list_worlds(s);
        t->kept = boat_title_select_world(s, id);
        boat_title_save(s);
    }
    if (!t->kept)
        snprintf(s->message, sizeof(s->message), "%s",
            result == WAKE_WORLD_NONE         ? "NOTHING CAME OF THIS SEED; TRY ANOTHER"
                : result == WAKE_WORLD_FAILED ? "TOO LITTLE MEMORY TO MAKE A WORLD"
                : status == BOAT_MADE_TAKEN   ? "ANOTHER WORLD HAS THAT NAME"
                : status == BOAT_MADE_FULL    ? "NO ROOM FOR MORE WORLDS; DELETE ONE FIRST"
                                              : "COULD NOT WRITE THE WORLD TO THE DISK");
    wake_world_job_close(t->job);
    t->job = NULL;
    wake_film_finish(t->film, t->kept);
}

// One frame while a world is made. HURRY and BACK are the player's.
static void update_making(Title *t, BoatTitleSettings *s, double seconds, bool hurry, bool back,
    BoatTitleChoice *choice, bool *chosen)
{
    for (WakeShot *shot; t->job && (shot = wake_world_job_shot(t->job));)
        wake_film_add(t->film, shot);
    if (back && t->job) {
        wake_world_job_stop(t->job);
        t->stopping = true;
    }
    if (t->job && wake_world_job_done(t->job)) {
        if (t->stopping) {
            end_making(t); // Even if it was just finished.
            return;
        }
        for (WakeShot *shot; (shot = wake_world_job_shot(t->job));)
            wake_film_add(t->film, shot);
        keep_world(t, s);
        back = false; // It was meant for the work.
    }
    const bool sail = hurry && t->kept && !t->job; // The rest of the film can be skipped.
    if (hurry)
        wake_film_hurry(t->film);
    const bool more = wake_film_step(t->film, seconds < .1 ? seconds : .1) && !sail;
    if (t->job || (more && !back))
        return;
    end_making(t);
    if (!t->kept)
        return;
    if (back) {
        t->panel = PANEL_YOUR_WORLDS;
        worlds_refresh(t, s);
        int idx = your_worlds_index(t, ROW_YOUR_WORLD);
        t->selected = idx >= 0 ? idx : 0;
    } else {
        *choice = BOAT_TITLE_SINGLE;
        *chosen = true;
    }
}

// On the page itself. True when the key was used here.
static bool update_make_page(Title *t, BoatTitleSettings *s, int turn, bool activate)
{
    int *value = t->selected == ROW_MAKE_MOUNTAINS ? &t->mountains
        : t->selected == ROW_MAKE_VILLAGES         ? &t->villages
                                                   : NULL;
    if (value) {
        turn = turn + activate > 1 ? 1 : turn + activate;
        *value = (*value + MAKE_CHOICES + turn) % MAKE_CHOICES;
    } else if (t->selected == ROW_MAKE_SEED && turn)
        set_seed(t, s, t->seed + (uint32_t)turn);
    else if (t->selected == ROW_MAKE_SEED && activate)
        begin_edit(t, t->seed_text);
    else if (t->selected == ROW_MAKE_NAME && activate)
        begin_edit(t, t->make_name);
    else if (t->selected == ROW_MAKE_START && activate)
        start_make(t, s);
    return t->selected != ROW_MAKE_BACK;
}

// What was typed into one of its fields.
static void make_typed(Title *t, const BoatTitleSettings *s, const char *field)
{
    if (field == t->seed_text)
        set_seed(t, s, (uint32_t)strtoul(t->seed_text, NULL, 10));
    else
        t->named = true;
}

// Row controls can consume activation before a panel transition. Back is handled last.
typedef struct {
    bool activate, back;
    BoatSaveAction work_action;
} DesktopAction;

static DesktopAction desktop_navigate(Title *t, BoatTitleSettings *s, const BoatAppInput *in)
{
    DesktopAction state = { .back = in->back, .work_action = BOAT_SAVE_NOTHING };
    int step = 0;
    if (t->editing) {
        char *field = t->editing;
        bool name = field == s->name, seed = field == t->seed_text;
        bool world = field == t->world_name || field == t->make_name;
        edit(t,
            name        ? sizeof(s->name)
                : world ? sizeof(t->world_name)
                : seed  ? sizeof(t->seed_text)
                        : sizeof(s->address),
            name || world);
        if (world)
            world_letters(field);
        if (seed)
            field[strspn(field, "0123456789")] = 0;
        if (in->confirm || state.back) {
            bool kept = finish_edit(t, !state.back);
            if (kept && t->panel == PANEL_JOIN && field == s->address)
                t->selected = ROW_CONNECT;
            if (kept && t->panel == PANEL_MAKE)
                make_typed(t, s, field);
            else if (kept && world) {
                if (picked_world(t, s))
                    s->location = BOAT_LOCATION_COUNT + 1 + t->worlds_pick;
                if (boat_title_rename_world(s, t->world_name))
                    worlds_refresh(t, s);
            }
            state.back = false;
        }
    } else {
        step = (int)in->down - (int)in->up;
        state.activate = in->activate;
        int k = scale(t->window);
        BoatVec2 mouse = in->pointer;
        BoatVec2 point = { (mouse.x - (t->window->width - WIDTH * k) / 2) / k,
            (mouse.y - (t->window->height - HEIGHT * k) / 2) / k };
        BoatVec2 moved = in->pointer_delta;
        for (int i = 0; i < row_count(t); ++i)
            if (boat_rect_contains(row_bounds(t, i), point)) {
                if (moved.x || moved.y)
                    t->selected = i;
                if (in->pointer_pressed) {
                    t->selected = i;
                    state.activate = true;
                }
            }
    }
    if (step) {
        t->selected = (t->selected + step + row_count(t)) % row_count(t);
        t->moved = true;
        s->message[0] = 0;
    }
    // A question is answered on its own row: moving off it withdraws the question.
    if (t->asking
        && !((t->panel == PANEL_YOUR_WORLDS && your_worlds_row(t, t->selected) == ROW_YOUR_DELETE)
            || (t->panel == PANEL_HALVFEM && halvfem_row(t, t->selected) == ROW_HALVFEM_RESET)))
        t->asking = false;
    if (t->save.confirming && t->selected != t->confirm_row)
        boat_save_row_cancel(&t->save);

    return state;
}

static void desktop_search(Title *t, const BoatAppInput *in)
{
    search(t);
    if (t->selected == ROW_PUBLIC_SERVER && wake_servers_count() > 1) {
        int count = wake_servers_count();
        int turn = in->right - in->left;
        t->public_shown = (unsigned)((int)t->public_shown + count + turn) % (unsigned)count;
    }
    if (t->selected == ROW_LAN && t->found.count > 1) {
        int turn = in->right - in->left;
        t->shown = (unsigned)((int)(t->shown + t->found.count) + turn) % t->found.count;
    }
}

static void desktop_worlds_settings(
    Title *t, BoatTitleSettings *s, const BoatAppInput *in, DesktopAction *action)
{
    int sel = worlds_row(t, t->selected);
    int step_turn = in->right - in->left;
    if (sel == ROW_WORLDS_HALVFEM && step_turn > 0 && t->halvfem_has_save) {
        s->message[0] = 0;
        open_halvfem(t, s);
        action->activate = false;
    } else if (sel == ROW_WORLDS_YOUR && step_turn > 0) {
        s->message[0] = 0;
        open_your_worlds(t, s);
        action->activate = false;
    } else if (sel == ROW_WORLDS_OTHER && step_turn > 0) {
        s->message[0] = 0;
        open_other(t, s);
        action->activate = false;
    }
}

static void desktop_halvfem_settings(
    Title *t, BoatTitleSettings *s, const BoatAppInput *in, DesktopAction *action)
{
    int sel = halvfem_row(t, t->selected);
    int step_turn = in->right - in->left;
    if (sel == ROW_HALVFEM_RESET) {
        if (step_turn && t->asking)
            t->yes = !t->yes;
        if (action->activate) {
            s->message[0] = 0;
            if (t->asking && t->yes) {
                bool ok = halvfem_reset_save(s);
                t->asking = false;
                t->halvfem_has_save = halvfem_has_save(s);
                snprintf(s->message, sizeof(s->message), "%s",
                    ok ? "HALVFEM PROGRESS RESET" : "COULD NOT RESET HALVFEM");
                char data[1024];
                wake_title_view_refresh_scene(
                    t->view, title_data_dir(s, data, sizeof(data)) ? data : NULL);
                t->selected = 0;
            } else if (t->asking) {
                t->asking = false;
            } else {
                t->asking = true;
                t->yes = false;
            }
        }
        action->activate = false;
    }
}

static void desktop_your_worlds_settings(
    Title *t, BoatTitleSettings *s, const BoatAppInput *in, DesktopAction *action)
{
    int sel = your_worlds_row(t, t->selected);
    int step_turn = in->right - in->left;
    if (sel == ROW_YOUR_WORLD) {
        int turn = step_turn + action->activate > 1 ? 1 : step_turn + action->activate;
        if (turn && mine_count(s) > 1) {
            int n = (int)mine_count(s);
            int pos = (int)mine_pos(s, t->worlds_pick);
            t->worlds_pick = mine_at(s, (unsigned)((pos + turn + n) % n));
            s->location = BOAT_LOCATION_COUNT + 1 + t->worlds_pick;
            worlds_refresh(t, s);
        }
        action->activate = false;
    } else if (sel == ROW_YOUR_RENAME) {
        if (action->activate) {
            s->message[0] = 0;
            const WakeWorld *w = picked_world(t, s);
            if (w) {
                s->location = BOAT_LOCATION_COUNT + 1 + t->worlds_pick;
                snprintf(t->world_name, sizeof(t->world_name), "%s", w->title);
                begin_edit(t, t->world_name);
            }
        }
        action->activate = false;
    } else if (sel == ROW_YOUR_DELETE) {
        if (step_turn && t->asking)
            t->yes = !t->yes;
        if (action->activate) {
            s->message[0] = 0;
            if (picked_world(t, s))
                s->location = BOAT_LOCATION_COUNT + 1 + t->worlds_pick;
            if (t->asking && t->yes) {
                boat_title_delete_world(s);
                worlds_refresh(t, s);
                int idx = your_worlds_index(t, ROW_YOUR_WORLD);
                t->selected = idx >= 0 ? idx : 0;
            } else if (t->asking) {
                t->asking = false;
            } else {
                t->asking = true;
                t->yes = false;
            }
        }
        action->activate = false;
    } else if (sel == ROW_YOUR_NEW && step_turn > 0) {
        s->message[0] = 0;
        open_make(t, s);
        action->activate = false;
    }
}

static void desktop_other_settings(
    Title *t, BoatTitleSettings *s, const BoatAppInput *in, DesktopAction *action)
{
    int sel = other_row(t, t->selected);
    if (sel <= ROW_OTHER_BOAT) {
        int step_turn = in->right - in->left;
        int turn = step_turn + action->activate > 1 ? 1 : step_turn + action->activate;
        if (sel == ROW_OTHER_PLACE && turn) {
            int count = BOAT_LOCATION_COUNT + 1;
            t->other_location = (unsigned)(((int)t->other_location + turn + count) % count);
            t->other_dirty = true;
            other_refresh(t, s);
        } else if (sel == ROW_OTHER_CONTENT && turn) {
            s->outer_content = (s->outer_content + content_count() + turn) % content_count();
            other_refresh(t, s);
        } else if (sel == ROW_OTHER_SAVE) {
            boat_save_row_turn(&t->save, step_turn);
            if (action->activate)
                action->work_action = boat_save_row_press(&t->save);
        } else if (sel == ROW_OTHER_WATER && turn)
            s->waves = !s->waves;
        else if (sel == ROW_OTHER_BOAT && turn)
            s->skin = (s->skin + BOAT_SKIN_COUNT + turn) % BOAT_SKIN_COUNT;
        action->activate = false;
    }
}

static void desktop_settings(
    Title *t, BoatTitleSettings *s, const BoatAppInput *in, DesktopAction *action)
{
    int turn = (in->right || action->activate) - in->left;
    if (t->panel == PANEL_JOIN && !t->editing)
        desktop_search(t, in);
    else if (t->panel == PANEL_WORLDS && !t->editing)
        desktop_worlds_settings(t, s, in, action);
    else if (t->panel == PANEL_HALVFEM && !t->editing)
        desktop_halvfem_settings(t, s, in, action);
    else if (t->panel == PANEL_YOUR_WORLDS && !t->editing)
        desktop_your_worlds_settings(t, s, in, action);
    else if (t->panel == PANEL_OTHER && !t->editing)
        desktop_other_settings(t, s, in, action);
    else if (t->panel == PANEL_MAKE && !t->editing
        && update_make_page(t, s, in->right - in->left, action->activate))
        action->activate = false;
    else if (t->panel == PANEL_HOST && t->selected <= ROW_WATER) {
        if (t->selected == ROW_MODE)
            s->host_mode = (s->host_mode + BOAT_TITLE_HOST_MODES + turn) % BOAT_TITLE_HOST_MODES;
        else if (t->selected == ROW_PLACE && !fixed_place(s))
            s->host_location
                = (s->host_location + BOAT_LOCATION_OUTER + 1 + turn) % (BOAT_LOCATION_OUTER + 1);
        else if (t->selected == ROW_WATER && turn)
            s->host_waves = !s->host_waves;
        action->activate = false;
    } else if (t->panel == PANEL_NORDIC && t->selected != NORDIC_ROWS) {
        int *value = &s->nordic.value[t->selected];
        *value = (*value + NORDIC_CHOICES + turn) % NORDIC_CHOICES;
        action->activate = false;
    } else if (t->panel == PANEL_GRAPHICS && t->selected == ROW_NORDIC) {
        if (!s->classic_water && (action->activate || in->right)) {
            t->panel = PANEL_NORDIC;
            t->selected = 0;
        }
        action->activate = false;
    } else if (t->panel == PANEL_GRAPHICS && t->selected != ROW_GRAPHICS_BACK) {
        int count = graphics_count(s, t->selected);
        if (count && turn)
            graphics_apply(
                s, t->selected, (graphics_current(s, t->selected) + count + turn) % count);
        action->activate = false;
    } else if (t->panel == PANEL_SETTINGS && !t->editing
        && (t->selected == ROW_MOUSE || t->selected == ROW_MUSIC || t->selected == ROW_LANGUAGE)) {
        if (t->selected == ROW_MUSIC)
            s->soundtrack = (s->soundtrack + BOAT_MUSIC_COUNT + turn) % BOAT_MUSIC_COUNT;
        else if (t->selected == ROW_LANGUAGE)
            s->language = (s->language + WAKE_LANGUAGE_COUNT + turn) % WAKE_LANGUAGE_COUNT;
        else if (t->selected == ROW_MOUSE && turn)
            s->mouse_steering = !s->mouse_steering;
        action->activate = false;
    }
}

static void desktop_activate_join(
    Title *t, BoatTitleSettings *s, DesktopAction *action, BoatTitleChoice *choice, bool *chosen)
{
    if (t->selected == ROW_PUBLIC_SERVER) {
        if (wake_servers_compatible(
                (int)t->public_shown, BOAT_NET_VERSION, BOAT_PHYSICS_REVISION)) {
            wake_servers_text(
                (int)t->public_shown, WAKE_SERVER_ADDRESS, s->address, sizeof(s->address));
            *choice = BOAT_TITLE_JOIN;
            *chosen = true;
        }
    } else if (t->selected == ROW_HOST_ROOM) {
        t->panel = PANEL_HOST;
        t->selected = ROW_START;
    } else if (t->selected == ROW_LAN) {
        if (t->found.count) {
            boat_net_lan_endpoint(&t->found.rooms[t->shown], s->address, sizeof(s->address));
            *choice = BOAT_TITLE_JOIN;
            *chosen = true;
        }
    } else if (t->selected == ROW_JOIN_NAME)
        begin_edit(t, s->name);
    else if (t->selected == ROW_ADDRESS)
        begin_edit(t, s->address);
    else if (t->selected == ROW_CONNECT) {
        *choice = BOAT_TITLE_JOIN;
        *chosen = true;
    } else
        action->back = true;
}

static void desktop_activate(
    Title *t, BoatTitleSettings *s, DesktopAction *action, BoatTitleChoice *choice, bool *chosen)
{
    s->message[0] = 0;
    if (t->panel == PANEL_CREDITS || t->panel == PANEL_GRAPHICS || t->panel == PANEL_NORDIC
        || t->panel == PANEL_MAKE) {
        action->back = true;
    } else if (t->panel == PANEL_SETTINGS && t->selected == ROW_GRAPHICS) {
        open_graphics(t);
    } else if (t->panel == PANEL_SETTINGS) {
        action->back = true;
    } else if (t->panel == PANEL_WORLDS) {
        int sel = worlds_row(t, t->selected);
        if (sel == ROW_WORLDS_HALVFEM) {
            if (t->halvfem_has_save) {
                open_halvfem(t, s);
            } else {
                boat_title_select_world(s, "lofoten");
                *choice = BOAT_TITLE_SINGLE;
                *chosen = true;
            }
        } else if (sel == ROW_WORLDS_YOUR) {
            open_your_worlds(t, s);
        } else if (sel == ROW_WORLDS_OTHER) {
            open_other(t, s);
        } else {
            action->back = true;
        }
    } else if (t->panel == PANEL_HALVFEM) {
        int sel = halvfem_row(t, t->selected);
        if (sel == ROW_HALVFEM_SAIL) {
            boat_title_select_world(s, "lofoten");
            *choice = BOAT_TITLE_SINGLE;
            *chosen = true;
        } else {
            action->back = true;
        }
    } else if (t->panel == PANEL_YOUR_WORLDS) {
        int sel = your_worlds_row(t, t->selected);
        if (sel == ROW_YOUR_SAIL && picked_world(t, s)) {
            s->location = BOAT_LOCATION_COUNT + 1 + t->worlds_pick;
            *choice = BOAT_TITLE_SINGLE;
            *chosen = true;
        } else if (sel == ROW_YOUR_NEW) {
            open_make(t, s);
        } else {
            action->back = true;
        }
    } else if (t->panel == PANEL_OTHER) {
        if (other_row(t, t->selected) == ROW_OTHER_START) {
            s->location = t->other_location;
            if (t->solo_save)
                action->work_action = boat_save_row_start(&t->save);
            else {
                *choice = BOAT_TITLE_SINGLE;
                *chosen = true;
            }
        } else
            action->back = true;
    } else if (t->panel == PANEL_HOST) {
        if (t->selected == ROW_START) {
            *choice = BOAT_TITLE_HOST;
            *chosen = true;
        } else
            action->back = true;
    } else if (t->panel == PANEL_JOIN) {
        desktop_activate_join(t, s, action, choice, chosen);
    } else if (t->selected == ROW_SET_SAIL) {
        if (s->location == BOAT_LOCATION_OUTER
            && s->outer_content == BOAT_TITLE_OUTER_WORKING_HARBOUR) {
            t->other_location = BOAT_LOCATION_OUTER;
            other_refresh(t, s);
            action->work_action = boat_save_row_start(&t->save);
            if (t->save.confirming) {
                t->panel = PANEL_OTHER;
                t->selected = other_index(t, ROW_OTHER_SAVE);
                t->confirm_row = t->selected;
            } else if (action->work_action == BOAT_SAVE_START_CONTINUE
                || action->work_action == BOAT_SAVE_START_NEW) {
                s->work_new = action->work_action == BOAT_SAVE_START_NEW;
                *choice = BOAT_TITLE_SINGLE;
                *chosen = true;
            }
        } else {
            *choice = BOAT_TITLE_SINGLE;
            *chosen = true;
        }
    } else if (t->selected == ROW_WORLDS) {
        t->panel = PANEL_WORLDS;
        boat_title_list_worlds(s);
        worlds_refresh(t, s);
        t->selected = 0;
    } else if (t->selected == ROW_MULTI) {
        t->panel = PANEL_JOIN;
        t->selected = ROW_PUBLIC_SERVER;
        start_search(t);
    } else if (t->selected == ROW_SETTINGS) {
        t->panel = PANEL_SETTINGS;
        t->selected = ROW_MUSIC;
    } else if (t->selected == ROW_CREDITS) {
        t->panel = PANEL_CREDITS;
        t->selected = 0;
        t->credits_started = t->time;
    } else if (t->selected == ROW_EXIT)
        *chosen = true;
}

static void desktop_finish_save(Title *t, BoatTitleSettings *s, const DesktopAction *action,
    BoatTitleChoice *choice, bool *chosen)
{
    // The question shows on the SAVE row, whichever row started it.
    if (t->save.confirming && t->confirm_row != other_index(t, ROW_OTHER_SAVE))
        t->selected = other_index(t, ROW_OTHER_SAVE);
    t->confirm_row = t->selected;
    if (action->work_action == BOAT_SAVE_START_CONTINUE
        || action->work_action == BOAT_SAVE_START_NEW) {
        s->location = t->other_location;
        s->work_new = action->work_action == BOAT_SAVE_START_NEW;
        *choice = BOAT_TITLE_SINGLE;
        *chosen = true;
    } else if (action->work_action == BOAT_SAVE_DELETE_FILE) {
        bool ok = wake_work_title_delete(&t->slot);
        other_refresh(t, s);
        snprintf(s->message, sizeof(s->message), "%s",
            ok ? "SAVE DELETED" : "COULD NOT DELETE THE SAVE");
    } else if (action->activate && t->solo_save && other_row(t, t->selected) == ROW_OTHER_START
        && !t->save.confirming && t->save.mode == BOAT_SAVE_DELETE)
        snprintf(s->message, sizeof(s->message), "CHOOSE CONTINUE OR NEW TO START");
}

static void desktop_back(Title *t, BoatTitleSettings *s, bool *chosen)
{
    if (t->panel == PANEL_OTHER && boat_save_row_cancel(&t->save))
        return; // Escape first withdraws an open question.
    if (t->asking) {
        t->asking = false;
        return;
    }
    if (t->panel == PANEL_NORDIC) {
        close_nordic(t, s);
    } else if (t->panel == PANEL_GRAPHICS) {
        close_graphics(t, s);
    } else if (t->panel == PANEL_OTHER) {
        if (t->other_dirty)
            s->location = t->other_location;
        boat_title_save(s);
        t->panel = PANEL_WORLDS;
        worlds_refresh(t, s);
        t->selected = worlds_index(t, ROW_WORLDS_OTHER);
    } else if (t->panel == PANEL_HALVFEM) {
        t->panel = PANEL_WORLDS;
        worlds_refresh(t, s);
        int idx = worlds_index(t, ROW_WORLDS_HALVFEM);
        t->selected = idx >= 0 ? idx : 0;
    } else if (t->panel == PANEL_YOUR_WORLDS) {
        boat_title_save(s);
        t->panel = PANEL_WORLDS;
        worlds_refresh(t, s);
        t->selected = worlds_index(t, ROW_WORLDS_YOUR);
    } else if (t->panel == PANEL_WORLDS) {
        boat_title_save(s);
        t->panel = PANEL_MAIN;
        t->selected = ROW_WORLDS;
    } else if (t->panel == PANEL_HOST) {
        boat_title_save(s);
        t->panel = PANEL_JOIN;
        t->selected = ROW_HOST_ROOM;
    } else if (t->panel == PANEL_JOIN) {
        boat_title_save(s);
        stop_search(t);
        t->panel = PANEL_MAIN;
        t->selected = ROW_MULTI;
    } else if (t->panel == PANEL_SETTINGS) {
        boat_title_save(s);
        t->panel = PANEL_MAIN;
        t->selected = ROW_SETTINGS;
    } else if (t->panel == PANEL_MAKE) {
        t->panel = PANEL_YOUR_WORLDS;
        worlds_refresh(t, s);
        int idx = your_worlds_index(t, ROW_YOUR_NEW);
        t->selected = idx >= 0 ? idx : 0;
    } else if (t->panel == PANEL_CREDITS) {
        t->panel = PANEL_MAIN;
        t->selected = ROW_CREDITS;
    } else
        *chosen = true;
}

static void desktop_update(
    Title *t, BoatTitleSettings *s, const BoatAppInput *in, BoatTitleChoice *choice, bool *chosen)
{
    DesktopAction action = desktop_navigate(t, s, in);
    desktop_settings(t, s, in, &action);
    title_set_resolution(t, s->resolution);
    if (action.activate)
        desktop_activate(t, s, &action, choice, chosen);
    if (t->panel == PANEL_OTHER)
        desktop_finish_save(t, s, &action, choice, chosen);
    if (action.back)
        desktop_back(t, s, chosen);
}

static bool display_title(Title *t, const BoatTitleSettings *s, BoatTitleChoice choice)
{
    t->window->text_input = t->editing != NULL;
    if (choice == BOAT_TITLE_HOST)
        return show(t, s, "STARTING THE ROOM ...");
    if (choice == BOAT_TITLE_JOIN) {
        char status[128];
        snprintf(status, sizeof(status), "CONNECTING TO %s ...", s->address);
        return show(t, s, status);
    }
    return show(t, s, NULL);
}

BoatTitleChoice boat_title_run(BoatTitleSettings *s, WakeWindow *window, WakeSdlHost *host)
{
    s->handoff = (WakeTitleHandoff) { 0 };
    Title t;
    if (!open_title(&t, s, s->touch, host, true))
        return BOAT_TITLE_EXIT;
    if (host)
        t.tagline = (unsigned)((uint32_t)time(NULL) ^ (uint32_t)(uintptr_t)&t) % TAGLINE_COUNT;
    t.window = window;
    if (t.touch)
        title_size_touch(&t);
    frame_pacer_init_vsync(&t.pacer, window->refresh_rate);
    BoatTitleChoice choice = BOAT_TITLE_EXIT;
    bool chosen = false, was_focused = window->focused;
    while (!chosen && wake_window_begin_frame(window)) {
        if (was_focused && !window->focused)
            boat_title_save(s); // The player may close it from outside, such as a browser's tab.
        was_focused = window->focused;
        t.time += window->frame_time;
        if (t.touch)
            title_size_touch(&t); // A phone may have been turned.
        BoatAppInput in = boat_app_input_sample(&window->input);
        if (t.film) {
            const bool line = t.touch && in.pointer_pressed && in.pointer.y > window->height * .88f;
            update_making(&t, s, window->frame_time, in.activate || (in.pointer_pressed && !line),
                in.back || line, &choice, &chosen);
        } else if (t.touch)
            touch_update(&t, s, &in, &choice, &chosen);
        else
            desktop_update(&t, s, &in, &choice, &chosen);
        if (!display_title(&t, s, choice)) {
            choice = BOAT_TITLE_EXIT;
            break;
        }
    }
    window->text_input = false;
    if (choice == BOAT_TITLE_SINGLE) {
        (void)wake_title_view_handoff(t.view, &s->handoff);
        const WakeWorld *world = boat_title_world(s);
        if (world && !strcmp(world->id, "lofoten"))
            wake_title_view_keep_live(t.view);
    }
    close_title(&t);
    return choice;
}

static void apply_capture_panel(
    Title *t, const BoatTitleSettings *settings, const BoatTitleCapture *cap)
{
    if (!cap)
        return;
    if (cap->make || cap->film) {
        open_make(t, settings);
        set_seed(t, settings, cap->seed ? cap->seed : 5);
    } else if (cap->nordic)
        t->panel = PANEL_NORDIC;
    else if (cap->settings) {
        t->panel = PANEL_SETTINGS;
        t->selected = ROW_LANGUAGE;
    } else if (cap->graphics)
        open_graphics(t);
    else if (cap->solo || cap->ask) {
        const WakeWorld *w = boat_title_world(settings);
        if (w && !strcmp(w->id, "lofoten")) {
            t->panel = PANEL_WORLDS;
            worlds_refresh(t, settings);
            int idx = worlds_index(t, ROW_WORLDS_HALVFEM);
            t->selected = idx >= 0 ? idx : 0;
        } else if (w) {
            t->panel = PANEL_YOUR_WORLDS;
            worlds_refresh(t, settings);
            if (cap->ask && t->worlds_can_manage) {
                t->selected = your_worlds_index(t, ROW_YOUR_DELETE);
                t->asking = !t->touch;
                t->sheet = t->touch ? SHEET_DELETE : SHEET_NONE;
                t->sheet_panel = PANEL_YOUR_WORLDS;
                t->sheet_row = ROW_YOUR_DELETE;
            } else {
                int idx = your_worlds_index(t, ROW_YOUR_WORLD);
                t->selected = idx >= 0 ? idx : 0;
            }
        } else {
            t->panel = PANEL_OTHER;
            t->other_location = settings->location <= BOAT_LOCATION_COUNT ? settings->location
                                                                          : BOAT_LOCATION_OUTER;
            other_refresh(t, settings);
            t->selected = other_index(t, t->solo_save ? ROW_OTHER_SAVE : ROW_OTHER_START);
            for (int i = 0; i < 3 && t->solo_save && (int)t->save.mode != cap->save_mode; ++i)
                boat_save_row_turn(&t->save, 1);
            if (cap->ask && t->save.mode == BOAT_SAVE_DELETE)
                boat_save_row_press(&t->save);
            else if (cap->ask)
                boat_save_row_start(&t->save);
            if (t->touch && t->save.confirming) {
                t->sheet = SHEET_SAVE;
                t->sheet_panel = PANEL_OTHER;
                t->sheet_row = ROW_OTHER_SAVE;
            }
        }
    }
}

// The film of a world as it is TIME seconds in, with all the work done beforehand.
static bool capture_film(Title *t, double time)
{
    t->film = wake_film_open(t->make_name, t->seed);
    t->job
        = wake_world_job_start(t->seed, (StyleMountains)t->mountains, (StyleVillages)t->villages);
    if (!t->film || !t->job)
        return false;
    wake_world_job_wait(t->job);
    for (WakeShot *shot; (shot = wake_world_job_shot(t->job));)
        wake_film_add(t->film, shot);
    const void *bytes;
    size_t size;
    t->kept = wake_world_job_result(t->job, &bytes, &size) == WAKE_WORLD_MADE;
    wake_film_finish(t->film, t->kept);
    for (int frame = 0; frame < (int)(time * 60); ++frame)
        wake_film_step(t->film, 1 / 60.);
    return true;
}

bool boat_title_screenshot(
    const BoatTitleSettings *settings, double time, const char *path, const BoatTitleCapture *cap)
{
    BoatResolution resolution = settings->touch ? BOAT_RESOLUTION_LOW : settings->resolution;
    int width = settings->touch             ? TOUCH_CAPTURE_WIDTH
        : resolution != BOAT_RESOLUTION_LOW ? TITLE_FRAME_WIDTH
                                            : WIDTH;
    int height = settings->touch            ? TOUCH_CAPTURE_HEIGHT
        : resolution != BOAT_RESOLUTION_LOW ? TITLE_FRAME_HEIGHT
                                            : HEIGHT;
    char error[256] = "";
    WakeSdlHost *host = wake_sdl_host_open(width, height, true, error, sizeof(error));
    if (!host) {
        fprintf(stderr, "Cannot open an SDL_GPU device for the title: %s\n", error);
        return false;
    }
    Title t;
    bool ok = open_title(&t, settings, settings->touch, host, false);
    if (ok) {
        if (t.touch) {
            t.width = width;
            t.height = height;
        }
        t.time = time;
        apply_capture_panel(&t, settings, cap);
        WakeTitleFrame frame
            = title_frame(&t, settings, (BoatRect) { 0, 0, (float)width, (float)height });
        frame.target_width = width;
        frame.target_height = height;
        TitlePicture picture = { &t, settings, NULL };
        ok = (!cap || !cap->film || capture_film(&t, time))
            && wake_title_view_capture(t.view, &frame, draw_picture, &picture, path);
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
    boat_title_list_worlds(s);
    char path[4096], line[160];
    FILE *file = settings_path(path, sizeof(path)) ? fopen(path, "r") : NULL;
    if (!file) {
        boat_title_select_world(s, "lofoten");
        return;
    }
    bool has_location = false;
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
        else if (!strcmp(line, "language"))
            wake_language_parse(value, &s->language);
        else if (!strcmp(line, "lighting")) {
            s->lighting = BOAT_TITLE_LIGHTING_DAY;
            for (unsigned i = 0; i < BOAT_TITLE_LIGHTING_COUNT; ++i)
                if (!strcmp(value, boat_title_lighting(i)))
                    s->lighting = i;
        } else if (!strcmp(line, "location")) {
            has_location = true;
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
    if (!has_location)
        boat_title_select_world(s, "lofoten");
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
    fprintf(file, "name=%s\naddress=%s\nskin=%s\nmouse_steering=%s\nsoundtrack=%s\nlanguage=%s\n",
        s->name, s->address, boat_skin_name(s->skin), s->mouse_steering ? "on" : "off",
        boat_music(s->soundtrack)->id, wake_language(s->language)->id);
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
