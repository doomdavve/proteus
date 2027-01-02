#ifndef PROTEUS_BOAT_QUAY_H
#define PROTEUS_BOAT_QUAY_H

// Physical visitors' quays in generated worlds: finding clear wharf/pier faces for all playable
// hulls, checking generous slow alongside approaches, and seating moored boats cleanly without
// stranding. Pure core data and geometry; no drawing, input, audio or files.
#include "core/boat.h"
#include "core/boat_cast.h"
#include "core/boat_generated_world.h"

#define BOAT_QUAYS_MAX 32
#define BOAT_QUAY_LEFT 9 // As many boats as a package may lend, and the player's own.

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
    // The player's other boats, those that are tied up at a quay near enough to be seen.
    struct {
        int quay; // Index into QUAYS.
        Boat boat;
        float length, beam;
    } left[BOAT_QUAY_LEFT];
    unsigned left_count;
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

// A boat that already lies somewhere.
typedef struct {
    BoatVec2 position;
    float heading, length, beam;
} BoatLyingHull;

// The berth in the middle of QUAY, for a boat of HANDLING: kept free for the one that the player
// comes in.
BoatLyingHull boat_quay_kept_berth(const BoatVisitorQuay *quay, const BoatHandling *handling);

// Where a boat of HANDLING can lie at QUAY with the COUNT boats of THERE, the first of which is the
// one to lie close to: ahead of it, so that the way out stays free, else astern, else farther along
// the wall, else outside one of the others, else at anchor beside the way in. Nothing lies outside
// the first but when OUTSIDE allows it, or there is no other room at all. Clear of all of them, of
// land and of every berth of CAST (or NULL), and where that can be had also of the ways that CAST's
// boats sail. False, writing nothing, when there is no room. boat_quay_timetable_clear has the
// rest.
bool boat_quay_lying_pose(const BoatVisitorQuay *quay, const BoatWorld *world, const BoatCast *cast,
    const BoatHandling *handling, const BoatLyingHull *there, unsigned count, bool outside,
    double time, BoatVec2 *out_position);
// At anchor as near as there is room to POINT, for a place without a quay. Otherwise as above.
bool boat_quay_anchored_pose(BoatVec2 point, float heading, const BoatWorld *world,
    const BoatCast *cast, const BoatHandling *handling, const BoatLyingHull *there, unsigned count,
    double time, BoatVec2 *out_position);

// Whether nothing on the timetable comes by a boat of HANDLING that lies at POS, in SAMPLES steps
// from *SECOND, which moves on: past BOAT_QUAY_TIMETABLE all of it is known. A step takes some 60
// microseconds, so a caller that draws spreads them over its frames.
#define BOAT_QUAY_TIMETABLE 2400
bool boat_quay_timetable_clear(const BoatWorld *world, const BoatHandling *handling, BoatVec2 pos,
    float heading, int *second, int samples);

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
