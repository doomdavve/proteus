#ifndef PROTEUS_BOAT_CHART_SAVE_H
#define PROTEUS_BOAT_CHART_SAVE_H

// The player's chart of one world, or the water sailed there, and its file, which keeps itself up
// to date.
#include "core/boat_explored.h"

#define BOAT_CHART_SAVE_SECONDS 10.0 // Between writes while there is something new.

typedef struct {
    BoatExplored explored;
    char path[1100]; // "" keeps nothing.
    unsigned kept; // Cells in the file.
    double written_at;
    bool failed; // The last write; reported once.
} BoatChartSave;

// Start on the chart of EXTENT (simulation X/Z) with what PATH (boat_world_file), or else its
// backup, has seen. PATH may be NULL or "". A damaged file is set aside.
void boat_chart_open(BoatChartSave *chart, BoatRect extent, const char *path, double now);
// The same for the water that the player has sailed, which has a file of its own.
void boat_chart_open_sailed(BoatChartSave *chart, BoatRect extent, const char *path, double now);
// Look round from POSITION at NOW seconds, and write when it is time.
void boat_chart_look(BoatChartSave *chart, BoatVec2 position, double now);
// Write what is new.
void boat_chart_close(BoatChartSave *chart);

#endif
