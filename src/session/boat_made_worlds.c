#include "session/boat_made_worlds.h"

#include "platform/boat_file.h"

#include <stdio.h>
#include <string.h>

bool boat_made_worlds_folder(const char *data_directory, char *folder, size_t size)
{
    int count = snprintf(folder, size, "%s/worlds", data_directory);
    return count > 0 && (size_t)count < size;
}

// Names Windows keeps for devices, with any extension.
static bool device(const char *id)
{
    static const char *const names[] = { "con", "prn", "aux", "nul" };
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i)
        if (!strcmp(id, names[i]))
            return true;
    return strlen(id) == 4 && (!strncmp(id, "com", 3) || !strncmp(id, "lpt", 3)) && id[3] >= '0'
        && id[3] <= '9';
}

bool boat_made_worlds_id(const char *name, char id[BOAT_MADE_NAME])
{
    size_t length = 0;
    bool gap = true; // Neither a leading space nor two in a row.
    for (; name[length]; ++length) {
        char c = name[length];
        if (length + 1 == BOAT_MADE_NAME)
            return false;
        if (c >= 'A' && c <= 'Z')
            c = (char)(c + 'a' - 'A');
        bool letter = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
        if (!letter && (c != ' ' || gap))
            return false;
        gap = !letter;
        id[length] = letter ? c : '-';
    }
    id[length] = 0;
    return !gap && !device(id);
}

static void name_of(const char *id, char name[BOAT_MADE_NAME])
{
    size_t i = 0;
    for (; id[i] && i + 1 < BOAT_MADE_NAME; ++i)
        name[i] = id[i] == '-'             ? ' '
            : id[i] >= 'a' && id[i] <= 'z' ? (char)(id[i] - 'a' + 'A')
                                           : id[i];
    name[i] = 0;
}

// Whether ID is one that boat_made_worlds_id gives, so it names a file in the folder and no other.
static bool valid(const char *id)
{
    char name[BOAT_MADE_NAME], back[BOAT_MADE_NAME];
    if (strlen(id) >= BOAT_MADE_NAME)
        return false;
    name_of(id, name);
    return boat_made_worlds_id(name, back) && !strcmp(id, back);
}

bool boat_made_worlds_path(const char *folder, const char *id, char *path, size_t size)
{
    int count = valid(id) ? snprintf(path, size, "%s/%s.pack", folder, id) : -1;
    return count > 0 && (size_t)count < size;
}

bool boat_made_worlds_file(
    const char *folder, const char *id, const char *extension, char *path, size_t size)
{
    int count = valid(id) ? snprintf(path, size, "%s/%s%s", folder, id, extension) : -1;
    return count > 0 && (size_t)count < size;
}

bool boat_world_file(const char *data_directory, const char *id, bool made, const char *extension,
    char *path, size_t size)
{
    char folder[1024];
    if (made)
        return boat_made_worlds_folder(data_directory, folder, sizeof(folder))
            && boat_made_worlds_file(folder, id, extension, path, size);
    const int count = snprintf(path, size, "%s/%s%s", data_directory, id, extension);
    return count > 0 && (size_t)count < size;
}

static const char *const extras[] = { BOAT_MADE_CHART, BOAT_MADE_SAILED, BOAT_MADE_FAVOURS };
enum { EXTRAS = sizeof(extras) / sizeof(*extras) };

static void remove_extras(const char *folder, const char *id)
{
    char path[1100];
    for (int i = 0; i < EXTRAS; ++i)
        if (boat_made_worlds_file(folder, id, extras[i], path, sizeof(path)))
            (void)boat_file_remove_save(path);
}

static uint32_t u32(const unsigned char *p)
{
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

// docs/PROCEDURAL_WORLD.md#world-pack-format. Loading the pack checks the rest.
static void read_header(const char *folder, BoatMadeWorld *world)
{
    static const unsigned char magic[8] = { 'P', 'W', 'L', 'D', '\r', '\n', 0x1A, '\n' };
    unsigned char header[40];
    char path[1100];
    size_t size = 0;
    if (!boat_made_worlds_path(folder, world->id, path, sizeof(path))
        || !boat_file_read_prefix(path, header, sizeof(header), &size) || size < sizeof(header)
        || memcmp(header, magic, sizeof(magic)) || u32(header + 8) != 1)
        return;
    world->readable = true;
    world->seed_set = u32(header + 32) & 1;
    world->seed = u32(header + 36);
}

unsigned boat_made_worlds_list(
    const char *folder, BoatMadeWorld worlds[BOAT_MADE_WORLDS], unsigned capacity)
{
    // Room for files that are not made worlds.
    char names[2 * BOAT_MADE_WORLDS][BOAT_FILE_NAME];
    unsigned files = boat_file_list(folder, "", ".pack", names, 2 * BOAT_MADE_WORLDS);
    unsigned count = 0;
    for (unsigned i = 0; i < files && count < capacity; ++i) {
        names[i][strlen(names[i]) - strlen(".pack")] = 0;
        if (!valid(names[i]))
            continue;
        BoatMadeWorld *world = &worlds[count++];
        *world = (BoatMadeWorld) { 0 };
        memcpy(world->id, names[i], strlen(names[i]));
        name_of(world->id, world->name);
        read_header(folder, world);
    }
    return count;
}

static bool taken(const char *folder, const char *name)
{
    char id[BOAT_MADE_NAME], path[1100];
    return !boat_made_worlds_id(name, id) || !boat_made_worlds_path(folder, id, path, sizeof(path))
        || boat_file_exists(path);
}

void boat_made_worlds_suggest(const char *folder, uint32_t seed, char name[BOAT_MADE_NAME])
{
    static const char *const first[]
        = { "ALM", "BJORK", "BRATT", "EID", "FALK", "GRA", "HAVN", "HEST", "KALV", "KLIPP", "KVAL",
              "LANG", "LAUV", "MOL", "NORD", "ORN", "RAV", "REIN", "SAND", "SEL", "SKAR", "SOL",
              "STEIN", "STOR", "SVART", "TIND", "TORSK", "ULV", "VEST", "YTTER" };
    static const char *const last[]
        = { "BERGET", "FJORD", "HOLMEN", "NES", "OYA", "SKJAER", "SUND", "VAG", "VAER", "VIK" };
    enum { FIRST = sizeof(first) / sizeof(first[0]), LAST = sizeof(last) / sizeof(last[0]) };
    // As many seeds in a row as there are names get one each, in an order that looks shuffled.
    unsigned pick = seed % (FIRST * LAST) * 137 % (FIRST * LAST);
    const char *head = first[pick % FIRST], *tail = last[pick / FIRST];
    snprintf(name, BOAT_MADE_NAME, "%s%s", head, tail);
    for (unsigned n = 2; n <= BOAT_MADE_WORLDS + 1 && taken(folder, name); ++n)
        snprintf(name, BOAT_MADE_NAME, "%s%s %u", head, tail, n);
}

BoatMadeStatus boat_made_worlds_add(
    const char *folder, const char *name, const void *bytes, size_t size)
{
    BoatMadeWorld kept[BOAT_MADE_WORLDS];
    char id[BOAT_MADE_NAME], path[1100];
    if (!boat_made_worlds_id(name, id))
        return BOAT_MADE_BAD_NAME;
    if (!boat_made_worlds_path(folder, id, path, sizeof(path)))
        return BOAT_MADE_FILE;
    if (boat_file_exists(path))
        return BOAT_MADE_TAKEN;
    if (boat_made_worlds_list(folder, kept, BOAT_MADE_WORLDS) == BOAT_MADE_WORLDS)
        return BOAT_MADE_FULL;
    remove_extras(folder, id); // Left by a world of this name whose pack was removed by hand.
    return boat_file_make_directories(folder) && boat_file_write_atomic(path, bytes, size)
        ? BOAT_MADE_OK
        : BOAT_MADE_FILE;
}

BoatMadeStatus boat_made_worlds_rename(const char *folder, const char *id, const char *name)
{
    char next[BOAT_MADE_NAME], from[1100], to[1100];
    if (!boat_made_worlds_id(name, next))
        return BOAT_MADE_BAD_NAME;
    if (!strcmp(id, next))
        return BOAT_MADE_OK;
    if (!boat_made_worlds_path(folder, id, from, sizeof(from))
        || !boat_made_worlds_path(folder, next, to, sizeof(to)))
        return BOAT_MADE_FILE;
    if (boat_file_exists(to))
        return BOAT_MADE_TAKEN;
    if (!boat_file_rename(from, to))
        return BOAT_MADE_FILE;
    // Without them the world is only new to the player again.
    remove_extras(folder, next);
    for (int i = 0; i < EXTRAS; ++i)
        if (boat_made_worlds_file(folder, id, extras[i], from, sizeof(from))
            && boat_made_worlds_file(folder, next, extras[i], to, sizeof(to)))
            (void)boat_file_rename(from, to);
    remove_extras(folder, id); // The backups.
    return BOAT_MADE_OK;
}

bool boat_made_worlds_delete(const char *folder, const char *id)
{
    char path[1100];
    if (!boat_made_worlds_path(folder, id, path, sizeof(path)) || !boat_file_remove_save(path))
        return false;
    remove_extras(folder, id);
    return true;
}
