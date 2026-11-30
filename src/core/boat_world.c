#include "core/boat_world.h"
#include "core/boat_generated_world.h"

#include <assert.h>
#include <math.h>

bool boat_world_resources_init(BoatWorldResources *resources, const BoatWorldDefinition *definition)
{
    *resources = (BoatWorldResources) { 0 };
    if (!definition || definition->mapped != (definition->map != NULL))
        return false;
    uint64_t generation = boat_map_generation(definition->map);
    if (!boat_generated_borrow(generation))
        return false;
    if (definition->mapped && !boat_map_init(&resources->map, definition->map)) {
        boat_generated_return(generation);
        return false;
    }
    resources->generation = generation;
    resources->definition = definition;
    return true;
}

void boat_world_resources_destroy(BoatWorldResources *resources)
{
    boat_map_destroy(&resources->map);
    boat_generated_return(resources->generation);
    *resources = (BoatWorldResources) { 0 };
}

bool boat_world_resources_ready(const BoatWorldResources *resources)
{
    if (!resources || !resources->definition)
        return false;
    if (!resources->definition->mapped)
        return !resources->map.shore;
    return boat_map_ready(&resources->map)
        && resources->map.description == resources->definition->map
        && resources->generation == boat_map_generation(resources->definition->map);
}

bool boat_world_start_valid(const BoatWorldResources *resources, const BoatGeneratedStart *start)
{
    return start && start->name && start->name[0] && isfinite(start->position.x)
        && isfinite(start->position.y) && isfinite(start->heading)
        && boat_world_resources_ready(resources) && resources->definition->mapped
        && boat_map_water(&resources->map, start->position, BOAT_START_CLEARANCE);
}

static char fold(char c) { return c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c; }

static bool same_name(const char *a, const char *b)
{
    for (; *a && *b; ++a, ++b)
        if (fold(*a) != fold(*b))
            return false;
    return *a == *b;
}

bool boat_world_launch(
    const BoatWorldResources *resources, const char *name, BoatLaunch *out, const char **rejected)
{
    if (rejected)
        *rejected = NULL;
    const BoatGeneratedWorld *world = boat_world_resources_ready(resources)
        ? boat_generated_world(resources->definition->map)
        : NULL;
    if (!world)
        return false;
    BoatLaunch spawn = { .position = world->spawn, .heading = world->spawn_heading };
    if (!name || !name[0]) {
        *out = spawn;
        return true;
    }
    for (size_t i = 0; world->starts && i < world->start_count; ++i) {
        const BoatGeneratedStart *start = &world->starts[i];
        if (!start->name || !same_name(start->name, name))
            continue;
        if (boat_world_start_valid(resources, start)) {
            *out = (BoatLaunch) { start->name, start->position, start->heading };
        } else {
            *out = spawn;
            if (rejected)
                *rejected = start->name;
        }
        return true;
    }
    return false;
}

void boat_world_init(BoatWorld *world, const BoatWorldResources *resources, BoatWater water)
{
    assert(boat_world_resources_ready(resources));
    *world = (BoatWorld) {
        .definition = resources->definition, .resources = resources, .water = water
    };
}

void boat_world_restart(BoatWorld *world, BoatWater water)
{
    const BoatSceneDefinition *scene = world->scene;
    boat_world_init(world, world->resources, water);
    world->scene = scene; // A restart does not silently discard the accepted scene.
}

bool boat_world_displaced(const BoatWorld *world)
{
    return boat_water_displaced(world->water);
}

BoatWater boat_world_test_water(
    const BoatWorldDefinition *definition, bool waves, bool current, bool crossing)
{
    BoatWater water = boat_water_test(waves, current, crossing);
    water.current_center = definition->current_center;
    water.wake_offset = definition->wake_offset;
    water.upstream = definition->upstream;
    return water;
}
