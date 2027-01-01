#ifndef PROTEUS_BOAT_CONVOY_H
#define PROTEUS_BOAT_CONVOY_H

// The boats of a cast under way: behind the player, along their routes, and to and from their
// berths. They are to look at. They keep to water that the player has been through, or that is
// clear, and out of the way of the player and of each other. Only their wakes move the player.
// Fixed steps of simulated time: the same input gives the same motion.
//
// Only those near the player are awake. The others are where their timetable has them, pass through
// each other, and raise no waves.
#include "core/boat_cast.h"
#include "core/boat_map.h"
#include "core/boat_scene_definition.h"
#include "core/boat_wake_crowd.h"

#define BOAT_CONVOY_CRUMBS 1024 // Points of the player's trail that are remembered...
#define BOAT_CONVOY_CRUMB 2.0f // ...this many metres apart.
#define BOAT_CONVOY_STEP (1.0 / 30)
#define BOAT_CONVOY_AWAKE 64 // Boats at once: whoever follows the player, then the nearest.
#define BOAT_CONVOY_WAKES 1500.0f // Metres from the player where a boat wakes up...
#define BOAT_CONVOY_SLEEPS 1600.0f // ...and falls asleep.
#define BOAT_CONVOY_UNSEEN 250.0f // Metres from the player where a boat may come and go.

typedef struct {
    BoatVec2 position; // Simulation X/Z.
    float heading;
    float length, beam;
} BoatConvoyPlayer;

typedef struct {
    const BoatMap *map; // Ready, borrowed for the call.
    const BoatSceneDefinition *life; // Moored boats to keep off, or NULL.
} BoatConvoyWater;

typedef struct {
    unsigned char state, berth; // Where it is on its errand, and the berth it lies in or makes for.
    bool astern; // Backing out of a berth.
    unsigned char hull; // As BoatCastAfloat.hull.
    unsigned turn; // Followers keep the order in which they set out.
    float stuck; // Seconds that it has got no further because of others.
    // Seconds since it last got on, and where that was: on its way in, in metres of the trail; on
    // its route, by its clock.
    float held;
    double got;
    BoatVec2 at, was, velocity; // Its middle now and a step ago; smoothed metres a second.
    float heading, heading_was, turning;
    BoatVec2 off, drift; // From its path, and how fast that changes.
    double along; // Metres along its path, on the scale of the trail.
    float speed; // Along it.
    float open; // How much of its place to the side there is room for, 0 to 1.
    float left; // Metres since it left its berth.
    // The path may begin and end with a straight line: from FROM to the trail at JOIN, and from
    // the trail at LEAVE to TO.
    bool joining, leaving;
    BoatVec2 from, to;
    bool round; // The last line has a corner, at BY.
    BoatVec2 by;
    double join, leave;
    double clock; // Of its route, at TIME for one that is awake, else at LOOKED.
    double looked;
    BoatCastAfloat wake; // Only the wake.
} BoatConvoyBoat;

// Zero-initialize. Never copy while a view borrows SHOWN, or water WAKES.
typedef struct {
    const BoatCast *cast; // Whose boats these are.
    bool started;
    double time; // Of the last step.
    unsigned steps, turns;
    double set_out; // When the last boat left its berth.
    // The trail, evenly spaced: crumb N is in slot N % BOAT_CONVOY_CRUMBS. TAIL is the oldest one,
    // HEAD the one after the last, and those before DONE have been smoothed into PATH.
    BoatVec2 trail[BOAT_CONVOY_CRUMBS], path[BOAT_CONVOY_CRUMBS];
    float smooth[BOAT_CONVOY_CRUMBS];
    long tail, head, done;
    BoatConvoyPlayer player;
    BoatVec2 player_velocity;
    float player_heading, player_turning; // A step ago; smoothed radians a second.
    float player_speed; // Along the trail, smoothed.
    double player_along;
    BoatConvoyBoat boats[BOAT_CAST_BOATS];
    unsigned short awake[BOAT_CONVOY_AWAKE]; // Their indices, rising.
    unsigned awake_count;
    BoatCastAfloat shown[BOAT_CAST_BOATS];
    BoatWakeCrowd wakes; // For BoatWater.crowd.
} BoatConvoy;

// Follow what CAST tells the boats to do, up to TIME seconds. Time that goes back, or leaps, begins
// anew: then each is where it is going.
void boat_convoy_update(BoatConvoy *convoy, const BoatCastView *cast, const BoatConvoyWater *water,
    BoatConvoyPlayer player, double time);

// Metres between two hulls; negative when they overlap.
float boat_convoy_gap(BoatVec2 a, float heading_a, float length_a, float beam_a, BoatVec2 b,
    float heading_b, float length_b, float beam_b);
// Whether BOAT can sail all of its route without coming nearer to land or to what is moored than
// its own beam. It may lie closer at the ends.
bool boat_convoy_route_clear(const BoatCastBoat *boat, const BoatConvoyWater *water);

#endif
