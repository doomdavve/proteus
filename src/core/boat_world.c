#include "core/boat_world.h"
#include "core/boat_generated_world.h"
#include "core/boat_text.h"

#include <assert.h>
#include <math.h>

bool boat_world_resources_init(BoatWorldResources *resources, const BoatWorldDefinition *definition)
{
    return boat_world_resources_init_work(resources, definition, NULL);
}

bool boat_world_resources_init_work(
    BoatWorldResources *resources, const BoatWorldDefinition *definition, BoatWork *work)
{
    *resources = (BoatWorldResources) { 0 };
    if (!definition || definition->mapped != (definition->map != NULL))
        return false;
    uint64_t generation = boat_map_generation(definition->map);
    if (!boat_generated_borrow(generation))
        return false;
    if (definition->mapped
        && !boat_map_init_work(&resources->map, definition->map, BOAT_MAP_CELL_SIZE, work)) {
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

BoatStartReason boat_world_start_reason(
    const BoatWorldResources *resources, const BoatGeneratedStart *start)
{
    if (!start || !start->name || !start->name[0])
        return BOAT_START_UNNAMED;
    if (!isfinite(start->position.x) || !isfinite(start->position.y) || !isfinite(start->heading))
        return BOAT_START_NOT_FINITE;
    if (!boat_world_resources_ready(resources) || !resources->definition->mapped)
        return BOAT_START_NO_WORLD;
    return boat_map_water(&resources->map, start->position, BOAT_START_CLEARANCE)
        ? BOAT_START_OK
        : BOAT_START_NOT_WATER;
}

bool boat_world_start_valid(const BoatWorldResources *resources, const BoatGeneratedStart *start)
{
    return boat_world_start_reason(resources, start) == BOAT_START_OK;
}

const char *boat_start_reason_text(BoatStartReason reason)
{
    switch (reason) {
    case BOAT_START_OK:
        return "valid";
    case BOAT_START_UNNAMED:
        return "has no name";
    case BOAT_START_NOT_FINITE:
        return "has a non-finite position or heading";
    case BOAT_START_NO_WORLD:
        return "has no ready mapped world";
    case BOAT_START_NOT_WATER:
        return "is not navigable water with hull clearance";
    }
    return "unknown";
}

size_t boat_world_refused_starts(
    const BoatWorldResources *resources, BoatStartRefusal *refused, size_t capacity)
{
    const BoatGeneratedWorld *world = boat_world_resources_ready(resources)
        ? boat_generated_world(resources->definition->map)
        : NULL;
    size_t count = 0;
    for (size_t i = 0; world && world->starts && i < world->start_count; ++i) {
        BoatStartReason reason = boat_world_start_reason(resources, &world->starts[i]);
        if (reason == BOAT_START_OK)
            continue;
        if (refused && count < capacity)
            refused[count] = (BoatStartRefusal) { world->starts[i].name, reason };
        ++count;
    }
    return count;
}

// Ignoring capitals, and with or without the rings and strokes of the letters.
static bool same_name(const char *a, const char *b)
{
    unsigned c;
    do {
        c = boat_text_plain(&a);
        if (c != boat_text_plain(&b))
            return false;
    } while (c);
    return true;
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

bool boat_world_displaced(const BoatWorld *world) { return boat_water_displaced(world->water); }

BoatWater boat_world_test_water(
    const BoatWorldDefinition *definition, bool waves, bool current, bool crossing)
{
    BoatWater water = boat_water_test(waves, current, crossing);
    water.current_center = definition->current_center;
    water.wake_offset = definition->wake_offset;
    water.upstream = definition->upstream;
    return water;
}
