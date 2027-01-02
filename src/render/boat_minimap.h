#ifndef PROTEUS_BOAT_MINIMAP_H
#define PROTEUS_BOAT_MINIMAP_H

#include "core/boat_explored.h"
#include "core/boat_location.h"
#include "core/boat_marks.h"
#include "core/boat_types.h"
#include "core/boat_voyage.h"
#include "platform/boat_image.h"

// North-up nautical chart of a mapped location: the whole map baked once in paper-chart colours
// (buff land, built-up tint, black coastline, white water with a blue nearshore band) inside a
// neat line graduated in minutes of latitude and longitude, then composed with the own-ship
// symbol, landmarks, charted marks and any voyage's anchorages, destination and caution area.
// Everything is drawn on the CPU into scene-pixel top-left RGBA8 BoatImages, which callers upload
// and composite at scene resolution before integer scaling.
//
// A generated world gets a cartoon chart instead, after the film of a world being made: green
// hills, running surf, houses that bounce into place, the craft of the world where they are now
// and the player's own track.
#define BOAT_MINIMAP_TRIM 3 // Neat line, graduation band and inner line, in pixels.

enum { BOAT_MINIMAP_TRAIL = 160, BOAT_MINIMAP_KINDS = 32, BOAT_MINIMAP_CLOSER = 4 };

typedef enum {
    BOAT_MINIMAP_HIDDEN,
    BOAT_MINIMAP_CHART, // Labelled chart in the top-right corner, showing the whole map.
    BOAT_MINIMAP_CLOSE, // Same frame, zoomed in round the boat. Only generated worlds have it.
    BOAT_MINIMAP_MODES
} BoatMinimapMode;

typedef struct {
    BoatImage base; // Baked land and water inside the trim; markers are composed onto FRAME.
    BoatImage frame; // The latest composition, trim included.
    unsigned char *shade; // A generated world's land and depths, per pixel of BASE; else NULL.
    int lair_x, lair_y; // Frame pixel in the middle of its widest water, for what lives there.
    int origin_x, origin_y; // The close layer: the pixel of the sheet at its top-left corner.
    float scale; // Pixels per metre.
    BoatVec2 north_west; // Map east/north at the base image's top-left corner.
} BoatMinimapLayer;

typedef struct {
    short x, top; // The name's middle and upper edge; TOP 0 without room.
} BoatMinimapName;

typedef struct {
    BoatVec2 place; // Simulation X/Z of the place where it lies.
    BoatColor hull;
} BoatMinimapBoat;

// Caller-owned; zero-initialized is an empty minimap that composes nothing. Owns its layer
// BoatImage buffers; release with boat_minimap_destroy.
typedef struct {
    const BoatWorldDefinition *location;
    uint64_t generation; // Of the location's map, borrowed until destroy.
    // A room's objective marks (P5d), drawn by every compose; NULL or empty draws none. The caller
    // owns the set and may change it between compositions.
    const BoatMarkSet *room_marks;
    // What the player has seen of a generated world, borrowed like the marks: the rest is blank
    // paper. NULL shows everything.
    const BoatExplored *explored;
    BoatRect extent; // Of the chart, simulation X/Z.
    // Of a generated world, on the large charts, borrowed like the marks: the water that the player
    // has sailed, and the way that Pip would steer, to the place it ends at. NULL: none.
    const BoatExplored *sailed;
    const BoatVec2 *way;
    unsigned way_count;
    // On every chart of a generated world, borrowed like the marks: the player's other boats. Each
    // is drawn on the water by its place, once that has been seen.
    const BoatMinimapBoat *boats;
    unsigned boat_count;
    const char *bound; // The name of a place to ring, if it is on the chart.
    // Set by the caller before each composition of a generated world's chart. TIME is the world's,
    // which places its craft. CLOCK is unpaused seconds, for the surf and the rest that moves by
    // itself; at zero the chart is at rest.
    double time, clock;
    // Continuous zoom [1, BOAT_MINIMAP_CLOSER] and optional world-space focus (simulation X/Z)
    // for BOAT_MINIMAP_CLOSE. When zoom <= 1, BOAT_MINIMAP_CLOSE defaults to BOAT_MINIMAP_CLOSER.
    // When pinned is false, the view follows the boat.
    float zoom;
    bool pinned;
    BoatVec2 focus;
    double opened; // CLOCK when the mode last changed.
    BoatMinimapMode shown;
    BoatVec2 trail[BOAT_MINIMAP_TRAIL]; // Where the boat has been, simulation X/Z, oldest first.
    int trail_count;
    unsigned char kinds[BOAT_MINIMAP_KINDS]; // What the first places are.
    BoatMinimapName names[BOAT_MINIMAP_KINDS]; // On the 1x chart.
    BoatMinimapName mid_names[BOAT_MINIMAP_KINDS]; // At 2x zoom.
    BoatMinimapName close_names[BOAT_MINIMAP_KINDS]; // On the 4x sheet.
    double found[BOAT_MINIMAP_KINDS]; // CLOCK when they came on the chart; below 0, not yet.
    BoatMinimapLayer layers[BOAT_MINIMAP_MODES]; // Index BOAT_MINIMAP_HIDDEN is unused.
    // The whole world, BOAT_MINIMAP_CLOSER times as large as the chart. The close layer is a
    // window on it that follows the boat. It has no frame.
    BoatMinimapLayer sheet;
} BoatMinimap;

// Draws the location's loaded scenery (boat_scenery_drawn). Fails for an unmapped location, one
// whose scenery is not loaded, a closed run-time world, or on allocation failure, leaving the
// minimap zeroed.
bool boat_minimap_init(BoatMinimap *minimap, const BoatWorldDefinition *location);
// Safe on a zeroed, failed or already destroyed minimap.
void boat_minimap_destroy(BoatMinimap *minimap);
bool boat_minimap_ready(const BoatMinimap *minimap);
// Whether the map has a zoomed close-up (generated worlds do).
bool boat_minimap_can_zoom(const BoatMinimap *minimap);
// The size of MODE's frame in scene pixels, with no place yet (boat_hud_layout.h gives it one);
// empty when hidden or unready.
BoatRect boat_minimap_bounds(const BoatMinimap *minimap, BoatMinimapMode mode);
// Frame pixel of simulation X/Z POSITION in MODE's frame, trim included. The close layer's is that
// of its latest composition.
BoatVec2 boat_minimap_project(const BoatMinimap *minimap, BoatMinimapMode mode, BoatVec2 position);
// Simulation X/Z at frame pixel PIXEL in MODE's frame, trim included (inverse of project).
BoatVec2 boat_minimap_unproject(const BoatMinimap *minimap, BoatMinimapMode mode, BoatVec2 pixel);
// Compose MODE's frame for a boat at simulation X/Z POSITION with HEADING (forward is
// (sin, -cos)); VOYAGE may be NULL or routeless. Returns NULL when hidden or unready; the boat's
// track is kept all the same, so call it every frame. The
// returned BoatImage stays owned by the minimap (never pass to boat_image_free) and remains valid
// until the next composition or destruction.
const BoatImage *boat_minimap_compose(BoatMinimap *minimap, BoatMinimapMode mode,
    const BoatVoyage *voyage, BoatVec2 position, float heading);

#endif
