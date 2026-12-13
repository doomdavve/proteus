#ifndef BOAT_TEST_WORLD_CHECK_H
#define BOAT_TEST_WORLD_CHECK_H
// Helpers shared by the CPU agreement validator and the GPU review of what a GPU binds: both feed
// scenery/boat_world_check.h and print what it finds.
#include "scenery/boat_world_check.h"

#include <stdio.h>
#include <stdlib.h>

// MESH's triangles as the unindexed floats a GPU keeps (three vertices per triangle); free it.
static inline float *test_world_check_flatten(const Mesh3D *mesh, size_t *triangles)
{
    float *xyz = malloc(mesh->triangle_count * 9 * sizeof(float) + 1);
    for (size_t i = 0; xyz && i < mesh->triangle_count; ++i)
        for (int j = 0; j < 3; ++j) {
            BoatVec3 v = mesh->vertices[mesh->triangles[i].vertices[j]];
            xyz[i * 9 + (size_t)j * 3] = v.x;
            xyz[i * 9 + (size_t)j * 3 + 1] = v.y;
            xyz[i * 9 + (size_t)j * 3 + 2] = v.z;
        }
    *triangles = xyz ? mesh->triangle_count : 0;
    return xyz;
}

static inline void test_world_check_print(
    const char *world, const BoatWorldViolation *violations, size_t count)
{
    for (size_t i = 0; i < count; ++i)
        fprintf(stderr, "world %s: %s [%s] %s\n", world, violations[i].check, violations[i].item,
            violations[i].text);
}

static inline void test_world_check_summary(const char *world, const BoatWorldResources *resources,
    const BoatMapDescription *scenery, const Mesh3D *drawn)
{
    const BoatGeneratedWorld *g = resources->map.description->generated;
    printf("world_agreement %s: water=%zu drawn=%zu scenery=%zu berths=%u vessels=%u services=%u "
           "places=%zu moorings=%zu windows=%zu lanterns=%zu residents=%zu starts=%zu\n",
        world, resources->map.description->mesh->triangle_count, drawn ? drawn->triangle_count : 0,
        scenery ? scenery->mesh->triangle_count : 0, g->life->berth_count, g->life->vessel_count,
        g->life->service_count, g->place_count, g->mooring_count, g->window_count, g->lantern_count,
        g->resident_count, g->start_count);
}

#endif
