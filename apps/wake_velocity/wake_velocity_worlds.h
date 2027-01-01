#ifndef WAKE_VELOCITY_WORLDS_H
#define WAKE_VELOCITY_WORLDS_H

// Generated worlds from packs: the registry of the worlds the game offers
// (docs/PROCEDURAL_WORLD.md#world-registry), the worlds the player has made
// (docs/PROCEDURAL_WORLD.md#made-worlds) and the one being played. Drawing thread only.
#include "core/saltvik.h"
#include "scenery/boat_world_pack.h"
#include "session/boat_made_worlds.h"

#include <stdbool.h>
#include <stddef.h>

#define WAKE_WORLDS 8 // Registry entries.
#define WAKE_WORLDS_ID 24 // Longest registry id, with its zero byte.
#define WAKE_WORLDS_BYTES 8192 // Largest registry file.
#define WAKE_WORLDS_MADE "made/" // Before a made world's id: no registry id has a slash.
#define WAKE_WORLDS_FILE "worlds/worlds.txt" // Below the assets directory.

typedef struct {
    char id[32]; // Lower-case letters, digits and hyphens, after WAKE_WORLDS_MADE if made.
    char title[24]; // Player-facing spelling, upper-case ASCII.
    char path[96]; // Of the pack, below the assets directory or in the folder of made worlds.
    char description[64]; // Upper-case ASCII, for the title's hint line.
    char music[64]; // Its adaptive music package below the assets directory, or "".
    bool made; // By the player. It stays offered when its pack is refused, to be deleted.
    bool offered; // Otherwise: nothing has refused its pack so far.
    char refusal[320]; // Why the pack was refused, or "".
} WakeWorld;

typedef struct {
    // Registry order, where an entry keeps its index when refused, and then the made worlds by
    // name.
    WakeWorld worlds[WAKE_WORLDS + BOAT_MADE_WORLDS];
    unsigned count;
    char problem[160]; // The first bad line, or "". Bad lines are left out.
    unsigned problems;
    char assets[2048]; // The directory of the packs, set by wake_worlds_check.
    char folder[1024]; // Of the made worlds, set by wake_worlds_made.
} WakeWorlds;

// Read a registry's TEXT. Opens no pack: every entry is offered.
void wake_worlds_parse(WakeWorlds *worlds, const char *text, size_t size);
// Check every entry's pack below ASSETS (a directory ending in a slash) against the pack format,
// opening no world. An entry that is missing or refused is not offered.
void wake_worlds_check(WakeWorlds *worlds, const char *assets);
// The game's registry, read and checked on the first call from ASSETS (from then on ignored);
// bad lines and refused entries are reported on stderr. A missing file is an empty registry.
WakeWorlds *wake_worlds(const char *assets, bool installed);
// Take in the made worlds of FOLDER as it is now, in place of those of the last call. Their indices
// may change. Reads no more than the packs' headers: entering a world checks its pack.
void wake_worlds_made(WakeWorlds *worlds, const char *folder);
// The file of entry WORLD. False when PATH is too small.
bool wake_worlds_path(const WakeWorlds *worlds, const WakeWorld *world, char *path, size_t size);
// The entry called ID, offered or not, or NULL.
WakeWorld *wake_worlds_find(WakeWorlds *worlds, const char *id);

// What else the command line asks for beside a pack world.
typedef struct {
    bool location, room, course, recording, plugin, package, work, study;
} WakeWorldModes;
// Why a pack world cannot be combined with MODES, or NULL. Free boating is all it offers.
const char *wake_world_refusal(const WakeWorldModes *modes);

// Load WORLD (copied) from PATH with an optional TERRAIN sidecar. The last world is left first.
// False with FAILURE (never empty): the world is not loaded. A registry entry whose pack was
// refused is no longer offered.
bool wake_world_enter(
    WakeWorld *world, const char *path, const char *terrain, char *failure, size_t size);
// Adopt an already-loaded, heap-allocated PACK (transferring ownership and clearing *PACK_IN on
// success) as the active world without reloading from disk. The last world is left first.
bool wake_world_adopt(const WakeWorld *world, BoatWorldPack **pack_in, char *failure, size_t size);
// The world of a pack file named explicitly. Its title follows from the seed when it is entered.
WakeWorld wake_world_file(void);
// Native only. Apply harbour overrides immediately after entering and before starting a session.
bool wake_world_saltvik(SaltvikConfig config);
// The world being played: NULL when none is loaded.
const BoatWorldPack *wake_world(void);
// The music package its registry line names, or NULL.
const char *wake_world_music(void);
// Leave it: sessions, minimaps and extra resources are destroyed and views released before. False,
// with a report on stderr, when something still borrows it: a bug in the caller. The world then
// stays loaded and nothing is freed; the next enter tries again and fails if it is still borrowed.
// True when none is loaded.
bool wake_world_leave(void);

#endif
