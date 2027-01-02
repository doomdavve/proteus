#ifndef WAKE_VELOCITY_OPTIONS_H
#define WAKE_VELOCITY_OPTIONS_H

#include "core/boat_location.h"
#include "plugins/boat_plugin_catalog.h"
#include "render/boat_minimap.h"
#include "render/boat_view.h"
#include "wake_velocity/boat_title.h"
#include "wake_velocity/wake_velocity_harbour.h"
#ifdef PROTEUS_BOAT_NET
#include "wake_velocity/wake_velocity_host.h"
#endif

// DW1 is a private drive. Water and hull use the same local authority as ordinary boating.
typedef struct {
    char sea; // Zero disables the trial.
    bool plan_b, boat_set, capsize, wind_set, wind_shift_set;
    int turn; // Scripted port (-1) or starboard (+1), otherwise straight.
    float scale, throttle;
    float wind_deg, wind_to_deg, wind_shift_start, wind_shift_duration;
    const BoatCoast *coast, *coast_next;
} WakeWaveTrial;

// Pip at the wheel where he knows all the water (wake_village_pilot.h). Keeps nothing.
typedef struct {
    const char
        *boat; // "own" (the dinghy), "fishing", "plan_b" or "plan_a"; NULL disables the trial.
    const char *go; // The village to steer to without a key, or NULL.
    bool cut; // And then skip the rest.
} WakePilotTrial;

typedef struct {
    WakeWaveTrial trial;
    WakePilotTrial pilot;
    int boat_feel; // WakeBoatFeel, for the boats that HALVFEM lends.
    const BoatCoast *story_coast; // Borrowed for this session, including restarts.
    WakeHarbour harbour;
    const char *screenshot;
    unsigned int skin;
    unsigned soundtrack;
    unsigned language; // That the villagers speak: see wake_language.h.
    bool skin_set;
    const char *replay_path, *ghost_path, *data_dir, *export_path;
    float time;
    BoatCamera camera_settings;
    bool camera_distance_set, camera_height_set;
    bool time_set, demo, demo_idle, mouse_steering;
    const BoatWorldDefinition *location;
    bool course, waves;
    bool current, crossing_wake, player_wake;
    bool player_wake_set;
    bool wake_objects, object_crossing, object_tuning;
    unsigned object_life;
    float object_height;
    BoatNordic nordic;
    enum { WATER_AUTO, WATER_CLASSIC, WATER_NORDIC } water_style;
    bool gpu_enabled, gpu_aa, far_detail;
    BoatResolution resolution;
    int hud_scale; // High resolution draws the HUD on a finer grid so it takes less room.
    int hdr_option; // --hdr; unset follows the resolution.
    float daylight_phase;
    float lighting_hour;
    bool lighting_hour_set;
    bool daylight_set;
    int time_speed_index; // Solo live play; --time-scale sets its start.
    bool time_scale_set;
    double clock_seconds; // Solo world clock at the start; --clock.
    bool clock_set;
    bool profiler_visible;
    BoatMinimapMode map; // As if N had been pressed.
    bool ashore; // Open the talk at once when the boat calls at a place.
    const char *performance_report;
    bool visible_report;
    bool performance_capture;
    BoatFps fps;
    bool verbose;
    int frame_limit;
    const char *frame_capture; // Saved from the window at the last of --frames.
    const char *connect_to, *net_name, *net_token;
    const char *host_mode; // --host: the room this session starts and joins.
    bool location_set;
    const char *world_id, *world_file, *terrain;
    bool start_set;
    BoatVec3 start; // --start: simulation X, Z and heading in degrees.
    const char *start_name; // --start NAME: a generated world's named start instead.
    long host_port; // --port: the hosted room's UDP port.
    const char *plugin_path; // --plugin: the solo voyage's Lua package.
    const char *package_id; // --package: a bundled catalog entry in runtime mode.
    const char *bridge_path; // --plugin-bridge: the live tool bridge's mailbox.
    bool work_mode; // The package has work sites: the working-harbour session (SV1f).
    const char *save_path; // --save: the work session's file (default: the data directory).
    bool fresh_work, save_now; // --new ignores a save; --save-now (tests).
    const BoatPluginCatalogEntry *catalog;
    bool pack_world, hdr;
    BoatCamera camera_default;
    BoatCamera camera_own; // The default in the boat that the player starts with.
#ifdef PROTEUS_BOAT_NET
    NetHostOptions host_options;
    char host_endpoint[32];
#endif
} WakeLaunchOptions;

typedef enum {
    WAKE_LAUNCH_ERROR,
    WAKE_LAUNCH_HELP,
    WAKE_LAUNCH_TRACE,
    WAKE_LAUNCH_SESSION
} WakeLaunchResult;

// Keep argv and options alive at their original addresses throughout the session.
// Strings borrow argv or static data, except a hosted room's connect_to points into host_endpoint.
WakeLaunchResult wake_launch_parse(WakeLaunchOptions *options, int argc, char **argv);
bool wake_supports_nordic(const BoatWorldDefinition *location, bool pack_world);

#endif
