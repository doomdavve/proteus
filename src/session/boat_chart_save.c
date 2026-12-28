#include "session/boat_chart_save.h"

#include "platform/boat_file.h"
#include "session/boat_made_worlds.h"

#include <stdio.h>
#include <string.h>

bool boat_chart_save_path(
    const char *data_directory, const char *id, bool made, char *path, size_t size)
{
    char folder[1024];
    if (made)
        return boat_made_worlds_folder(data_directory, folder, sizeof(folder))
            && boat_made_worlds_chart(folder, id, path, size);
    const int count = snprintf(path, size, "%s/%s" BOAT_MADE_CHART, data_directory, id);
    return count > 0 && (size_t)count < size;
}

static bool load(BoatChartSave *chart, const char *path)
{
    static unsigned char bytes[BOAT_EXPLORED_BYTES];
    size_t size = 0;
    return boat_file_read(path, bytes, sizeof(bytes), &size)
        && boat_explored_decode(&chart->explored, bytes, size);
}

void boat_chart_open(BoatChartSave *chart, BoatRect extent, const char *path, double now)
{
    *chart = (BoatChartSave) { .written_at = now };
    if (!boat_explored_init(&chart->explored, extent) || !path)
        return;
    snprintf(chart->path, sizeof(chart->path), "%s", path);
    if (!chart->path[0])
        return;
    char backup[1200];
    snprintf(backup, sizeof(backup), "%s.bak", chart->path);
    if (load(chart, chart->path)) {
        chart->kept = chart->explored.count;
        return;
    }
    if (boat_file_exists(chart->path) && boat_file_set_aside(chart->path, ".rejected"))
        fprintf(stderr, "Chart %s was damaged; set aside.\n", chart->path);
    (void)load(chart, backup); // Not in the file yet, so the next write puts it there.
}

static void write_chart(BoatChartSave *chart)
{
    static unsigned char bytes[BOAT_EXPLORED_BYTES];
    const size_t size = boat_explored_encode(&chart->explored, bytes, sizeof(bytes));
    char folder[1100];
    snprintf(folder, sizeof(folder), "%s", chart->path);
    char *slash = strrchr(folder, '/');
    if (slash)
        *slash = 0;
    const bool ok = size && (!slash || !folder[0] || boat_file_make_directories(folder))
        && boat_file_write_atomic(chart->path, bytes, size);
    if (ok)
        chart->kept = chart->explored.count;
    else if (!chart->failed)
        fprintf(stderr, "Could not write chart %s\n", chart->path);
    chart->failed = !ok;
}

void boat_chart_look(BoatChartSave *chart, BoatVec2 position, double now)
{
    (void)boat_explored_look(&chart->explored, position);
    if (!chart->path[0] || chart->explored.count == chart->kept
        || now - chart->written_at < BOAT_CHART_SAVE_SECONDS)
        return;
    chart->written_at = now;
    write_chart(chart);
}

void boat_chart_close(BoatChartSave *chart)
{
    if (chart->path[0] && chart->explored.count != chart->kept)
        write_chart(chart);
    chart->path[0] = 0;
}
