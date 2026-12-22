#ifndef PROTEUS_BOAT_COURSE_VIEW_H
#define PROTEUS_BOAT_COURSE_VIEW_H

#include "core/boat_course.h"
#include "render/renderer3d.h"

typedef void (*BoatCourseBoxDraw)(void *context, Transform3D transform, BoatColor color);
BoatColor boat_course_gate_color(const BoatCourse *course, int gate);
void boat_course_visit(const BoatCourse *course, BoatCourseBoxDraw draw, void *context);
void boat_course_draw(const BoatCourse *course, Renderer3D *renderer);

#endif
