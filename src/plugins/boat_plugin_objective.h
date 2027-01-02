#ifndef PROTEUS_BOAT_PLUGIN_OBJECTIVE_H
#define PROTEUS_BOAT_PLUGIN_OBJECTIVE_H

// Plugin data: the objective checkpoint values and their byte codec.
#include "core/boat_hour.h"
#include "plugins/boat_plugin.h"

// P3.1 transactions, P3.2 native objective.hud adapter, P3.3a optional objective.timers.
#define BOAT_PLUGIN_STATE_BYTES 16384
#define BOAT_PLUGIN_STATE_DEPTH 16
#define BOAT_PLUGIN_STATE_TABLES 256
#define BOAT_PLUGIN_EVENTS 64
#define BOAT_PLUGIN_HUD 8
#define BOAT_PLUGIN_TIMERS 16
#define BOAT_PLUGIN_COMMANDS 64

typedef struct {
    unsigned size;
    unsigned char bytes[BOAT_PLUGIN_STATE_BYTES];
} BoatPluginState;

typedef struct {
    int64_t tick, sequence;
    char kind[48], id[BOAT_PLUGIN_TEXT];
    int64_t load; // S1d cargo events: the crate's load number, from 1; zero omits the field.
    int64_t crew; // P5 room events: the player's crew (fleet slot + 1); zero omits the field.
    int64_t metres; // boat.leapt: how far she flew; zero omits the field.
} BoatPluginEvent;

typedef struct {
    char id[BOAT_PLUGIN_TEXT], label[BOAT_PLUGIN_TEXT];
    int64_t value;
} BoatPluginHud;

typedef struct {
    char id[BOAT_PLUGIN_TEXT];
    int64_t tick; // Absolute simulation tick; consumed by the first successful due update.
} BoatPluginTimer;

typedef struct {
    char kind[16], id[BOAT_PLUGIN_TEXT], label[BOAT_PLUGIN_TEXT];
    char cue[BOAT_PLUGIN_MUSIC_TEXT], mood[BOAT_PLUGIN_MUSIC_TEXT];
    int64_t value; // HUD value or timer deadline; zero for removal.
    unsigned generation;
} BoatPluginCommand;

#define BOAT_PLUGIN_QUAY_TEXT 161
#define BOAT_PLUGIN_QUAY_ROWS 6
#define BOAT_PLUGIN_REGARD 5
#define BOAT_PLUGIN_STANDINGS 32
#define BOAT_PLUGIN_RADIO_TEXT 65
#define BOAT_PLUGIN_THINGS 64
#define BOAT_PLUGIN_BOATS 64
#define BOAT_PLUGIN_BERTHS (BOAT_SCENE_WORK_BOATS + 1) // All of free.boats and their own.
#define BOAT_PLUGIN_HOUR_OVER 60 // Seconds that the light may take to change.

// What is said on a quay and what can be answered. Empty TEXT and no rows: nothing.
typedef struct {
    char who[BOAT_PLUGIN_TEXT], text[BOAT_PLUGIN_QUAY_TEXT];
    char face[BOAT_PLUGIN_TEXT]; // The name in the cast of whoever says it, when WHO is another.
    unsigned regard; // How well the speaker thinks of the player, 0..BOAT_PLUGIN_REGARD.
    struct {
        char id[BOAT_PLUGIN_TEXT], label[BOAT_PLUGIN_TEXT];
    } rows[BOAT_PLUGIN_QUAY_ROWS];
    unsigned row_count;
} BoatPluginQuay;

// What the world shows of how a place thinks of the player.
typedef struct {
    char place[BOAT_PLUGIN_TEXT];
    unsigned regard; // 0..BOAT_PLUGIN_REGARD.
    char radio[BOAT_PLUGIN_RADIO_TEXT]; // What Pip says on the way in, or "".
    bool goal; // Where the player is on the way to, as far as the package knows.
} BoatPluginStanding;

// What boat.show told one of free.cast.boats to do.
typedef struct {
    char id[BOAT_PLUGIN_TEXT];
    BoatCastOrder order;
    unsigned near; // Metres for a one-shot boat.near event. Zero leaves it off.
} BoatPluginBoat;

// Where boat.lies has one of the player's boats while they are in another.
typedef struct {
    char id[BOAT_PLUGIN_TEXT],
        place[BOAT_PLUGIN_TEXT]; // As boat.take names it, or BOAT_PLUGIN_OWN_BOAT.
    bool mark; // On the chart.
} BoatPluginBerth;

// A one-shot overnight sleep request emitted by day.sleep {hour, caption?}.
typedef struct {
    bool requested;
    float hour; // 0 to below 24.
    char caption[BOAT_PLUGIN_RADIO_TEXT]; // Optional 1..64 char transition caption, or "".
} BoatPluginSleep;

// A named place of the world, for context.places. EAST and NORTH are whole metres.
typedef struct {
    char name[BOAT_PLUGIN_TEXT];
    int64_t east, north;
    unsigned people; // Who live there.
    bool seen; // On the player's chart.
} BoatPluginPlace;

// Caller-owned checkpoint. No Lua pointers; assignment copies the entire committed result.
// One owner, generation fixed by host. Failed calls retain all fields except quarantine.
typedef struct {
    BoatPluginState state;
    BoatPluginCommand commands[BOAT_PLUGIN_COMMANDS]; // Last accepted batch, inspection only.
    unsigned command_count;
    BoatPluginHud hud[BOAT_PLUGIN_HUD];
    unsigned hud_count;
    BoatPluginTimer timers[BOAT_PLUGIN_TIMERS]; // Sorted by (tick, id).
    unsigned timer_count;
    bool timers_enabled; // Host capability grant; scripts cannot change it.
    // S1c host grant for a free package's work sites: accepts work.enable {id}, and since S1d
    // cargo.supply {id} and work.guide {id} (each at most once per batch). The commands only
    // record intent in COMMANDS; the host validates and applies them before it commits the
    // batch, and keeps the previous checkpoint if it cannot.
    bool work_enabled;
    // Host grant (objective.places): context.places, and quay.say {who, text, regard?}, quay.row
    // {id, label} and quay.close {}. A batch with any of them replaces QUAY whole. QUAY is
    // presentation: it is in the digest but not in the byte codec, since a boat that resumes calls
    // anew. The same goes for STANDINGS, by place.set {id, regard?, radio?, goal?}, each of which
    // replaces what was set for that place.
    bool places_enabled;
    BoatPluginQuay quay;
    BoatPluginStanding standings[BOAT_PLUGIN_STANDINGS]; // Only places with something set.
    unsigned standing_count;
    char boat[BOAT_PLUGIN_TEXT]; // By boat.take {id}: one of free.boats, or "" for the own boat.
                                 // As STANDINGS, not in the codec. The host may refuse it.
    // By boat.lies {id, place?, mark?}: the boats that the player is not in, until told otherwise.
    // As STANDINGS.
    BoatPluginBerth berths[BOAT_PLUGIN_BERTHS];
    unsigned berth_count;
    // What thing.show {id} brought out and thing.hide {id} has not put away again. As STANDINGS.
    char things[BOAT_PLUGIN_THINGS][BOAT_PLUGIN_TEXT];
    unsigned thing_count;
    // What boat.show has told, until boat.hide {id}. As STANDINGS.
    BoatPluginBoat boats[BOAT_PLUGIN_BOATS];
    unsigned boat_count;
    BoatHourWish hour; // By hour.hold {hour, over}, until hour.release {over}. As STANDINGS.
    char radio[BOAT_PLUGIN_RADIO_TEXT]; // What radio.say {text} of the last batch says, or "".
    // Why Pip does not steer, by pilot.hold {text} until pilot.release, or "". As STANDINGS.
    char pilot_held[BOAT_PLUGIN_RADIO_TEXT];
    BoatPluginSleep sleep; // One-shot day.sleep {hour, caption?} from the last batch.
    bool story; // Host input: the local story session with rescue.
    bool clock_hour_set; // Host input: pass context.hour (0..23) when places_enabled.
    unsigned clock_hour;
    bool music_control_enabled; // Host capability grant (music.control); scripts cannot change it.
    uint32_t rng;
    int64_t acknowledged, tick;
    unsigned state_version; // Zero in older harness fixtures means schema 1.
    unsigned generation;
    bool initialized, quarantined;
} BoatPluginObjective;

// Timer table invariants shared by stepping, the digest and the byte codec.
bool boat_plugin_objective_timers_valid(const BoatPluginObjective *objective);
// Canonical hash of the complete committed checkpoint, excluding quarantine/struct padding.
uint64_t boat_plugin_objective_digest(const BoatPluginObjective *objective);
// Explicit little-endian checkpoint codec. Commands are inspection-only and never encoded.
bool boat_plugin_objective_encode(
    const BoatPluginObjective *objective, unsigned char *out, size_t capacity, size_t *size);
bool boat_plugin_objective_decode(
    const unsigned char *bytes, size_t size, BoatPluginObjective *objective);

typedef struct {
    const char *cue;
    const char *const *moods;
    unsigned mood_count;
} BoatPluginMusicCatalog;

// True when ID is 1..31 characters of [a-z][a-z0-9._-]* and NUL-terminated within CAPACITY.
bool boat_plugin_music_id_valid(const char *id, size_t capacity);
// Validate every music.request command in OBJECTIVE against CATALOG (grant, generation, ID
// grammar, known cue and known mood). Writes DIAGNOSTIC (may be NULL).
bool boat_plugin_objective_check_music(const BoatPluginObjective *objective, const char *file,
    const BoatPluginMusicCatalog *catalog, BoatPluginDiagnostic *diagnostic);

#endif
