#ifndef PROTEUS_BOAT_MADE_WORLDS_H
#define PROTEUS_BOAT_MADE_WORLDS_H

// The worlds the player has made: one world pack each in the folder "worlds" beside the saves. The
// file's name is the world's name, so "STORA VIK" is stora-vik.pack and no index can go stale.
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define BOAT_MADE_WORLDS 64 // Most worlds kept.
#define BOAT_MADE_NAME 24 // A name or an id, with its zero byte.
// What the player has done in it: files of the same name with these in place of .pack.
#define BOAT_MADE_CHART ".chart" // Seen (boat_chart_save.h).
#define BOAT_MADE_SAILED ".sailed" // Sailed: what Pip knows (boat_chart_save.h).
#define BOAT_MADE_FAVOURS ".favours" // Done for its people (boat_calls_save.h).

typedef struct {
    char id[BOAT_MADE_NAME]; // The file's name without .pack: a-z, 0-9 and single hyphens.
    char name[BOAT_MADE_NAME]; // The same in capitals, with spaces.
    bool readable; // Its header is a world pack of the version this build reads.
    bool seed_set;
    uint32_t seed;
} BoatMadeWorld;

typedef enum {
    BOAT_MADE_OK,
    BOAT_MADE_BAD_NAME, // Not 1 to 23 letters, digits and single spaces.
    BOAT_MADE_TAKEN,
    BOAT_MADE_FULL, // BOAT_MADE_WORLDS are kept already.
    BOAT_MADE_FILE // The disk refused.
} BoatMadeStatus;

// The folder below DATA_DIRECTORY; it need not exist.
bool boat_made_worlds_folder(const char *data_directory, char *folder, size_t size);
// The worlds in FOLDER by name, reading only their headers. Other files are ignored.
unsigned boat_made_worlds_list(
    const char *folder, BoatMadeWorld worlds[BOAT_MADE_WORLDS], unsigned capacity);
bool boat_made_worlds_path(const char *folder, const char *id, char *path, size_t size);
// Its file with EXTENSION, one of those above. They follow it when it is renamed and go with it.
bool boat_made_worlds_file(
    const char *folder, const char *id, const char *extension, char *path, size_t size);
// The same for any world: below DATA_DIRECTORY itself unless the player MADE it.
bool boat_world_file(const char *data_directory, const char *id, bool made, const char *extension,
    char *path, size_t size);
// The id of NAME, in either case. False when it cannot be a name.
bool boat_made_worlds_id(const char *name, char id[BOAT_MADE_NAME]);
// A place name for the world of SEED that no world in FOLDER has. The same folder and seed give
// the same name.
void boat_made_worlds_suggest(const char *folder, uint32_t seed, char name[BOAT_MADE_NAME]);
// Keep a pack's BYTES as NAME, making the folder. Never replaces a world.
BoatMadeStatus boat_made_worlds_add(
    const char *folder, const char *name, const void *bytes, size_t size);
BoatMadeStatus boat_made_worlds_rename(const char *folder, const char *id, const char *name);
// True when the world is gone.
bool boat_made_worlds_delete(const char *folder, const char *id);

#endif
