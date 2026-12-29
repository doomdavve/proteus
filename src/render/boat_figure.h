#ifndef PROTEUS_BOAT_FIGURE_H
#define PROTEUS_BOAT_FIGURE_H

// The people of the generated worlds, put together from boxes: in the scene and as portraits.
#include "core/boat_cast.h"
#include "render/boat_ui_canvas.h"
#include "render/waterfront_scene.h"

typedef struct {
    BoatColor coat, trousers, skin;
    float wide, tall, size; // 1 is everybody else.
    const BoatCast *cast; // Borrowed, with PERSON's head, body and hand; NULL for plain people.
    const BoatCastPerson *person;
} BoatFigure;

typedef struct {
    float stride; // Radians that the legs are apart.
    float reach; // The hands: 0 at rest, 1 carrying a box, 2 hauling a line.
    float wave; // One arm overhead, up to BOAT_PI. The other follows REACH.
    float nod; // Metres that the head is lowered.
    bool seated;
} BoatFigurePose;

BoatFigure boat_figure_plain(BoatColor coat);
BoatFigure boat_figure_of(const BoatCast *cast, const BoatCastPerson *person);

// One box of the scene: OFFSET and SIZE as somebody at ORIGIN sees them who faces HEADING.
void boat_figure_part(WaterfrontSceneFrame *frame, BoatVec3 origin, float heading, BoatVec3 offset,
    BoatVec3 size, BoatColor color, float swing);
// Renderer coordinates; local +Z, where the hands point, is (sin HEADING, cos HEADING). Returns
// where the right hand is.
BoatVec3 boat_figure_draw(WaterfrontSceneFrame *frame, const BoatFigure *figure, BoatVec3 position,
    float heading, BoatFigurePose pose);
// Head and shoulders, from the front, within BOUNDS.
void boat_figure_portrait(BoatUiCanvas *canvas, const BoatFigure *figure, BoatRect bounds);

#endif
