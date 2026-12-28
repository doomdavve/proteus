#ifndef PROTEUS_BOAT_CHART_SAVE_H
#define PROTEUS_BOAT_CHART_SAVE_H

// The player's chart of one world and its file, which keeps itself up to date.
#include "core/boat_explored.h"

#define BOAT_CHART_SAVE_SECONDS 10.0 // Between writes while there is something new.

typedef struct {
    BoatExplored explored;
    char path[1100]; // "" keeps nothing.
    unsigned kept; // Cells in the file.
    double written_at;
    bool failed; // The last write; reported once.
} BoatChartSave;

// The file of the world ID below DATA_DIRECTORY: beside the pack for one the player made (MADE),
// where renaming and deleting it (boat_made_worlds.h) find the chart too.
bool boat_chart_save_path(
    const char *data_directory, const char *id, bool made, char *path, size_t size);
// Start on the chart of EXTENT (simulation X/Z) with what PATH, or else its backup, has seen. PATH
// may be NULL or "". A damaged file is set aside.
void boat_chart_open(BoatChartSave *chart, BoatRect extent, const char *path, double now);
// Look round from POSITION at NOW seconds, and write when it is time.
void boat_chart_look(BoatChartSave *chart, BoatVec2 position, double now);
// Write what is new.
void boat_chart_close(BoatChartSave *chart);

#endif
