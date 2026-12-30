#ifndef PROTEUS_BOAT_QUAY_H
#define PROTEUS_BOAT_QUAY_H

// Physical visitors' quays in generated worlds: finding clear wharf/pier faces for all playable
// hulls, checking generous slow alongside approaches, and seating moored boats cleanly without
// stranding. Pure core data and geometry; no drawing, input, audio or files.
#include "core/boat.h"
#include "core/boat_cast.h"
#include "core/boat_generated_world.h"

#define BOAT_QUAYS_MAX 32

// One validated physical visitors' quay for an inhabited place.
typedef struct {
    bool valid;
    int place; // Index into BoatGeneratedWorld.places (or BoatCalls.places).
    BoatVec2 wall; // Centre of the visitors' quay water edge (simulation X/Z).
    BoatVec2 outward; // Unit normal from quay wall into open water (simulation X/Z).
    BoatVec2 tangent; // Unit tangent along quay face (simulation X/Z); forward of HEADING.
    float heading; // Preferred berth heading (renderer radians: forward = (sin, -cos)).
    float deck_y; // Quay deck elevation above calm water (metres).
    float half_length; // Usable clear quay face half-length (metres).
    BoatVec3 bollards[2]; // Two mooring bollards on the deck (simulation X/Z, Y=deck_y).
    BoatVec3 sign; // Visitor sign post base on the deck (simulation X/Z, Y=deck_y).
    BoatVec3 greet_stand; // Where the greeter stands beside the berth (sim X/Z, Y=deck_y).
    BoatVec3 greet_start; // Where the greeter walks from (sim X/Z, Y=deck_y).
    int greeter_cast; // Preferred cast person index if right on this quay, else -1.
    BoatColor greeter_coat; // Resident coat colour when no cast person greets here.
    int source_berth; // Index in world->life->berths if from an empty berth, else -1.
} BoatVisitorQuay;

// Frame-borrowed mooring state passed to the CPU and GPU scene evaluators via BoatViewState.
typedef struct {
    const BoatVisitorQuay *quays; // Borrowed array; NULL or count 0 draws nothing.
    unsigned quay_count;
    bool moored; // Player is currently tied up at MOORED_QUAY.
    int moored_quay; // Index into QUAYS when MOORED, else -1.
    BoatVec2 pin_position; // Target moored centre (simulation X/Z).
    float pin_heading; // Target moored heading (radians).
    float hull_length, hull_beam, hull_freeboard; // Active player boat geometry for rope cleats.
    // The boat next to the player's (WakeMooredBoat), which stays tied up at BESIDE_QUAY for a
    // while after the player has left. BESIDE_LENGTH 0: none.
    int beside_quay;
    Boat beside;
    float beside_length, beside_beam;
    bool greeter_active;
    float greeter_progress; // 0..1 walk from greet_start to greet_stand.
    int greeter_cast_index; // Index into BoatCast.people when a named person greets, else -1.
    BoatColor greeter_coat;
} BoatMooringView;

// Resolve validated physical visitor quays for every inhabited place of GENERATED in WORLD.
// CAST may be NULL. Returns the number of entries written to OUT (indexed 0..count-1; match a
// place by out[k].place).
unsigned boat_quay_resolve(const BoatGeneratedWorld *generated, const BoatWorld *world,
    const BoatCastView *cast, BoatVisitorQuay out[BOAT_QUAYS_MAX]);

// Find the validated visitor quay for PLACE index in QUAYS[0..COUNT-1], or NULL.
const BoatVisitorQuay *boat_quay_for_place(const BoatVisitorQuay *quays, unsigned count, int place);

// Compute a clear moored centre and heading at QUAY for HANDLING, preserving whichever direction
// along the quay is closer to PREFERRED_HEADING. False only if no clear seating exists.
bool boat_quay_berth_pose(const BoatVisitorQuay *quay, const BoatWorld *world,
    const BoatHandling *handling, float preferred_heading, double time, BoatVec2 *out_position,
    float *out_heading);

// Where a boat of HANDLING can lie at QUAY next to one of BESIDE at AT: ahead of it, so that the
// way out stays free, else astern, else outside it. Clear of land, of the whole timetable and of
// every berth of CAST (or NULL). False, writing nothing, when there is no room.
bool boat_quay_beside_pose(const BoatVisitorQuay *quay, const BoatWorld *world,
    const BoatCast *cast, const BoatHandling *handling, const BoatHandling *beside, BoatVec2 at,
    float heading, double time, BoatVec2 *out_position);

// True when BOAT is approaching QUAY slowly alongside within generous position and angle
// tolerances (in either direction) and the berth is dynamically clear at TIME. Writes the target
// moored pose to OUT_POSITION and OUT_HEADING when non-NULL.
bool boat_quay_approach(const BoatVisitorQuay *quay, const BoatWorld *world, const Boat *boat,
    const BoatHandling *handling, double time, bool was_ready, BoatVec2 *out_position,
    float *out_heading);

// Compute an inviting short approach launch facing QUAY (e.g. Saltvika's opening start).
// False if no clear approach point exists.
bool boat_quay_approach_launch(const BoatVisitorQuay *quay, const BoatWorld *world,
    const BoatHandling *handling, double time, BoatVec2 *out_position, float *out_heading);

#endif
