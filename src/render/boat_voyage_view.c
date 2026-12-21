#include "render/boat_voyage_view.h"

#include <math.h>
#include <stdio.h>

#define NOTICE_SECONDS 4.0
#define CAPTION_SECONDS 8.0 // A tour stop's caption takes longer to read.

static const char *notice(const BoatVoyage *voyage, double time, char *buf, size_t buf_size)
{
    const BoatVoyageRoute *route = voyage->route;
    const char *shelter = route->shelters[voyage->event_shelter].name;
    double seconds
        = route->ordered && voyage->event == BOAT_VOYAGE_SHELTER ? CAPTION_SECONDS : NOTICE_SECONDS;
    if (voyage->event != BOAT_VOYAGE_NONE && time - voyage->event_time < seconds)
        switch (voyage->event) {
        case BOAT_VOYAGE_SHELTER:
            if (route->ordered && voyage->event_shelter + 1 < route->shelter_count)
                return route->shelters[voyage->event_shelter].caption;
            snprintf(buf, buf_size, "REACHED %s", shelter);
            return buf;
        case BOAT_VOYAGE_EXPOSED:
            return "EXPOSED WATER";
        case BOAT_VOYAGE_SHELTERED:
            return "OUT OF THE EXPOSED WATER";
        case BOAT_VOYAGE_ARRIVED:
            snprintf(buf, buf_size, "ARRIVED AT %s", shelter);
            return buf;
        case BOAT_VOYAGE_RECOVERED:
            snprintf(buf, buf_size, "RECOVERED AT %s", shelter);
            return buf;
        case BOAT_VOYAGE_WEATHER:
            return "SQUALL BUILDING OFFSHORE";
        case BOAT_VOYAGE_NONE:
            break;
        }
    if (voyage->too_fast)
        return "SLOW DOWN TO ARRIVE";
    if (voyage->exposed)
        return "EXPOSED WATER";
    if (route->ordered && !voyage->arrived) {
        snprintf(
            buf, buf_size, "STOP %u OF %u", boat_voyage_next(voyage), route->shelter_count - 1);
        return buf;
    }
    snprintf(buf, buf_size, "SHELTER: %s", route->shelters[voyage->shelter].name);
    return buf;
}

void boat_voyage_hud_canvas(
    BoatUiCanvas *canvas, const BoatVoyage *voyage, const Boat *boat, double time, int width)
{
    if (!canvas || !voyage || !boat || !voyage->route)
        return;
    const BoatColor panel = { 14, 23, 32, 245 };
    const BoatColor accent = { 255, 216, 93, 255 };
    const BoatColor warning = { 255, 161, 0, 255 };
    const BoatColor raywhite = { 245, 245, 245, 255 };
    const BoatColor ring = { 90, 104, 116, 255 };

    float distance;
    float bearing = boat_voyage_bearing(voyage, boat->position, boat->heading, &distance);
    // A tour's names and captions can be longer than a destination's: the panel grows to fit.
    const char *name = voyage->route->shelters[boat_voyage_next(voyage)].name;
    char line[96];
    if (voyage->arrived) {
        int seconds = (int)(voyage->arrival - voyage->started);
        snprintf(line, sizeof(line), "%s  %d:%02d", name, seconds / 60, seconds % 60);
    } else if (distance < 1000)
        snprintf(line, sizeof(line), "%s  %d M", name, (int)distance);
    else
        snprintf(line, sizeof(line), "%s  %.1f KM", name, distance / 1000);
    char note_buf[128];
    const char *note = notice(voyage, time, note_buf, sizeof(note_buf));
    int w_line = boat_ui_canvas_text_width(canvas, line, 20);
    int w_note = boat_ui_canvas_text_width(canvas, note, 12);
    int text = w_line > w_note ? w_line : w_note;
    int panel_width = 56 + text + 12 > 260 ? 56 + text + 12 : 260;
    int left = width / 2 - panel_width / 2, top = 8;
    boat_ui_canvas_fill_rect_i(canvas, left, top, panel_width, 52, panel);
    // Up is straight ahead; the arrow turns the way the boat must steer.
    BoatVec2 centre = { (float)left + 26, (float)top + 26 };
    BoatVec2 tip = { centre.x + sinf(bearing) * 16, centre.y - cosf(bearing) * 16 };
    BoatVec2 back_left
        = { centre.x + sinf(bearing - 2.5f) * 12, centre.y - cosf(bearing - 2.5f) * 12 };
    BoatVec2 back_right
        = { centre.x + sinf(bearing + 2.5f) * 12, centre.y - cosf(bearing + 2.5f) * 12 };
    boat_ui_canvas_stroke_circle(canvas, centre, 20.0f, ring);
    boat_ui_canvas_fill_triangle(
        canvas, tip, back_left, back_right, voyage->arrived ? accent : raywhite);
    boat_ui_canvas_text(canvas, line, left + 56, top + 8, 20, raywhite);
    bool alert = voyage->too_fast || voyage->exposed;
    boat_ui_canvas_text(canvas, note, left + 56, top + 32, 12, alert ? warning : accent);
}
