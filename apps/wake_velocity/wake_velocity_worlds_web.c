#include "wake_velocity/wake_velocity_worlds.h"

#include <stdio.h>

// New worlds reach the browser later (docs/PROCEDURAL_WORLD_PLAN.md#g5-steps).
WakeWorlds *wake_worlds(const char *assets)
{
    static WakeWorlds none;
    (void)assets;
    return &none;
}

WakeWorld *wake_worlds_find(WakeWorlds *worlds, const char *id)
{
    (void)worlds;
    (void)id;
    return NULL;
}

const char *wake_world_refusal(const WakeWorldModes *modes)
{
    (void)modes;
    return "World packs are only available in native builds.";
}

const char *wake_world_music_package(const char *id, const char *path)
{
    (void)id;
    (void)path;
    return NULL;
}

bool wake_worlds_path(const WakeWorlds *worlds, const WakeWorld *world, char *path, size_t size)
{
    (void)worlds;
    (void)world;
    (void)path;
    (void)size;
    return false;
}

bool wake_world_enter(
    WakeWorld *world, const char *path, const char *terrain, char *failure, size_t size)
{
    (void)world;
    (void)path;
    (void)terrain;
    snprintf(failure, size, "World packs are only available in native builds.");
    return false;
}

WakeWorld wake_world_file(void) { return (WakeWorld) { 0 }; }

const BoatWorldPack *wake_world(void) { return NULL; }

bool wake_world_leave(void) { return true; }
