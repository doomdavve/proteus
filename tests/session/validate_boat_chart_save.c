// The chart that remembers: what a boat sees, its record, and the file that keeps itself.
#include "platform/boat_file.h"
#include "session/boat_chart_save.h"
#include "session/boat_made_worlds.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            fprintf(stderr, "chart save check failed at %d: %s\n", __LINE__, #condition);          \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)

static const BoatRect extent = { -3000, -1000, 8000, 4000 };
static BoatChartSave chart;
static unsigned char bytes[BOAT_EXPLORED_BYTES];

static void check_looking(void)
{
    static BoatExplored e, other;
    CHECK(!boat_explored_init(&e, (BoatRect) { 0, 0, 0, 5 }));
    CHECK(!boat_explored_look(&e, (BoatVec2) { 0 }) && !boat_explored_seen(&e, (BoatVec2) { 0 }));
    CHECK(boat_explored_init(&e, extent) && !e.count);
    CHECK(boat_explored_look(&e, (BoatVec2) { 100, 200 }));
    CHECK(!boat_explored_look(&e, (BoatVec2) { 101, 200 }));
    const float in = BOAT_EXPLORED_SIGHT - 2 * e.cell, out = BOAT_EXPLORED_SIGHT + 2 * e.cell;
    for (int n = 0; n < 12; ++n) {
        const float x = cosf((float)n * .5236f), z = sinf((float)n * .5236f);
        CHECK(boat_explored_seen(&e, (BoatVec2) { 100 + in * x, 200 + in * z }));
        CHECK(!boat_explored_seen(&e, (BoatVec2) { 100 + out * x, 200 + out * z }));
    }
    // Off the chart and nowhere at all.
    CHECK(!boat_explored_look(&e, (BoatVec2) { 1e30f, -1e30f }));
    CHECK(!boat_explored_look(&e, (BoatVec2) { NAN, 0 }));
    CHECK(!boat_explored_seen(&e, (BoatVec2) { NAN, 0 }));
    CHECK(!boat_explored_seen(&e, (BoatVec2) { -3001, 0 }));

    const size_t size = boat_explored_encode(&e, bytes, sizeof(bytes));
    CHECK(size && !boat_explored_encode(&e, bytes, size - 1));
    CHECK(boat_explored_init(&other, extent) && boat_explored_decode(&other, bytes, size));
    CHECK(other.count == e.count && !memcmp(other.seen, e.seen, sizeof(e.seen)));
    // Another grid over the same water keeps it, give or take a cell.
    CHECK(boat_explored_init(&other, (BoatRect) { -3400, -1200, 9000, 4400 }));
    CHECK(boat_explored_decode(&other, bytes, size));
    CHECK(boat_explored_seen(&other, (BoatVec2) { 100, 200 + in - other.cell }));
    CHECK(!boat_explored_seen(&other, (BoatVec2) { 100, 200 + out + other.cell }));
    // Any damage is refused whole.
    const unsigned before = other.count;
    for (size_t n = 0; n < size; n += n < 40 ? 1 : 97) {
        bytes[n] ^= 0x41;
        CHECK(!boat_explored_decode(&other, bytes, size));
        bytes[n] ^= 0x41;
    }
    for (size_t n = 0; n < size; n += 131)
        CHECK(!boat_explored_decode(&other, bytes, n));
    CHECK(other.count == before);
}

// Sailed water is a narrow band, in a file of its own, and no cell of it is lost over the years.
static void check_sailed(const char *data)
{
    char path[1100];
    CHECK(boat_world_file(data, "lofoten", false, BOAT_MADE_SAILED, path, sizeof(path)));
    boat_file_remove_save(path);
    boat_chart_open_sailed(&chart, extent, path, 0);
    CHECK(chart.explored.cell == BOAT_SAILED_CELL);
    for (int n = 0; n <= 100; ++n)
        boat_chart_look(&chart, (BoatVec2) { 10.f * (float)n, 300 }, 1);
    for (int n = 0; n <= 1000; n += 7) {
        const float x = (float)n;
        CHECK(boat_explored_seen(&chart.explored, (BoatVec2) { x, 300 + 20 }));
        CHECK(boat_explored_seen(&chart.explored, (BoatVec2) { x, 300 - 20 }));
        CHECK(!boat_explored_seen(&chart.explored, (BoatVec2) { x, 300 + 45 }));
        CHECK(!boat_explored_seen(&chart.explored, (BoatVec2) { x, 300 - 45 }));
    }
    const unsigned count = chart.explored.count;
    boat_chart_close(&chart);
    for (int n = 0; n < 3; ++n) {
        boat_chart_open_sailed(&chart, extent, path, 0);
        CHECK(chart.kept == count && chart.explored.count == count);
        chart.kept = 0; // Write it again.
        boat_chart_close(&chart);
    }
    CHECK(boat_file_remove_save(path));
}

static void check_file(const char *data)
{
    char path[1100], folder[1024], moved[1100], backup[1200];
    CHECK(!boat_world_file(data, "lofoten", false, BOAT_MADE_CHART, path, 4));
    CHECK(boat_world_file(data, "lofoten", false, BOAT_MADE_CHART, path, sizeof(path)));
    boat_file_remove_save(path);

    boat_chart_open(&chart, extent, path, 100);
    boat_chart_look(&chart, (BoatVec2) { 0, 0 }, 101);
    CHECK(!boat_file_exists(path)); // Not at once.
    boat_chart_look(&chart, (BoatVec2) { 0, 0 }, 100 + BOAT_CHART_SAVE_SECONDS);
    CHECK(boat_file_exists(path) && chart.kept == chart.explored.count);
    const unsigned first = chart.kept;
    boat_chart_look(&chart, (BoatVec2) { 1500, 0 }, 101 + BOAT_CHART_SAVE_SECONDS);
    CHECK(chart.kept == first && chart.explored.count > first);
    boat_chart_close(&chart);
    boat_chart_open(&chart, extent, path, 0);
    CHECK(chart.kept > first && chart.kept == chart.explored.count);
    const unsigned second = chart.kept;
    boat_chart_close(&chart);

    // A damaged file is set aside and its backup used.
    CHECK(boat_file_write_atomic(path, "damaged", 7));
    boat_chart_open(&chart, extent, path, 0);
    CHECK(chart.explored.count == second && !chart.kept && !boat_file_exists(path));
    boat_chart_close(&chart);
    CHECK(boat_file_exists(path));
    CHECK(boat_file_remove_save(path));

    // No path, no file, but still a chart.
    boat_chart_open(&chart, extent, NULL, 0);
    boat_chart_look(&chart, (BoatVec2) { 0, 0 }, 1000);
    CHECK(chart.explored.count == first);
    boat_chart_close(&chart);

    // A made world's chart goes where the world goes.
    CHECK(boat_made_worlds_folder(data, folder, sizeof(folder)));
    boat_made_worlds_delete(folder, "stora-vik");
    boat_made_worlds_delete(folder, "ny-vik");
    CHECK(boat_made_worlds_add(folder, "STORA VIK", "pack", 4) == BOAT_MADE_OK);
    CHECK(boat_world_file(data, "stora-vik", true, BOAT_MADE_CHART, path, sizeof(path)));
    CHECK(boat_world_file(data, "ny-vik", true, BOAT_MADE_CHART, moved, sizeof(moved)));
    CHECK(!boat_world_file(data, "../vik", true, BOAT_MADE_CHART, backup, sizeof(backup)));
    for (int n = 0; n < 2; ++n) { // Twice, for a backup.
        boat_chart_open(&chart, extent, path, 0);
        boat_chart_look(&chart, (BoatVec2) { 1000.f * n, 0 }, 1);
        boat_chart_close(&chart);
    }
    snprintf(backup, sizeof(backup), "%s.bak", path);
    CHECK(boat_file_exists(path) && boat_file_exists(backup));
    CHECK(boat_made_worlds_rename(folder, "stora-vik", "NY VIK") == BOAT_MADE_OK);
    CHECK(!boat_file_exists(path) && !boat_file_exists(backup) && boat_file_exists(moved));
    CHECK(boat_made_worlds_delete(folder, "ny-vik") && !boat_file_exists(moved));
    // One left behind does not belong to the next world of the name.
    boat_chart_open(&chart, extent, path, 0);
    boat_chart_look(&chart, (BoatVec2) { 0, 0 }, 1);
    boat_chart_close(&chart);
    CHECK(boat_file_exists(path));
    CHECK(boat_made_worlds_add(folder, "STORA VIK", "pack", 4) == BOAT_MADE_OK);
    CHECK(!boat_file_exists(path) && boat_made_worlds_delete(folder, "stora-vik"));
}

int main(int argc, char **argv)
{
    CHECK(argc == 2);
    check_looking();
    check_sailed(argv[1]);
    check_file(argv[1]);
    printf("chart_save=ok\n");
    return 0;
}
