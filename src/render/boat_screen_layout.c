#include "render/boat_screen_layout.h"

#include <string.h>

static const char *const names[BOAT_RESOLUTIONS] = { "low", "2x", "high" };

bool boat_resolution_parse(const char *text, BoatResolution *resolution)
{
    if (!text || !resolution) {
        return false;
    }
    for (int i = 0; i < BOAT_RESOLUTIONS; ++i) {
        if (!strcmp(text, names[i])) {
            *resolution = (BoatResolution)i;
            return true;
        }
    }
    return false;
}

const char *boat_resolution_name(BoatResolution resolution)
{
    return resolution < BOAT_RESOLUTIONS ? names[resolution] : names[0];
}

int boat_resolution_window_scale(BoatResolution resolution)
{
    return resolution != BOAT_RESOLUTION_LOW ? BOAT_SCREEN_HIGH_SCALE : 3;
}

int boat_resolution_overlay_scale(BoatResolution resolution)
{
    return resolution != BOAT_RESOLUTION_LOW ? 2 : 1;
}

BoatScreenMetrics boat_screen_metrics(BoatResolution resolution, int logical_width,
    int logical_height, int screen_width, int screen_height)
{
    BoatScreenMetrics layout = { 0 };
    if (logical_width <= 0 || logical_height <= 0 || screen_width <= 0 || screen_height <= 0) {
        return layout;
    }
    int across = screen_width / logical_width;
    int down = screen_height / logical_height;
    layout.scale = across < down ? across : down;
    if (layout.scale < 1) {
        layout.scale = 1;
    }
    layout.destination = (BoatRect) {
        (float)((screen_width - logical_width * layout.scale) / 2),
        (float)((screen_height - logical_height * layout.scale) / 2),
        (float)(logical_width * layout.scale),
        (float)(logical_height * layout.scale),
    };
    layout.scene_scale = 1;
    if (resolution != BOAT_RESOLUTION_LOW) {
        int longest = logical_width > logical_height ? logical_width : logical_height;
        int limit = resolution == BOAT_RESOLUTION_2X ? 2 : BOAT_SCREEN_HIGH_SCALE;
        int scale = layout.scale < limit ? layout.scale : limit;
        while (scale > 1 && scale * longest > BOAT_SCREEN_MAX_TARGET) {
            --scale;
        }
        layout.scene_scale = scale;
        layout.scene_filtered = layout.scale % scale != 0;
    }
    layout.scene_width = logical_width * layout.scene_scale;
    layout.scene_height = logical_height * layout.scene_scale;
    layout.overlay_scale = boat_resolution_overlay_scale(resolution);
    layout.overlay_width = logical_width * layout.overlay_scale;
    layout.overlay_height = logical_height * layout.overlay_scale;
    layout.reflection_width = BOAT_SCREEN_REFLECTION_WIDTH * layout.scene_scale;
    layout.reflection_height = BOAT_SCREEN_REFLECTION_HEIGHT * layout.scene_scale;
    return layout;
}
