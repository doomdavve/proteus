#ifndef PROTEUS_BOAT_SCENE_DEFINITION_H
#define PROTEUS_BOAT_SCENE_DEFINITION_H

// Location-life L1.1/L1.2: pointer-free native storage for one authored scene revision.
// It belongs to proteus_boat_core: physics, presentation and validation read the same copied
// values. It never points at Lua, files or a plugin host. Simulation x/z coordinates and renderer
// headings follow the voyage API; a renderer converts x once at its boundary.
#include "core/boat_model.h"
#include "core/boat_service.h"
#include "core/saltvik_itinerary.h"
#include "core/waterfront_flock.h"
#include "core/waterfront_route.h"

#include <stdbool.h>
#include <stdint.h>

#define BOAT_SCENE_VERSION 3
#define BOAT_SCENE_TEXT 24 // ID and attachment capacity, including the terminator.
#define BOAT_SCENE_BERTHS 128
#define BOAT_SCENE_MODULES 64
#define BOAT_SCENE_HALF_EXTENT 20000.0f
#define BOAT_SCENE_ENTRANCE_MIN_WIDTH 4.0f
#define BOAT_SCENE_ENTRANCE_MAX_WIDTH 40.0f
#define BOAT_SCENE_GANGWAY_MIN_LENGTH 2.0f
#define BOAT_SCENE_GANGWAY_MAX_LENGTH 20.0f
#define BOAT_SCENE_VESSELS 6
#define BOAT_SCENE_SERVICES 8
#define BOAT_SCENE_WORK_SITES 12
#define BOAT_SCENE_WORK_BOATS 8
#define BOAT_SCENE_NOTICE_TEXT 64 // One notice template, including the terminator.

typedef enum {
    BOAT_SCENE_BERTH_SKIFF,
    BOAT_SCENE_BERTH_RUNABOUT,
    BOAT_SCENE_BERTH_SAILBOAT,
    BOAT_SCENE_BERTH_CRUISER,
    BOAT_SCENE_BERTH_SPEEDBOAT,
    BOAT_SCENE_BERTH_SAILBOAT_7M,
    BOAT_SCENE_BERTH_WORKBOAT,
    BOAT_SCENE_BERTH_RECIPES
} BoatSceneBerthRecipe;

typedef enum {
    BOAT_SCENE_MODULE_WALKWAY,
    BOAT_SCENE_MODULE_PLATFORM,
    BOAT_SCENE_MODULE_GANGWAY,
    BOAT_SCENE_MODULE_QUAY,
    BOAT_SCENE_MODULE_FINGER,
    BOAT_SCENE_MODULE_KINDS
} BoatSceneModuleKind;

typedef enum {
    BOAT_SCENE_MOORING_NONE,
    BOAT_SCENE_MOORING_PONTOON,
    BOAT_SCENE_MOORING_QUAY, // Compiled workboat only; not accepted from Lua.
} BoatSceneMooring;

typedef struct {
    // Zero dimensions or all-zero colors inherit the recipe. Lua rejects explicit zero
    // dimensions; its decoder canonicalizes explicit recipe defaults back to these sentinels.
    float length, beam, mast_height;
    BoatColor hull, deck, trim;
    char name[BOAT_MODEL_NAME_BYTES];
} BoatSceneAppearance;

typedef struct {
    char id[BOAT_SCENE_TEXT];
    unsigned char recipe; // BoatSceneBerthRecipe
    unsigned char mooring; // BoatSceneMooring
    float x, z; // Simulation metres.
    float heading; // Renderer radians; forward is (sin, -cos).
    BoatSceneAppearance appearance;
    // M4: an empty berth is a slot with no static hull. Recipe and appearance give the largest
    // hull it fits (resolved length and beam); a service's vessel occupies it. Its name may be
    // empty.
    bool empty;
} BoatSceneBerth;

// M4: one vessel's identity and appearance, separate from any berth. It is drawn only where a
// service says it is (moored at a berth or travelling its route), never as a static berth hull.
typedef struct {
    char id[BOAT_SCENE_TEXT];
    unsigned char recipe; // BoatSceneBerthRecipe
    BoatSceneAppearance appearance;
} BoatSceneVessel;

// M4: a vessel's one-shot use of an empty berth along an authored open path (one traffic route).
typedef struct {
    char id[BOAT_SCENE_TEXT];
    char vessel[BOAT_SCENE_TEXT];
    char berth[BOAT_SCENE_TEXT];
    char route[BOAT_SCENE_TEXT]; // Traffic actor ID: an independent open path, used by one service.
    unsigned char kind; // BoatServiceKind
    unsigned dock_piece; // Visitor: the path piece whose dwell is the stay.
    uint32_t start_tick; // Simulation tick at which path tick zero occurs.
    // Repeat (see BoatServiceDefinition): zero runs is a one-shot service.
    uint32_t repeat_ticks;
    unsigned runs;
    // G4a multi-stop visitor: LATER_COUNT further calls after BERTH/DOCK_PIECE, each at its own
    // empty berth with the dock piece (path order, strictly increasing) whose dwell is the stay.
    unsigned later_count;
    struct {
        char berth[BOAT_SCENE_TEXT];
        unsigned dock_piece;
    } later[BOAT_SERVICE_MAX_STOPS - 1];
} BoatSceneService;

// The core service definition of S (stops and repeat included).
BoatServiceDefinition boat_scene_service_definition(const BoatSceneService *s);
// Berth ID of stop STOP of S (0 is S->berth), or NULL out of range.
const char *boat_scene_service_stop_berth(const BoatSceneService *s, unsigned stop);

typedef struct {
    char id[BOAT_SCENE_TEXT];
    unsigned char kind; // BoatSceneModuleKind
    float x, z; // Piece centre in simulation metres; gangway shore anchor.
    float heading;
    float length, width, deck_height; // Metres; top above calm water (quay: world Y).
    float anchor_x, anchor_z; // Gangway shore anchor in simulation metres.
    char attaches[BOAT_SCENE_TEXT]; // Gangway target or earlier floating parent; edge-to-edge join.
} BoatSceneModule;

// S1a: a registered work-site layout. The preset fixes the platform, crane, pad and assisted
// berth relative to the site; Lua chooses only where a site is, which way it faces and its cargo.
// Both presets share one layout: a service platform starts with its load on the pad, and a
// receiving platform starts empty and marks its pad as the place to deliver that load (S1b).
typedef enum {
    BOAT_SCENE_WORK_SERVICE_PLATFORM,
    BOAT_SCENE_WORK_RECEIVING_PLATFORM,
    BOAT_SCENE_WORK_QUAY,
    BOAT_SCENE_WORK_PRESETS
} BoatSceneWorkPreset;
typedef enum {
    BOAT_SCENE_CARGO_CRATE,
    BOAT_SCENE_CARGO_PARCEL,
    BOAT_SCENE_CARGO_PRESETS
} BoatSceneCargoPreset;
// The hull and deck a work site's assisted berth belongs to (legacy single-preset fallback).
typedef enum { BOAT_SCENE_WORKBOAT_FLAT_DECK, BOAT_SCENE_WORKBOATS } BoatSceneWorkboat;
// CL1a: visual mesh family for a plugin-declared workboat in scene.work.boats[].
typedef enum {
    BOAT_SCENE_WORK_MODEL_FLAT_DECK,
    BOAT_SCENE_WORK_MODEL_SKIFF,
    BOAT_SCENE_WORK_MODEL_RUNABOUT,
    BOAT_SCENE_WORK_MODEL_CRUISER,
    BOAT_SCENE_WORK_MODEL_SAILBOAT,
    BOAT_SCENE_WORK_MODEL_WORKBOAT,
    BOAT_SCENE_WORK_MODEL_SPEEDBOAT,
    BOAT_SCENE_WORK_MODELS
} BoatSceneWorkModel;
typedef enum {
    BOAT_SCENE_PLANING_DEFAULT,
    BOAT_SCENE_PLANING_DISPLACEMENT,
    BOAT_SCENE_PLANING_ENABLED
} BoatScenePlaningMode;
// CL1a: one plugin-declared playable boat in scene.work.boats[]. Zero optional fields inherit
// safe model defaults; staging checks every non-zero field against native solver bounds.
typedef struct {
    char id[BOAT_SCENE_TEXT];
    unsigned char model; // BoatSceneWorkModel
    float length, beam; // Optional overrides (m); zero inherits model preset.
    signed char engines; // -1 inherits model preset; 0..2 overrides outboard count.
    BoatColor hull_color, deck_color, trim_color; // All-zero alpha inherits model preset.
    char name[BOAT_MODEL_NAME_BYTES]; // Empty omits painted hull name.
    bool has_deck; // True enables crane-loadable deck and lashing.
    float deck_x, deck_y, deck_z;
    bool has_berth; // True overrides the derived assisted-berth capture box.
    float berth_left, berth_right, berth_front, berth_back;
    // Bounded handling parameters (zero inherits safe model defaults).
    float thrust, yaw_inertia;
    float support_fore, support_across;
    float pitch_inertia, roll_inertia;
    float engine_arm;
    float drag_linear, drag_quadratic;
    float planing_enter, planing_exit;
    float lateral_grip, max_engine_angle;
    float wake_scale, precision_speed;
    float response;
    unsigned char planing_mode; // BoatScenePlaningMode
} BoatSceneWorkBoat;
// F3: the job's feedback lines. Each key is an optional template; absent keeps the native text.
typedef enum {
    BOAT_SCENE_NOTICE_DELIVERED,
    BOAT_SCENE_NOTICE_BUILT,
    BOAT_SCENE_NOTICE_SUPPLIED,
    BOAT_SCENE_NOTICE_RETURNED,
    BOAT_SCENE_NOTICES
} BoatSceneNotice;

typedef struct {
    char id[BOAT_SCENE_TEXT];
    unsigned char preset; // BoatSceneWorkPreset
    unsigned char cargo; // BoatSceneCargoPreset: the starting or the accepted load.
    float x, z; // Final workboat berth in simulation metres.
    float heading; // Final workboat heading, renderer radians; the whole layout turns with it.
    // S1c: absent until an objective's work.enable command builds it. Staging surveys it like any
    // other site, so enabling never creates unvalidated geometry.
    bool hidden;
} BoatSceneWorkSite;

// A present subsystem replaces its whole compiled collection. An absent one keeps the compiled
// default; an empty present list disables it where the native owner allows that.
typedef struct BoatSceneDefinition {
    unsigned version;
    bool entrance_present, berths_present, modules_present;
    float entrance_x, entrance_z, entrance_width;
    unsigned berth_count, module_count;
    BoatSceneBerth berths[BOAT_SCENE_BERTHS];
    BoatSceneModule modules[BOAT_SCENE_MODULES];
    // L3.2: a present vessel list replaces all travelling craft. Count zero disables them.
    bool traffic_present;
    WaterfrontRouteDefinition traffic;
    // L4.2: a present flock list replaces the compiled gull groups. Count zero disables them.
    bool gulls_present;
    WaterfrontFlockDefinition gulls;
    // M4: vessels and their services. Present services replace nothing compiled.
    bool services_present;
    unsigned vessel_count, service_count;
    BoatSceneVessel vessels[BOAT_SCENE_VESSELS];
    BoatSceneService services[BOAT_SCENE_SERVICES];
    // S1a / CL1a: cargo work sites and optional plugin-declared boat catalogue.
    bool work_present;
    unsigned work_count;
    unsigned char work_boat; // BoatSceneWorkboat; legacy fallback when work_boat_count == 0
    unsigned work_boat_count; // 0: legacy single built-in workboat preset
    unsigned work_boat_start; // Starting boat index into work_boats[] when work_boat_count > 0
    BoatSceneWorkBoat work_boats[BOAT_SCENE_WORK_BOATS];
    BoatSceneWorkSite work[BOAT_SCENE_WORK_SITES];
    char work_notice[BOAT_SCENE_NOTICES][BOAT_SCENE_NOTICE_TEXT]; // empty: native default
    // Runtime only, after validating a native pack. Excluded from the authored scene digest.
    unsigned saltvik_service; // One-based service index. Zero keeps all authored timetables.
    SaltvikItinerary saltvik;
} BoatSceneDefinition;

typedef struct {
    char field[64];
    char message[160];
} BoatSceneDiagnostic;

// True when the definition is structurally valid. Cross-checks against the compiled map and
// voyage belong to the plugin staging adapter, which owns those inputs.
bool boat_scene_validate(const BoatSceneDefinition *scene, BoatSceneDiagnostic *diagnostic);
// True when any subsystem is authored. An envelope-only scene changes no runtime content.
bool boat_scene_has_content(const BoatSceneDefinition *scene);
// True when two scenes differ only in gull cues or berth colors/names: a compatible cosmetic
// change that keeps the session clock, unlike dimensions, a flock count/centre or layout edit.
// With BERTH_APPEARANCE false, ignore only gull cues (the existing callback source fence).
bool boat_scene_same_except_cosmetics(
    const BoatSceneDefinition *a, const BoatSceneDefinition *b, bool berth_appearance);
// FNV-1a over explicit fields only: presence, counts, IDs, recipes, positions and attachments.
// Padding and the diagnostic are excluded.
uint64_t boat_scene_digest(const BoatSceneDefinition *scene);
// FNV-1a over the work sites and workboat only, excluding work_notice display text.
uint64_t boat_scene_work_digest(const BoatSceneDefinition *scene);

bool boat_scene_identifier(const char *text);
const char *boat_scene_berth_recipe_name(BoatSceneBerthRecipe recipe);
bool boat_scene_berth_recipe_from_name(const char *name, BoatSceneBerthRecipe *recipe);
const char *boat_scene_module_kind_name(BoatSceneModuleKind kind);
bool boat_scene_module_kind_from_name(const char *name, BoatSceneModuleKind *kind);
const char *boat_scene_mooring_name(BoatSceneMooring mooring);
bool boat_scene_mooring_from_name(const char *name, BoatSceneMooring *mooring);
// Registered native hull recipe. No authored dimensions or vertices.
BoatModelSpec boat_scene_berth_spec(BoatSceneBerthRecipe recipe);
// One resolved spec for geometry, clearance, ropes, contacts and every renderer.
BoatModelSpec boat_scene_berth_resolve(const BoatSceneBerth *berth);
void boat_scene_berth_canonicalize(BoatSceneBerth *berth);
BoatModelKind boat_scene_berth_kind(BoatSceneBerthRecipe recipe);

// Distance in simulation metres to a non-gangway module footprint.
float boat_scene_module_distance(const BoatSceneModule *module, float x, float z);

const BoatSceneBerth *boat_scene_find_berth(const BoatSceneDefinition *scene, const char *id);
const BoatSceneVessel *boat_scene_find_vessel(const BoatSceneDefinition *scene, const char *id);
// The resolved spec of a vessel, the same as a berth hull with its recipe and appearance.
BoatModelSpec boat_scene_vessel_resolve(const BoatSceneVessel *vessel);
// Index of the traffic actor with ID, or -1.
int boat_scene_find_route(const BoatSceneDefinition *scene, const char *id);
const BoatSceneModule *boat_scene_find_module(const BoatSceneDefinition *scene, const char *id);
const char *boat_scene_work_preset_name(BoatSceneWorkPreset preset);
bool boat_scene_work_preset_from_name(const char *name, BoatSceneWorkPreset *preset);
const char *boat_scene_workboat_name(BoatSceneWorkboat b);
bool boat_scene_workboat_from_name(const char *name, BoatSceneWorkboat *b);
const char *boat_scene_work_model_name(BoatSceneWorkModel model);
bool boat_scene_work_model_from_name(const char *name, BoatSceneWorkModel *model);
// A list of such boats that stands by itself; LIST is its path in the diagnostic.
bool boat_scene_work_boats_validate(const BoatSceneWorkBoat *boats, unsigned count,
    const char *list, BoatSceneDiagnostic *diagnostic);
uint64_t boat_scene_work_boats_digest(const BoatSceneWorkBoat *boats, unsigned count);
int boat_scene_find_work_boat(const BoatSceneDefinition *scene, const char *id);
// Resolved visual spec for a plugin-declared work boat (non-flat_deck models use boat_model).
BoatModelSpec boat_scene_work_boat_spec(const BoatSceneWorkBoat *boat);
const char *boat_scene_cargo_preset_name(BoatSceneCargoPreset preset);
bool boat_scene_cargo_preset_from_name(const char *name, BoatSceneCargoPreset *preset);
// F3: the Lua key for a notice, and the template rule (non-empty is required; empty entries are
// "absent" only in the stored definition, so callers check that first).
const char *boat_scene_notice_key(BoatSceneNotice n);
bool boat_scene_notice_valid(const char *text);

#endif
