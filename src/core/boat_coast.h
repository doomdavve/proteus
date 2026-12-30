#ifndef PROTEUS_BOAT_COAST_H
#define PROTEUS_BOAT_COAST_H

#include "core/boat_map.h"

// Immutable once built. Map east/Z, four metres per node. Low byte is swell
// transmission, high byte is shoreward phase advance (0..5 metres). Optional
// exposure stores incoming windward swell energy (0..255), including shore banks.
typedef struct {
    BoatVec2 origin;
    int width, height;
    uint16_t *nodes;
    uint8_t *exposure;
} BoatCoast;

bool boat_coast_init(BoatCoast *coast, const BoatMap *map);
bool boat_coast_init_wind(BoatCoast *coast, const BoatMap *map, float dir_x, float dir_z);
void boat_coast_destroy(BoatCoast *coast);

typedef struct {
    float gain, advance, exposure;
    BoatVec2 gain_gradient, advance_gradient; // Simulation X/Z.
} BoatCoastSample;

BoatCoastSample boat_coast_sample(const BoatCoast *coast, BoatVec2 position);
BoatCoastSample boat_coast_sample_blend(
    const BoatCoast *coast, const BoatCoast *next, float blend, BoatVec2 position);

// Only the 80 m displaced patch and 64 m foam history need the field on GPU.
// Pack eight nodes per uint4. The window slides on fixed grid lines.
typedef struct {
    float rect[4];
    uint32_t nodes[48 * 48 / 2];
} BoatCoastWindow;
void boat_coast_window(BoatCoastWindow *out, const BoatCoast *coast, BoatVec2 render_center);
void boat_coast_window_blend(BoatCoastWindow *out, const BoatCoast *coast, const BoatCoast *next,
    float blend, BoatVec2 render_center);

#endif
