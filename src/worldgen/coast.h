#ifndef PROTEUS_COAST_H
#define PROTEUS_COAST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Invented coasts: a height field from a seed, the islands and passages in it, and where a village,
// a marina or a fishing harbour fits. A seed has numbered candidates; the first accepted one is its
// coast. The same input gives the same coast wherever sin, cos, atan2 and pow agree.

// A square crop inside a halo, in cells of CELL metres. Arrays have SIDE x SIDE entries, row by
// row: crop + 2 * halo cells with a border of one cell, which is neither land nor water.
typedef struct {
    int32_t crop, halo, cell;
} CoastGrid;

enum {
    COAST_ROLES = 4,
    COAST_SITES = 30, // Most sites of one role.
    COAST_RETRIES = 6, // Candidates after the first.
    COAST_WATER = 0,
    COAST_LAND = 1,
    COAST_BORDER = 2
};
typedef enum { COAST_VILLAGE, COAST_MARINA, COAST_FISHING, COAST_BOATHOUSE } CoastRole;

// What a candidate's seed decides about its coast.
typedef struct {
    double coverage, clustering, scale_exponent, grain_aspect, ridge_strength, inlet_reach;
    double exposure, detail;
    int32_t cluster_count, scale_max_m, grain_deg, exposure_deg, grain_wave_m;
} CoastControls;

typedef struct {
    int32_t x, y, score;
    int32_t approach; // The water cell in front.
} CoastSite;

typedef struct {
    CoastSite sites[COAST_SITES];
    int32_t count, candidates;
    int32_t separated; // Places that keep their distance, those past the most sites included.
} CoastSites;

typedef struct {
    int32_t cells, crop_cells, breadth_m;
    bool halo; // Reaches the outermost ring, so its true size is unknown.
    bool substantial;
} CoastIsland;

typedef struct {
    int32_t mid, ends[2]; // Cells.
    int32_t length_m, width_m, angle_deg;
    int32_t banks[2]; // Islands.
    int32_t component; // Of the 6 m hull's water.
    int32_t first, count; // Its cells in Coast.passage_cells, from the second end to the first.
    double straightness;
    bool separating; // Between two substantial islands.
} CoastPassage;

typedef enum {
    COAST_JOURNEY_OK,
    COAST_JOURNEY_NO_LAUNCH,
    COAST_JOURNEY_LAUNCH_SHUT, // The launch is not in clear water.
    COAST_JOURNEY_FEW_PASSAGES,
    COAST_JOURNEY_FEW_ISLANDS
} CoastJourneyFault;

typedef struct {
    CoastJourneyFault fault;
    int32_t role, launch, component; // Role -1 for a given launch. Launch -1 without one.
    int32_t passages, islands; // Reached from the launch.
    bool grid_like; // Parallel tracks, which no coast should be.
} CoastJourney;

// Everything about one coast. Arrays belong to it.
typedef struct {
    CoastGrid grid;
    int32_t side, cells;
    int32_t *height; // Millimetres above the sea; 0 and below is water.
    uint8_t *kind; // COAST_WATER, COAST_LAND or COAST_BORDER.
    int32_t *land; // Island number, 1 for the largest, or 0.
    int32_t *clear_m; // From water to the nearest land.
    uint8_t *pass6, *pass10; // Water for a 6 m and a 10 m hull, away from the crop's edge.
    int32_t *open; // The number of a cell's connected 6 m water, 1 for the largest, or 0.
    int32_t *fetch; // The longest run over water in eight directions, cells.
    uint8_t *enclosed; // How many of the eight meet land nearby.
    CoastIsland *islands; // Island 1 first.
    CoastPassage *passages; // By row, then column.
    int32_t *passage_cells, *path; // Path: cells of the journey.
    int32_t island_count, passage_count, path_count;
    int32_t water_bodies, open_bodies; // All, and those of 50 cells or more for a 6 m hull.
    int32_t median_fetch; // Eight times the mean run, cells.
    CoastSites roles[COAST_ROLES];
    CoastJourney journey;
    bool islands_ok, journey_ok, capacity_ok;
    // Set by coast_candidate.
    CoastControls controls;
    uint32_t seed; // Of the candidate.
    int32_t sea_level, variants, skerries;
    bool detail_withheld; // Every fine shore broke a gate.
} Coast;

typedef enum { COAST_DONE, COAST_BAD_INPUT, COAST_NO_MEMORY } CoastStatus;

// Free with coast_free, which accepts a zeroed coast. Failure leaves COAST zeroed.
// Candidate INDEX of SEED, with its islets and fine shore if DETAIL. See coast_accepted.
CoastStatus coast_candidate(
    CoastGrid grid, uint32_t seed, int32_t index, bool detail, Coast *coast);
// The islands, passages and sites of any HEIGHT field. LAUNCH is a cell, or -1 to choose one.
// Boats keep BOUNDARY_M from the edge of the crop.
CoastStatus coast_analyse(
    CoastGrid grid, const int32_t *height, int32_t launch, int32_t boundary_m, Coast *coast);
bool coast_accepted(const Coast *coast);
void coast_free(Coast *coast);

// Parts of a candidate, for tools and tests. Fields have coast_cells(GRID) entries.
uint32_t coast_candidate_seed(uint32_t seed, int32_t index);
int32_t coast_cells(CoastGrid grid); // 0 for a grid no coast fits.
CoastStatus coast_heights(CoastGrid grid, uint32_t seed, int32_t *height, int32_t *sea_level);
// Indents the shore of HEIGHT, but not near marked cells of KEEP, which may be NULL.
CoastStatus coast_fine_shore(
    CoastGrid grid, uint32_t seed, const uint8_t *keep, const int32_t *height, int32_t *out);
CoastStatus coast_skerries(
    CoastGrid grid, uint32_t seed, const uint8_t *keep, int32_t *height, int32_t *count);
// Squared distance in cells to the nearest marked cell of SOURCE.
CoastStatus coast_distance(CoastGrid grid, const uint8_t *source, int64_t *squared);

#endif
