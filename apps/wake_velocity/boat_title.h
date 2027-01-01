#ifndef BOAT_TITLE_H
#define BOAT_TITLE_H
#include "core/boat_math.h"
#include "platform/boat_image.h"
#include "render/boat_screen_layout.h"
#include "wake_velocity/wake_velocity_worlds.h"
#include "wake_velocity/wake_window.h"

#include <stdbool.h>

typedef struct WakeSdlHost WakeSdlHost;

typedef enum {
    BOAT_FPS_SYNC,
    BOAT_FPS_60,
    BOAT_FPS_120,
    BOAT_FPS_UNCAPPED,
    BOAT_FPS_COUNT
} BoatFps;

bool boat_fps_parse(const char *text, BoatFps *fps);

// Zero selects the original Nordic appearance for every adjustment.
typedef enum {
    NORDIC_REFLECTIONS,
    NORDIC_RIPPLES,
    NORDIC_GLINTS,
    NORDIC_COLOUR,
    NORDIC_STEPPING,
    NORDIC_ROWS
} NordicRow;
typedef struct {
    int value[NORDIC_ROWS];
} BoatNordic;
bool boat_nordic_parse(BoatNordic *settings, const char *option, const char *value);

// Live 3D title camera pose handed to a HALVFEM solo launch for a seamless intro glide.
typedef struct {
    bool valid;
    float camera_heading;
    float distance;
    float height;
    BoatVec2 aside;
    BoatVec2 boat_position;
    float boat_heading;
    double time;
} WakeTitleHandoff;

// Wake Velocity title screen for wake_velocity's no-argument launch. It draws into the already open
// window with its own presentation clock and never touches a boat session.
typedef struct {
    char name[17]; // The multiplayer nick: BOAT_NET_NAME_BYTES.
    char address[64]; // HOST:PORT for MULTIPLAYER.
    // Single-player place: a location, BOAT_LOCATION_COUNT for the basin trial, or
    // BOAT_LOCATION_COUNT + 1 + N for entry N of WORLDS.
    unsigned location;
    WakeWorlds *worlds; // Not remembered: the registry's offers; NULL (defaults) for none.
    bool waves, smooth_edges;
    BoatFps fps; // Native gameplay only. The title always requests display sync.
    bool classic_water; // Otherwise use Nordic where available.
    BoatNordic nordic;
    BoatResolution resolution; // Scene pixels for the title and every launch from it.
    unsigned skin; // Single-player livery; rooms colour boats by slot.
    bool mouse_steering; // Sessions start with captured mouse steering; in-game changes return.
    unsigned soundtrack; // Local music choice (fixed, auto, or off); shared by solo and rooms.
    unsigned language; // Of the villagers: see wake_language.h.
    unsigned lighting; // Fixed local lighting choice, shared by single player and rooms.
    unsigned host_mode; // HOST A ROOM: a BoatTitleHostMode, a boat_location id and the water.
    unsigned host_location;
    bool host_waves;
    unsigned outer_content; // A BoatTitleOuterContent: the harbour's single-player package.
    const char
        *data_dir; // Not remembered: --data-dir for the title, so tests never use the player's.
    bool work_new; // Set by START on WORKING HARBOUR: begin a new job instead of continuing.
    char message[160]; // Shown under the menu, e.g. why the last connection ended.
    bool touch; // The large layout for touch screens (--touch-menu). Not remembered.
    WakeTitleHandoff handoff; // Not remembered: live HALVFEM camera pose on solo launch.
} BoatTitleSettings;

typedef enum {
    BOAT_TITLE_EXIT,
    BOAT_TITLE_SINGLE,
    BOAT_TITLE_JOIN,
    BOAT_TITLE_HOST
} BoatTitleChoice;
// The CONTENT row on GOTHENBURG HARBOUR: the Långedrag voyage, Harbor life, the Grodan canal tour
// in the Grodan with its passengers, the same tour in the player's own boat, or the working
// harbour (cargo jobs that save themselves).
typedef enum {
    BOAT_TITLE_OUTER_STANDARD,
    BOAT_TITLE_OUTER_HARBOR_LIFE,
    BOAT_TITLE_OUTER_GRODAN,
    BOAT_TITLE_OUTER_CANAL_TOUR,
    BOAT_TITLE_OUTER_WORKING_HARBOUR,
    BOAT_TITLE_OUTER_CONTENTS
} BoatTitleOuterContent;
// The saved spelling of a content, also the --title-start suffix: standard, harbor-life, grodan,
// canal-tour, working-harbour.
const char *boat_title_outer_content(unsigned content);
// The bundled package for a content.
const char *boat_title_outer_package(unsigned content);
typedef enum {
    BOAT_TITLE_HOST_FREE,
    BOAT_TITLE_HOST_DEATHMATCH,
    BOAT_TITLE_HOST_RACE,
    BOAT_TITLE_HOST_HUNT,
    BOAT_TITLE_HOST_MODES
} BoatTitleHostMode;
typedef enum {
    BOAT_TITLE_LIGHTING_DAY,
    BOAT_TITLE_LIGHTING_SUNSET,
    BOAT_TITLE_LIGHTING_DUSK,
    BOAT_TITLE_LIGHTING_HOURS, // 00:00 is HOURS; the last hour is HOURS + 23.
    BOAT_TITLE_LIGHTING_COUNT = BOAT_TITLE_LIGHTING_HOURS + 24
} BoatTitleLighting;

// The command-line spelling of a host mode: free, deathmatch, race or hunt.
const char *boat_title_host_mode(unsigned mode);
// The saved spelling of a lighting choice: day, sunset, dusk or hour-v1:HH.
const char *boat_title_lighting(unsigned lighting);
// The selected hour of an hourly lighting choice, or -1 for a preset or invalid choice.
int boat_title_lighting_hour(unsigned lighting);
// The command-line option and value for a title launch, or false when EXTRA already contains
// --daylight or --lighting-hour. Both returned pointers are borrowed static storage.
bool boat_title_lighting_cli(
    unsigned lighting, int extra_count, char **extra, const char **option, const char **value);

// Fill up to BOAT_TITLE_GRAPHICS_ARGS borrowed arguments for solo, join or host.
// Lighting is separate because some sessions own a cycle.
enum { BOAT_TITLE_GRAPHICS_ARGS = 6 + 2 * NORDIC_ROWS };
int boat_title_graphics_cli(const BoatTitleSettings *settings, char **arguments);

void boat_title_defaults(BoatTitleSettings *settings);
// The entry a place selects, or NULL for a built-in place.
WakeWorld *boat_title_world(const BoatTitleSettings *settings);
// The place of WORLDS' entry ID, if it is offered.
bool boat_title_select_world(BoatTitleSettings *settings, const char *id);
// The PLACE row TURN steps on, in its order: the locations, the basin trial, the offered worlds.
void boat_title_turn_place(BoatTitleSettings *settings, int turn);
// Back to the default place when the selected world is no longer offered.
void boat_title_check_place(BoatTitleSettings *settings);
// Take in the made worlds as they are on the disk now. The selected world stays selected; one that
// has gone gives the default place.
void boat_title_list_worlds(BoatTitleSettings *settings);
// Rename the selected made world to NAME, or delete it and select a neighbour in the list. True
// when done, and then remembered; MESSAGE says what happened either way.
bool boat_title_rename_world(BoatTitleSettings *settings, const char *name);
bool boat_title_delete_world(BoatTitleSettings *settings);
// The place's player-facing name.
const char *boat_title_place(const BoatTitleSettings *settings);
// Remembered between launches in the per-user data directory; defaults when absent.
void boat_title_load(BoatTitleSettings *settings, WakeWorlds *worlds);
void boat_title_save(const BoatTitleSettings *settings);
// Run the menu on HOST's window until the player chooses. JOIN and HOST have already shown a status
// frame. While a name or address is edited, WINDOW->text_input is set.
BoatTitleChoice boat_title_run(BoatTitleSettings *settings, WakeWindow *window, WakeSdlHost *host);

// The working-harbour save slot as the SAVE row sees it (SV1h). The game side
// (wake_velocity_work.c) scans, deletes and sets aside; the title draws and asks.
typedef struct {
    bool present, available; // A file is in the slot; it can be continued.
    char summary[128]; // Upper case; empty when nothing is there.
    char reason[48]; // Why it is unavailable.
    char path[1100];
} BoatTitleSave;
// Scan DATA_DIR (NULL: the game's data directory) for the bundled work package's slot.
void wake_work_title_scan(const char *data_dir, BoatTitleSave *save);
// DELETE SAVE: remove the slot's file and its backup. True when neither remains.
bool wake_work_title_delete(const BoatTitleSave *save);
// NEW over an unavailable save: set it and its backup aside as .rejected (never deleted).
bool wake_work_title_set_aside(const BoatTitleSave *save);

// Capture options (--title --screenshot): the Single Player panel, with the SAVE row in a mode
// (0 continue, 1 new, 2 delete) and optionally with its confirmation open. With a made
// world selected, ASK opens the question that deletes it.
// MAKE shows the NEW WORLD page, and FILM the world of SEED (0: 5) being made: the work is done
// first and TIME is then the film's.
typedef struct {
    bool solo, ask, settings, graphics, nordic, make, film;
    int save_mode;
    unsigned seed;
} BoatTitleCapture;
// Deterministic capture at TIME seconds in a hidden window: 320x200, or 1280x800 above low
// resolution. CAP may be NULL: the main menu.
bool boat_title_screenshot(
    const BoatTitleSettings *settings, double time, const char *path, const BoatTitleCapture *cap);

// The artwork, graded for the title.
bool boat_title_load_backdrop_image(BoatImage *out, bool high);
bool boat_title_load_wordmark_image(BoatImage *out);
#endif
