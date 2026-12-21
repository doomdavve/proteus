#ifndef PROTEUS_BOAT_COURSE_HUD_H
#define PROTEUS_BOAT_COURSE_HUD_H

#include "core/boat_course.h"
#include "core/boat_types.h"
#include "render/boat_ui_canvas.h"

void boat_course_hud_canvas(
    BoatUiCanvas *canvas, const BoatCourse *course, BoatVec2 position, int width);

// Legacy raylib wrapper (implemented in proteus_render via boat_ui_canvas_rl).
void boat_course_hud(const BoatCourse *course, BoatVec2 position, int width);

#endif
