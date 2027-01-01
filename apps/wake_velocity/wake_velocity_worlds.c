#include "wake_velocity/wake_velocity_worlds.h"

#include "core/boat_location.h"
#include "scenery/boat_scenery.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char lower(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 'a' - 'A') : c; }

static bool same_text(const char *a, const char *b)
{
    while (*a && lower(*a) == lower(*b)) {
        ++a;
        ++b;
    }
    return lower(*a) == lower(*b);
}

// The names the command line, --title-start and the title's settings file already use.
static bool reserved(const char *name)
{
    static const char *const names[] = { "course", "river", "pack", "basin trial" };
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i)
        if (same_text(name, names[i]))
            return true;
    for (int i = 0; i < BOAT_LOCATION_COUNT; ++i) {
        const BoatWorldDefinition *location = boat_location((BoatLocationId)i);
        if (same_text(name, location->name) || same_text(name, location->title))
            return true;
    }
    return !strncmp(name, "outer-", 6) || !strncmp(name, "basin-", 6);
}

// FIELD trimmed into OUT; its fault, or NULL.
static const char *take(char *out, size_t size, const char *field, size_t length)
{
    while (length && (*field == ' ' || *field == '\t')) {
        ++field;
        --length;
    }
    while (length && (field[length - 1] == ' ' || field[length - 1] == '\t'))
        --length;
    if (!length)
        return "is empty";
    if (length >= size)
        return "is too long";
    memcpy(out, field, length);
    out[length] = 0;
    return NULL;
}

static bool only(const char *text, const char *marks, bool upper)
{
    for (; *text; ++text) {
        bool letter = upper ? *text >= 'A' && *text <= 'Z' : *text >= 'a' && *text <= 'z';
        if (!letter && !(*text >= '0' && *text <= '9') && !strchr(marks, *text))
            return false;
    }
    return true;
}

// A relative path of plain names: nothing outside the assets directory on any platform.
static bool inside(const char *path)
{
    for (const char *part = path;;) {
        size_t length = strcspn(part, "/");
        if (!length || *part == '.' || part[length - 1] == '.')
            return false;
        if (!part[length])
            return true;
        part += length + 1;
    }
}

static const char *parse_line(const WakeWorlds *worlds, WakeWorld *w, const char *line, size_t size)
{
    static const char *const names[] = { "id", "name", "path", "description", "music" };
    static char text[64];
    char *const out[] = { w->id, w->title, w->path, w->description, w->music };
    const size_t room[] = { WAKE_WORLDS_ID, sizeof(w->title), sizeof(w->path),
        sizeof(w->description), sizeof(w->music) };
    const char *const end = line + size;
    for (int i = 0; i < 5; ++i) {
        const char *bar = memchr(line, '|', (size_t)(end - line));
        if (i < 3 ? !bar : i == 4 && bar)
            return "is not id | name | path | description, with an optional | music";
        const char *fault = take(out[i], room[i], line, (size_t)((bar ? bar : end) - line));
        if (fault) {
            snprintf(text, sizeof(text), "%s %s", names[i], fault);
            return text;
        }
        if (!bar)
            break;
        line = bar + 1;
    }
    if (!only(w->id, "-", false) || w->id[0] == '-')
        return "id has other characters than a-z, 0-9 and -";
    if (!only(w->title, " '-.", true))
        return "name has other characters than A-Z, 0-9, space, ', - and .";
    if (!only(w->description, " '-.,;:()", true))
        return "description has characters the title does not draw";
    for (const char *c = w->path; *c; ++c) {
        char one[2] = { lower(*c), 0 };
        if (!only(one, "/_-.", false))
            return "path has other characters than letters, digits, /, _, - and .";
    }
    if (!inside(w->path))
        return "path leaves the assets directory";
    if (w->music[0]
        && (strncmp(w->music, "plugins/", 8) || !w->music[8] || !only(w->music + 8, "-", false)))
        return "music is not plugins/NAME";
    if (reserved(w->id) || reserved(w->title))
        return "is a built-in place";
    for (unsigned i = 0; i < worlds->count; ++i)
        if (same_text(w->id, worlds->worlds[i].id) || same_text(w->title, worlds->worlds[i].title))
            return "repeats an earlier world";
    return worlds->count == WAKE_WORLDS ? "is one world too many" : NULL;
}

void wake_worlds_parse(WakeWorlds *worlds, const char *text, size_t size)
{
    *worlds = (WakeWorlds) { 0 };
    const char *end = text + size;
    for (unsigned number = 1; text < end; ++number) {
        const char *stop = memchr(text, '\n', (size_t)(end - text));
        size_t length = (size_t)((stop ? stop : end) - text);
        const char *line = text;
        text = stop ? stop + 1 : end;
        if (length && line[length - 1] == '\r')
            --length;
        while (length && (*line == ' ' || *line == '\t')) {
            ++line;
            --length;
        }
        if (!length || *line == '#')
            continue;
        WakeWorld world = { .offered = true };
        const char *fault = memchr(line, 0, length) ? "has a zero byte"
                                                    : parse_line(worlds, &world, line, length);
        if (!fault)
            worlds->worlds[worlds->count++] = world;
        else if (!worlds->problems++)
            snprintf(worlds->problem, sizeof(worlds->problem), "line %u %s", number, fault);
    }
}

static void refuse(WakeWorld *world, const BoatWorldPackFailure *failure)
{
    world->offered = world->made;
    boat_world_pack_failure_text(failure, world->refusal, sizeof(world->refusal));
}

bool wake_worlds_path(const WakeWorlds *worlds, const WakeWorld *world, char *path, size_t size)
{
    int count = snprintf(path, size, "%s%s%s", world->made ? worlds->folder : worlds->assets,
        world->made ? "/" : "", world->path);
    return count > 0 && (size_t)count < size;
}

void wake_worlds_check(WakeWorlds *worlds, const char *assets)
{
    snprintf(worlds->assets, sizeof(worlds->assets), "%s", assets);
    for (unsigned i = 0; i < worlds->count; ++i) {
        char path[4096];
        BoatWorldPackFailure failure = { .stage = BOAT_WORLD_PACK_FILE, .rule = "missing" };
        if (!wake_worlds_path(worlds, &worlds->worlds[i], path, sizeof(path))
            || !boat_world_pack_verify_file(path, &failure))
            refuse(&worlds->worlds[i], &failure);
    }
}

void wake_worlds_made(WakeWorlds *worlds, const char *folder)
{
    BoatMadeWorld made[BOAT_MADE_WORLDS];
    WakeWorld entries[BOAT_MADE_WORLDS];
    unsigned count = boat_made_worlds_list(folder, made, BOAT_MADE_WORLDS);
    for (unsigned i = 0; i < count; ++i) {
        // They are all in Lofoten's style, and so is their music.
        WakeWorld *world = &entries[i];
        *world = (WakeWorld) { .made = true, .offered = true, .music = "plugins/music-fjords" };
        snprintf(world->id, sizeof(world->id), "%s%s", WAKE_WORLDS_MADE, made[i].id);
        snprintf(world->title, sizeof(world->title), "%s", made[i].name);
        snprintf(world->path, sizeof(world->path), "%s.pack", made[i].id);
        if (made[i].seed_set)
            snprintf(world->description, sizeof(world->description), "MADE FROM SEED %u",
                (unsigned)made[i].seed);
        else
            snprintf(world->description, sizeof(world->description), "A WORLD YOU MADE");
        const WakeWorld *before = wake_worlds_find(worlds, world->id);
        if (!made[i].readable)
            snprintf(world->refusal, sizeof(world->refusal), "not a world pack of this version");
        else if (before && !strcmp(folder, worlds->folder))
            memcpy(world->refusal, before->refusal, sizeof(world->refusal));
        if (world->refusal[0])
            snprintf(world->description, sizeof(world->description),
                "DAMAGED OR FROM ANOTHER VERSION; YOU CAN DELETE IT");
    }
    while (worlds->count && worlds->worlds[worlds->count - 1].made)
        --worlds->count;
    for (unsigned i = 0; i < count; ++i)
        worlds->worlds[worlds->count++] = entries[i];
    snprintf(worlds->folder, sizeof(worlds->folder), "%s", folder);
}

WakeWorlds *wake_worlds(const char *assets, bool installed)
{
    static WakeWorlds worlds;
    static bool read;
    if (read)
        return &worlds;
    read = true;
    static char text[WAKE_WORLDS_BYTES + 1];
    char path[4096];
    int count = snprintf(path, sizeof(path), "%s%s", assets, WAKE_WORLDS_FILE);
    FILE *file = count > 0 && (size_t)count < sizeof(path) ? fopen(path, "rb") : NULL;
    if (!file)
        return &worlds;
    size_t size = fread(text, 1, sizeof(text), file);
    bool failed = ferror(file) != 0;
    fclose(file);
    if (failed || size > WAKE_WORLDS_BYTES) {
        fprintf(stderr, "World registry %s is %s.\n", path, failed ? "unreadable" : "too long");
        return &worlds;
    }
    wake_worlds_parse(&worlds, text, size);
    if (worlds.problems)
        fprintf(stderr, "World registry %s: %s (%u bad line%s left out).\n", path, worlds.problem,
            worlds.problems, worlds.problems == 1 ? "" : "s");
    if (installed)
        wake_worlds_check(&worlds, assets);
    else // Entering a world checks its pack.
        snprintf(worlds.assets, sizeof(worlds.assets), "%s", assets);
    for (unsigned i = 0; i < worlds.count; ++i)
        if (!worlds.worlds[i].offered)
            fprintf(stderr, "World %s is not offered: %s.\n", worlds.worlds[i].id,
                worlds.worlds[i].refusal);
    return &worlds;
}

WakeWorld *wake_worlds_find(WakeWorlds *worlds, const char *id)
{
    for (unsigned i = 0; i < worlds->count; ++i)
        if (!strcmp(id, worlds->worlds[i].id))
            return &worlds->worlds[i];
    return NULL;
}

const char *wake_world_refusal(const WakeWorldModes *modes)
{
    if (modes->location)
        return "--world and --world-pack choose the place; they cannot be combined with "
               "--location.";
    if (modes->room)
        return "A world pack is solo-only; it cannot host or join a room.";
    if (modes->course)
        return "A world pack is free boating; it has no course, replay or ghost.";
    if (modes->recording)
        return "A world pack is free boating; it records no runs and takes no --save-run.";
    if (modes->work)
        return "A world pack has no working harbour and no save.";
    if (modes->plugin)
        return "A world pack runs no plugin; --plugin packages belong to a built-in location.";
    if (modes->package)
        return "A world pack runs no bundled package; --package belongs to a built-in location.";
    if (modes->study)
        return "A world pack does not run the player-wake studies.";
    return NULL;
}

// ---------------------------------------------------------------------------------------------
// The world being played. Heap-allocated so adopted packs never move in memory (preserving
// internal self-pointers and renderer bindings). The definition's name and title point into
// CURRENT, so it stays static.
static BoatWorldPack *pack;
static WakeWorld current;

WakeWorld wake_world_file(void)
{
    return (WakeWorld) { .id = "pack", .title = "WORLD PACK", .offered = true };
}

static void activate_world(const WakeWorld *world, BoatWorldPack *loaded)
{
    pack = loaded;
    current = *world;
    const BoatGeneratedIdentity *id = &pack->world.identity;
    if (!strcmp(current.id, "pack") && id->seed_set)
        snprintf(current.title, sizeof(current.title), "SEED %u", (unsigned)id->seed);
    boat_world_pack_name(pack, current.id, current.title);
}

bool wake_world_enter(
    WakeWorld *world, const char *path, const char *terrain, char *failure, size_t size)
{
    if (!wake_world_leave()) {
        snprintf(failure, size, "%s is still in use.", current.title);
        return false;
    }
    BoatWorldPack *loaded = calloc(1, sizeof(*loaded));
    if (!loaded) {
        snprintf(failure, size, "%s: out of memory.", world->title);
        return false;
    }
    BoatWorldPackFailure fault;
    if (!boat_world_pack_load_terrain(loaded, path, terrain, &fault)) {
        free(loaded);
        char text[320];
        boat_world_pack_failure_text(&fault, text, sizeof(text));
        snprintf(failure, size, "%s: %s", world->title, text);
        // What another try can change is not the pack's fault.
        if (fault.stage != BOAT_WORLD_PACK_OPEN && fault.stage != BOAT_WORLD_PACK_MEMORY)
            refuse(world, &fault);
        return false;
    }
    activate_world(world, loaded);
    return true;
}

bool wake_world_adopt(const WakeWorld *world, BoatWorldPack **pack_in, char *failure, size_t size)
{
    if (!world || !pack_in || !*pack_in || !(*pack_in)->arena) {
        if (failure && size)
            snprintf(failure, size, "No loaded world pack to adopt.");
        return false;
    }
    if (!wake_world_leave()) {
        if (failure && size)
            snprintf(failure, size, "%s is still in use.", current.title);
        return false;
    }
    BoatWorldPack *loaded = *pack_in;
    *pack_in = NULL;
    activate_world(world, loaded);
    return true;
}

bool wake_world_saltvik(SaltvikConfig config)
{
    return pack && pack->arena && saltvik_bind(&pack->life, config);
}

const BoatWorldPack *wake_world(void) { return pack && pack->arena ? pack : NULL; }

const char *wake_world_music(void)
{
    return pack && pack->arena && current.music[0] ? current.music : NULL;
}

bool wake_world_leave(void)
{
    if (!pack)
        return true;
    if (boat_world_pack_leave(pack)) {
        free(pack);
        pack = NULL;
        return true;
    }
    fprintf(stderr, "Bug: world %s is still borrowed (%u views, %u borrows); it stays loaded.\n",
        current.id, boat_scenery_views(&pack->map), boat_generated_borrows(pack->map.generation));
    return false;
}
