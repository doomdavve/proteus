#ifndef PROTEUS_WATER_CHECK_H
#define PROTEUS_WATER_CHECK_H

#include "worldgen/water_mesh.h"

typedef enum {
    WATER_SOUND,
    WATER_CROWDED_EDGE, // More than two faces share an edge.
    WATER_OPEN_SHORE, // The shore does not close at a vertex.
    WATER_EMPTY_FACE, // A face is empty or upside down.
    WATER_BAD_INPUT, // A face names no vertex, there are none, or memory ran out.
} WaterFault;

// SHORE holds the edges with one face, lower vertex first, in the order in which the faces name
// them. Faces that meet along edges form a body of water. Bodies are numbered by their first face.
typedef struct {
    uint32_t (*shore)[2];
    uint32_t *body; // Per face.
    uint32_t *body_faces; // Per body: its number of faces.
    size_t shore_count, body_count;
    uint32_t vertex, shared; // Where the fault is, and the faces of a crowded edge.
} WaterCheck;

// Check the water faces of a mesh in mesh coordinates. Free the result, also after a fault, with
// water_check_free.
WaterFault water_check(const SurfacePoint *vertices, size_t vertex_count,
    const uint32_t (*faces)[3], size_t count, WaterCheck *check);
void water_check_free(WaterCheck *check);

// Mark the faces of less than AREA square metres, and return how many. AS_FLOAT measures them with
// the 32-bit coordinates the game loads and also marks what those turn upside down.
size_t water_check_slivers(const SurfacePoint *vertices, const uint32_t (*faces)[3], size_t count,
    double area, bool as_float, uint8_t *sliver);

#endif
