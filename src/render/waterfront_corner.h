#ifndef PROTEUS_WATERFRONT_CORNER_H
#define PROTEUS_WATERFRONT_CORNER_H

#include "core/boat_map.h"
#include "core/boat_map_tiles.h"
#include "core/waterfront_outer.h"
#include "render/renderer3d.h"

// Static city dressing: the authored cafe at OSM way 282574767 and a map-constrained
// kit distributed along streets, exterior facades, and quays. Placements are artistic.
// Corners use the same ordering as the renderer's unit cube.
typedef struct {
    BoatVec3 vertices[8];
    BoatColor color;
    bool emissive;
    bool waterline; // Wall fittings also drawn by the software reference.
} WaterfrontCornerBox;

// A space, as a box at ORIGIN turned by HEADING, where nothing of the map's static scenery is drawn
// that lies wholly inside.
#define WATERFRONT_CLEARINGS 8

typedef struct {
    BoatVec3 origin;
    float heading;
    BoatVec3 low, high; // Before it is turned.
} WaterfrontClearing;

// Whether CLEARING holds the whole of the triangle A, B, C.
bool waterfront_clearing_holds(
    const WaterfrontClearing *clearing, BoatVec3 a, BoatVec3 b, BoatVec3 c);

// One scene's map-bound scenery, built for the description it borrows (NULL: the basin, which
// has none). MAP is the location's compiled description; FULL is what is drawn for it
// (boat_scenery_drawn: its loaded scenery pack), and every mesh read uses FULL. Frontages, quays
// and forecourts are derived from the map. The authored river kit
// (cafe, street furniture, crane and bridge deck) belongs to the maps that hold the river crop:
// RIVER is set for waterfront_city_river_map and for a map with a kit ground (the outer map).
// There GROUND is that ground, and the whole kit, the derived frontages, quays and forecourts
// included, is laid out exactly as on the river map and then set on GROUND. Each CPU/GPU view
// owns one. Never copy an initialized scenery; borrow it by pointer. TILES is the map's
// land-only catalogue at TILE_SIZE, which both renderers cull by; it is empty for the basin.
typedef struct {
    const BoatMapDescription *map;
    const BoatMapDescription *full; // Water, land, buildings, bridge; borrowed. NULL: the basin.
    uint64_t generation; // MAP's when it was bound, borrowed until destroy.
    bool ready, river;
    WaterfrontGround ground;
    WaterfrontCornerBox *boxes;
    BoatBoundingBox *bounds; // Per-box world bounds for clearance queries.
    size_t count;
    float tile_size;
    BoatMapTiles tiles;
    // What the CPU renderer leaves out of FULL; the caller sets it for each frame. The GPU's is in
    // the scene frame.
    const WaterfrontClearing *clearings;
    int clearing_count;
} WaterfrontScenery;

// Default render tile edge, in metres: 1024 m in the A2.3 matrix, 2048 m since the outer
// follow-up to P3, where GPU time followed submissions more than triangles.
#define WATERFRONT_TILE_SIZE 2048.0f

// Fails, leaving the scenery zeroed, for a missing or empty mesh, a compiled map whose scenery is
// not loaded (on the outer map, the river's too, which lays out the kit), allocation failure or
// more than 16384 boxes. A NULL map succeeds without allocation.
bool waterfront_scenery_init(WaterfrontScenery *scenery, const BoatMapDescription *map);
// The same with a chosen positive render tile size, for comparisons. Rebinding keeps the size.
bool waterfront_scenery_init_tiled(
    WaterfrontScenery *scenery, const BoatMapDescription *map, float tile_size);
// Safe on a zeroed, failed or destroyed scenery.
void waterfront_scenery_destroy(WaterfrontScenery *scenery);
// Keep a ready scenery of MAP, or rebuild it for MAP.
bool waterfront_scenery_bind(WaterfrontScenery *scenery, const BoatMapDescription *map);
// The kit's ground under renderer X/Z: GROUND, or the river's 3.5 m without one.
float waterfront_scenery_ground(const WaterfrontScenery *scenery, float x, float z);
// An unready scenery is never clear.
bool waterfront_scenery_clear(const WaterfrontScenery *scenery, BoatVec3 position, float clearance);
// Authored cafe frame (river crop coordinates), used for its light.
BoatVec3 waterfront_corner_position(float u, float height, float v);

// Imported building walls and roofs, by their bake colours (tools/prepare_waterfront.py). The
// renderers measure facades and windows from a wall's own base, so a building may stand on
// terrain at any height (the outer map) as well as on the river's 3.5 m ground.
bool waterfront_building_wall(BoatColor color);
bool waterfront_building_roof(BoatColor color);
// A wall triangle of an imported building the renderers draw as a facade: upright and at least
// 5.5 m tall. The GPU renderer measures its windows, finish and ambient occlusion from its base.
bool waterfront_facade_triangle(BoatVec3 a, BoatVec3 b, BoatVec3 c, BoatColor color);
// A generated wall triangle a,c,b (base corners a and b, c above b) of an imported building,
// tall enough for windows. Window rows start 1.5 m above a.
bool waterfront_window_wall(BoatColor color, BoatVec3 a, BoatVec3 c, BoatVec3 b);
// The window in COLUMN and FLOOR of wall triangle TRIANGLE: its daytime glass, and whether it
// is occupied (lit as the window light rises). Both renderers derive windows from this.
unsigned int waterfront_window_seed(size_t triangle, int column, int floor);
BoatColor waterfront_window_glass(unsigned int seed);
bool waterfront_window_occupied(unsigned int seed);

// Migrated buildings (scenery pack v2 records, scenery/boat_scenery.h) carry explicit roles
// instead of the colour and geometry conventions above. ROLE is the BoatSceneryRole of a
// triangle (0 for a pack without records or an unmigrated building, which keeps the legacy
// classification); a migrated building never gets generic windows: its facade records do.
// A facade triangle: a WALL-role wall that is upright, or by the legacy rule for ROLE 0.
bool waterfront_facade_role(
    unsigned char role, BoatVec3 a, BoatVec3 b, BoatVec3 c, BoatColor color);

#endif
