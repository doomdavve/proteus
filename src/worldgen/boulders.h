#ifndef PROTEUS_BOULDERS_H
#define PROTEUS_BOULDERS_H

#include "worldgen/settle.h"

// Low rocks along the shoreline, on the shore and half in the water. They only dress the world: the
// water, collision and navigation do not know them. Simulation coordinates.

typedef struct {
    double every_m; // Shore per cluster, on average.
    double small_m, large_m; // Radii.
    double tone; // How much the rocks differ in brightness, 0 to 255.
    SettleColour colour;
} BoulderStyle;

typedef struct {
    double x, y, z;
} BoulderPoint;

// A shoreline edge A-B at height 0 and the third corner of its land triangle.
typedef struct {
    BoulderPoint a, b, inland;
} BoulderShore;

typedef struct {
    double x, z, radius, height;
    double ground; // It stands on this.
    double level, slope_x, slope_z; // The land's plane at (x, z).
    double spin, stretch, tone; // Tone from -1 to 1.
    double shape[12];
    int32_t sides;
} Boulder;

typedef struct {
    Boulder *rocks;
    size_t count, capacity;
} Boulders;

typedef struct {
    BoulderPoint corners[3];
    SettleColour colour;
} BoulderFace;

enum { BOULDER_FACES = 28 }; // Most of one rock.

// Scatter clusters along the shore: boulder beaches and bare stretches, only at the foot of a
// cliff, and well clear of KEEP_OUT and PATHS. Free the rocks with boulders_free, also after a
// failure, which is false for a bad style or without memory.
bool boulders_place(const BoulderStyle *style, uint32_t seed, const BoulderShore *shore,
    size_t shore_count, const SiteRect *keep_out, size_t rect_count, const SettleLine *paths,
    size_t path_count, Boulders *boulders);
void boulders_free(Boulders *boulders);

// The faces of a rock. Returns their number.
int boulder_faces(const Boulder *rock, const BoulderStyle *style, BoulderFace out[BOULDER_FACES]);

// The faces of all rocks, or of an even selection if they are more than ROOM. FACES has space for
// ROOM. Returns the number of faces and sets DRAWN to that of the rocks.
size_t boulders_mesh(const Boulders *boulders, const BoulderStyle *style, size_t room,
    BoulderFace *faces, size_t *drawn);

#endif
