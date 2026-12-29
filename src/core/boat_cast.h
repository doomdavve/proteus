#ifndef PROTEUS_BOAT_CAST_H
#define PROTEUS_BOAT_CAST_H

// The people a package names and the things around them: where they are and what they look like,
// put together from boxes. Data only; render/boat_cast_view draws it.
#include "core/geometry3d.h"

#include <stdbool.h>
#include <stdint.h>

#define BOAT_CAST_PEOPLE 24
#define BOAT_CAST_THINGS 64
#define BOAT_CAST_FLAGS 12
#define BOAT_CAST_BOXES 1536 // Of all of them together.
#define BOAT_CAST_TEXT 24 // Ids and names, with the terminator.
#define BOAT_CAST_REACH 350.0f // Metres from their place that they may be.
#define BOAT_CAST_FLAG_COLORS 3
#define BOAT_CAST_CLEARINGS 8 // Things that clear a space.

typedef struct {
    BoatVec3 base; // The middle of its underside: X to the side, Y up, Z ahead.
    BoatVec3 size;
    float lean; // Radians about X.
    BoatColor color;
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
    BOAT_CAST_MANNERS
} BoatCastManner;

typedef struct {
    float x, y, z; // Simulation X/Z, and the height of what they stand on.
    float heading; // Radians, as a boat's: 0 faces -Z.
} BoatCastSpot;

typedef struct {
    char id[BOAT_CAST_TEXT], place[BOAT_CAST_TEXT];
    char name[BOAT_CAST_TEXT]; // As in quay.say {who}, which then shows their portrait.
    BoatCastSpot spot;
    BoatCastManner manner;
    bool hidden; // Until the package shows them.
    BoatColor coat, trousers, skin;
    float wide, tall; // 1 is everybody else.
    float size; // Of all of it, so that they can be told apart from a boat.
    BoatCastBoxes head, body, hand; // From the chin, the feet and the right hand.
} BoatCastPerson;

typedef struct {
    char id[BOAT_CAST_TEXT], place[BOAT_CAST_TEXT];
    BoatCastSpot spot;
    bool hidden; // Until the package shows it.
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
    BoatCastPerson people[BOAT_CAST_PEOPLE];
    BoatCastThing things[BOAT_CAST_THINGS];
    BoatCastFlag flags[BOAT_CAST_FLAGS];
    BoatCastBox boxes[BOAT_CAST_BOXES];
    unsigned person_count, thing_count, flag_count, box_count;
} BoatCast;

// Who and what is there now, as bits by index. A zero view is empty.
typedef struct {
    const BoatCast *cast; // Borrowed.
    uint32_t people, flags;
    uint64_t things;
} BoatCastView;

// Counts, unique ids, finite and bounded values. WHY may be NULL, and gets static text.
bool boat_cast_validate(const BoatCast *cast, const char **why);
uint64_t boat_cast_digest(const BoatCast *cast);
const char *boat_cast_manner_name(BoatCastManner manner);
// Whoever is called NAME, the first if they are several, or NULL. CAST may be NULL.
const BoatCastPerson *boat_cast_named(const BoatCast *cast, const char *name);

#endif
