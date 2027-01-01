#ifndef PROTEUS_BOAT_CAST_H
#define PROTEUS_BOAT_CAST_H

// The people a package names, the things around them and their boats: where they are and what they
// look like, put together from boxes and boat recipes. Data only; core/boat_convoy moves the boats
// and render/boat_cast_view draws all of it.
#include "core/boat_model.h"
#include "core/boat_scene_definition.h"
#include "core/geometry3d.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// A cast takes the memory that it needs. These are bounds on what a package may ask for:
// docs/LIMITS.md.
#define BOAT_CAST_PEOPLE 1024
#define BOAT_CAST_THINGS 1024
#define BOAT_CAST_FLAGS 12
#define BOAT_CAST_BOATS 512
#define BOAT_CAST_BERTHS 4 // Of one boat.
#define BOAT_CAST_ROUTE 24 // Points of one boat's route.
#define BOAT_CAST_BOXES 16384 // Of all of them together.
#define BOAT_CAST_WORN 512 // Boxes of one person.
#define BOAT_CAST_TEXT 24 // Ids and names, with the terminator.
#define BOAT_CAST_REACH 350.0f // Metres from their place that they may be.
#define BOAT_CAST_FLAG_COLORS 3
#define BOAT_CAST_CLEARINGS 8 // Things that clear a space.
#define BOAT_CAST_SINK .3f // The most metres that everything aboard presses a boat down.

typedef struct {
    BoatVec3 base; // The middle of its underside: X to the side, Y up, Z ahead.
    BoatVec3 size;
    float lean; // Radians about X.
    BoatColor color;
    bool glows; // By itself, once it is dark enough for lamps.
} BoatCastBox;

typedef struct {
    unsigned short first, count; // In BoatCast.boxes.
} BoatCastBoxes;

// What somebody does all day.
typedef enum {
    BOAT_CAST_WAITS, // Stands there, and waves at boats.
    BOAT_CAST_STIRS, // Raises what is in the hand to boats that come, and lowers it as they go.
    BOAT_CAST_POLISHES, // Until a boat is near.
    BOAT_CAST_PRACTISES, // Sits still and old. Jumps about when nobody is near.
    BOAT_CAST_FISHES, // Holds a rod still, and lifts it now and then. Never turns round.
    BOAT_CAST_CONDUCTS, // Beats time with both arms, wider to boats that come.
    BOAT_CAST_CHATS, // To what lies in front of them, until a boat is near. Then waves.
    BOAT_CAST_STANDS, // Only turns to look.
    BOAT_CAST_SITS, // Looks at boats, and lifts a hand to those that come.
    BOAT_CAST_SLEEPS, // Sitting up. Boats make no difference.
    BOAT_CAST_ROWS, // Sits, and pulls at what is in the hand.
    BOAT_CAST_DANCES, // On the spot. Boats make no difference.
    BOAT_CAST_MANNERS
} BoatCastManner;

typedef struct {
    float x, y, z; // Simulation X/Z, and the height of what they stand on.
    float heading; // Radians, as a boat's: 0 faces -Z.
    // For somebody aboard: X to starboard and Z ahead of the boat's middle, Y above its waterline,
    // and 0 looks ahead.
} BoatCastSpot;

// Whole hours of the day between which somebody is out, FROM 22 TO 6 past midnight. The same twice:
// always.
typedef struct {
    unsigned char from, to;
} BoatCastHours;

typedef struct {
    char id[BOAT_CAST_TEXT], place[BOAT_CAST_TEXT];
    char aboard[BOAT_CAST_TEXT]; // A boat of the cast or of free.boats, instead of PLACE; or "".
    float sinks; // Metres that a boat lies deeper with this aboard.
    char name[BOAT_CAST_TEXT]; // As in quay.say {who}, which then shows their portrait.
    BoatCastSpot spot;
    BoatCastManner manner;
    bool hidden; // Until the package shows them.
    BoatCastHours hours;
    BoatColor coat, trousers, skin;
    float wide, tall; // 1 is everybody else.
    float size; // Of all of it, so that they can be told apart from a boat.
    BoatCastBoxes head, body, hand; // From the chin, the feet and the right hand.
} BoatCastPerson;

typedef struct {
    char id[BOAT_CAST_TEXT], place[BOAT_CAST_TEXT];
    char aboard[BOAT_CAST_TEXT]; // As a person's.
    float sinks;
    BoatCastSpot spot;
    bool hidden; // Until the package shows it.
    BoatCastHours hours;
    BoatCastBoxes boxes;
    // While the thing is there, what the world itself has built wholly inside this space is not
    // drawn. A SIZE of 0 clears nothing.
    struct {
        BoatVec3 base, size; // As a box.
    } clears;
} BoatCastThing;

// Either a pole of its own, TALL metres high, or the colours of what the world itself has flying
// within REACH metres. The other one is 0.
typedef struct {
    char place[BOAT_CAST_TEXT];
    BoatCastSpot spot;
    float tall, size, reach; // SIZE metres of cloth, for a pole.
    BoatColor colors[BOAT_CAST_FLAG_COLORS]; // A Nordic cross: field, edge of the cross, cross.
} BoatCastFlag;

typedef struct {
    char place[BOAT_CAST_TEXT];
    BoatVec2 position; // Simulation X/Z.
    float heading;
    bool round; // One comes in by way of BY, where there is no straight line from the sea.
    BoatVec2 by;
} BoatCastBerth;

// A small boat with what is always in it. It rides the waves, and nothing hits it.
typedef struct {
    char id[BOAT_CAST_TEXT];
    BoatModelSpec look;
    BoatCastBoxes boxes; // As somebody's aboard: to starboard, up from the waterline, ahead.
    bool hidden; // Until the package shows it. Else it lies in its first berth,
    bool sails; // or sails its route, without being told.
    BoatCastBerth berths[BOAT_CAST_BERTHS];
    unsigned berth_count; // At least 1.
    struct {
        BoatVec2 points[BOAT_CAST_ROUTE]; // It lies still at the first and the last.
        unsigned count; // 0: none.
        float speed, rest; // Metres a second, and seconds at each end.
        // The hour of the day at which it is to come to the last point, or 0 for any. It rests
        // at the first for as long as that takes.
        float hour;
    } route;
} BoatCastBoat;

// What a boat is told to do.
typedef enum {
    BOAT_CAST_AWAY,
    BOAT_CAST_LIES, // In one of its berths.
    BOAT_CAST_FOLLOWS, // The player.
    BOAT_CAST_SAILS, // Its route, back and forth.
    BOAT_CAST_ERRANDS
} BoatCastErrand;

// Zero-initialize: nobody. The lists are as long as the counts say. An ordinary assignment refers
// to the same lists without counting: see boat_cast_retain.
typedef struct {
    BoatCastPerson *people;
    BoatCastThing *things;
    BoatCastFlag *flags;
    BoatCastBoat *boats;
    BoatCastBox *boxes;
    unsigned person_count, thing_count, flag_count, boat_count, box_count;
    struct BoatCastOwners *owners; // Of the lists. NULL: there are none.
} BoatCast;

typedef struct {
    unsigned char errand, berth; // BoatCastErrand, and which berth to lie in.
    bool now; // At once, instead of sailing there where it can be seen.
    bool into; // One that follows goes into that berth, once the player comes near it.
} BoatCastOrder;

// Where a boat of the cast is.
#define BOAT_CAST_WAKE 9 // Points of what it leaves behind, BOAT_CAST_WAKE_STEP seconds apart.
#define BOAT_CAST_WAKE_STEP .6f
typedef struct {
    bool shown;
    unsigned char hull; // 1 and up: its own among those that are awake. 0: asleep, and not drawn.
    BoatVec2 position; // Simulation X/Z. Of one asleep, as it was up to a second ago.
    float heading, speed, turning; // Radians, metres and radians a second.
    float wake_age; // Seconds since WAKE[0].
    struct {
        BoatVec2 position, forward;
        float speed;
    } wake[BOAT_CAST_WAKE]; // Where its middle was, the latest first.
} BoatCastAfloat;

// Who and what is there now, as bits by index. A zero view is empty.
typedef struct {
    const BoatCast *cast; // Borrowed.
    uint64_t people[(BOAT_CAST_PEOPLE + 63) / 64]; // See boat_cast_here.
    uint64_t cross[(BOAT_CAST_PEOPLE + 63) / 64]; // Whom the player has rocked: boat_rocked.h.
    uint64_t things[(BOAT_CAST_THINGS + 63) / 64]; // See boat_cast_has.
    uint32_t flags;
    uint64_t here[(BOAT_CAST_BOATS + 63) / 64]; // The boats whose places this world has.
    BoatCastOrder orders[BOAT_CAST_BOATS];
    const BoatCastAfloat *afloat; // One for each boat, borrowed from a BoatConvoy, or NULL.
    const char *sails; // The boat of free.boats that the player is in, borrowed, or NULL.
    unsigned
        greeting_person; // 1-based index into cast->people walking to greet (skip static copy).
} BoatCastView;

static inline bool boat_cast_always(BoatCastHours hours) { return hours.from == hours.to; }

static inline bool boat_cast_out_at(BoatCastHours hours, unsigned hour)
{
    return boat_cast_always(hours)
        || (hours.from < hours.to ? hour >= hours.from && hour < hours.to
                                  : hour >= hours.from || hour < hours.to);
}

static inline bool boat_cast_here(const BoatCastView *view, unsigned person)
{
    return view->people[person / 64] >> person % 64 & 1;
}

static inline bool boat_cast_floats(const BoatCastView *view, unsigned boat)
{
    return view->here[boat / 64] >> boat % 64 & 1;
}

static inline bool boat_cast_anyone(const BoatCastView *view)
{
    uint64_t all = 0;
    for (unsigned i = 0; i < sizeof(view->people) / sizeof(*view->people); ++i)
        all |= view->people[i];
    return all != 0;
}

static inline bool boat_cast_has(const BoatCastView *view, unsigned thing)
{
    return view->things[thing / 64] >> thing % 64 & 1;
}

// An empty CAST gets lists with room for this many, all zero, and keeps its counts at 0. False
// without memory, or for more than the bounds; then it stays empty.
bool boat_cast_create(BoatCast *cast, unsigned people, unsigned things, unsigned flags,
    unsigned boats, unsigned boxes);
// Room for COUNT boxes, more or fewer than there was, but never fewer than are in use. Only for the
// one owner of CAST. False without memory, changing nothing.
bool boat_cast_box_room(BoatCast *cast, unsigned count);
// Count one more owner of the lists, for a struct that is about to be assigned; and one fewer. The
// last one frees them. Release empties CAST.
void boat_cast_retain(const BoatCast *cast);
void boat_cast_release(BoatCast *cast);
size_t boat_cast_bytes(const BoatCast *cast); // That its lists take.

// Counts, unique ids, finite and bounded values. WHY may be NULL, and gets static text.
bool boat_cast_validate(const BoatCast *cast, const char **why);
uint64_t boat_cast_digest(const BoatCast *cast);
const char *boat_cast_manner_name(BoatCastManner manner);
const char *boat_cast_errand_name(BoatCastErrand errand); // As boat.show has them.
// A recipe with changes, as boat_scene_work_boat_spec, but another length keeps its proportions.
BoatModelSpec boat_cast_look(const BoatSceneWorkBoat *changes);
// How much deeper the boat ID lies with what VIEW has aboard it, in metres.
float boat_cast_sink(const BoatCastView *view, const char *id);
// Whoever is called NAME, the first if they are several, or NULL. CAST may be NULL.
const BoatCastPerson *boat_cast_named(const BoatCast *cast, const char *name);

#endif
