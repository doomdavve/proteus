/* G5i: the registry of pack worlds and entering, playing, resetting and leaving them. The packs are
 * tests/tools/world_pack_fixtures.py's a.pack and b.pack, in the directory given first. */
#include "wake_velocity/wake_velocity_worlds.h"

#include "core/boat_location.h"
#include "platform/boat_file.h"
#include "render/boat_minimap.h"
#include "render/boat_view.h"
#include "scenery/boat_scenery.h"
#include "support/boat_test_cases.h"
#include "wake_velocity/wake_velocity_discovery.h"
#include "wake_velocity/wake_velocity_local.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(test)                                                                                \
    do {                                                                                           \
        if (!(test)) {                                                                             \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #test);                             \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

static char fixtures[1024]; // Ends in a slash.

static WakeWorlds parsed(const char *text)
{
    WakeWorlds worlds;
    wake_worlds_parse(&worlds, text, strlen(text));
    return worlds;
}

static bool bad(const char *line, const char *reason)
{
    WakeWorlds worlds = parsed(line);
    if (worlds.count == 0 && worlds.problems == 1 && strstr(worlds.problem, reason))
        return true;
    fprintf(stderr, "\"%s\": %u worlds, \"%s\"\n", line, worlds.count, worlds.problem);
    return false;
}

static int parsing(void)
{
    WakeWorlds w = parsed("");
    CHECK(!w.count && !w.problems);
    w = parsed("# only\n\n   \t\r\n  # comments\n");
    CHECK(!w.count && !w.problems);
    w = parsed("# two\r\n a-1 | KIRK VIK | worlds/a.pack | NINE STARTS, SEED 24 \r\n"
               "b|BAT|worlds/sub-1/B_2.pack|X");
    CHECK(w.count == 2 && !w.problems);
    CHECK(!strcmp(w.worlds[0].id, "a-1") && !strcmp(w.worlds[0].title, "KIRK VIK"));
    CHECK(!strcmp(w.worlds[0].path, "worlds/a.pack"));
    CHECK(!strcmp(w.worlds[0].description, "NINE STARTS, SEED 24"));
    CHECK(w.worlds[0].offered && !strcmp(w.worlds[1].path, "worlds/sub-1/B_2.pack"));
    CHECK(wake_worlds_find(&w, "b") == &w.worlds[1] && !wake_worlds_find(&w, "B"));
    CHECK(!wake_worlds_find(&w, ""));
    // A bad line costs only itself.
    w = parsed("a|A|a.pack|X\nbad\nb|B|b.pack|X\nworse|\n");
    CHECK(w.count == 2 && w.problems == 2 && strstr(w.problem, "line 2 is not id"));
    static const char zero[] = "a|A|a\0.pack|X";
    wake_worlds_parse(&w, zero, sizeof(zero) - 1);
    CHECK(!w.count && strstr(w.problem, "zero byte"));
    return 0;
}

static int bad_lines(void)
{
    CHECK(bad("a", "is not id"));
    CHECK(bad("a|A|a.pack", "is not id"));
    CHECK(bad("a|A|a.pack|X|plugins/a|Y", "is not id"));
    CHECK(bad("a|A|a.pack|X|", "music is empty"));
    const char *const music[] = { "Y", "plugins/", "plugins/../a", "plugins/A", "/plugins/a" };
    for (size_t i = 0; i < sizeof(music) / sizeof(music[0]); ++i) {
        char with[64];
        snprintf(with, sizeof(with), "a|A|a.pack|X|%s", music[i]);
        CHECK(bad(with, "music is not"));
    }
    CHECK(bad("|A|a.pack|X", "id is empty"));
    CHECK(bad("a| |a.pack|X", "name is empty"));
    CHECK(bad("a|A||X", "path is empty"));
    CHECK(bad("a|A|a.pack|", "description is empty"));
    CHECK(bad("a2345678901234567890123x|A|a.pack|X", "id is too long"));
    CHECK(bad("a|A2345678901234567890123X|a.pack|X", "name is too long"));
    CHECK(bad("a|A|a.pack|A234567890123456789012345678901234567890123456789012345678901234X",
        "description is too long"));
    char line[256];
    snprintf(line, sizeof(line), "a|A|%0100d.pack|X", 0);
    CHECK(bad(line, "path is too long"));
    CHECK(bad("A|A|a.pack|X", "id has other"));
    CHECK(bad("-a|A|a.pack|X", "id has other"));
    CHECK(bad("a=b|A|a.pack|X", "id has other"));
    CHECK(bad("a|lower|a.pack|X", "name has other"));
    CHECK(bad("a|\xc3\x85|a.pack|X", "name has other"));
    CHECK(bad("a|A|a.pack|%s", "description has"));
    // Nothing outside the assets directory, spelled for any platform.
    const char *const outside[] = { "../a.pack", "worlds/../../a.pack", "/a.pack", "worlds//a.pack",
        "./a.pack", "worlds/.hidden", "worlds/", ".", "worlds/a..", "a.pack/.." };
    for (size_t i = 0; i < sizeof(outside) / sizeof(outside[0]); ++i) {
        snprintf(line, sizeof(line), "a|A|%s|X", outside[i]);
        CHECK(bad(line, "leaves the assets directory"));
    }
    CHECK(bad("a|A|C:/a.pack|X", "path has other"));
    CHECK(bad("a|A|worlds\\a.pack|X", "path has other"));
    CHECK(bad("a|A|~/a.pack|X", "path has other"));
    // The names the game already gives its places.
    const char *const taken[] = { "basin", "outer", "archipelago", "river", "course", "pack",
        "outer-grodan", "basin-trial" };
    for (size_t i = 0; i < sizeof(taken) / sizeof(taken[0]); ++i) {
        snprintf(line, sizeof(line), "%s|A|a.pack|X", taken[i]);
        CHECK(bad(line, "built-in place"));
    }
    CHECK(bad("a|SKERRY REACH|a.pack|X", "built-in place"));
    CHECK(bad("a|OUTER|a.pack|X", "built-in place"));
    CHECK(bad("a|BASIN TRIAL|a.pack|X", "built-in place"));
    return 0;
}

static int conflicts(void)
{
    WakeWorlds w = parsed("a|A|a.pack|X\na|B|b.pack|X\n");
    CHECK(w.count == 1 && w.problems == 1 && strstr(w.problem, "line 2 repeats"));
    w = parsed("a|A|a.pack|X\nb|A|b.pack|X\n");
    CHECK(w.count == 1 && strstr(w.problem, "repeats"));
    char text[1024] = "";
    for (int i = 0; i < WAKE_WORLDS + 1; ++i)
        snprintf(text + strlen(text), sizeof(text) - strlen(text), "w%d|W%d|w.pack|X\n", i, i);
    w = parsed(text);
    CHECK(w.count == WAKE_WORLDS && w.problems == 1 && strstr(w.problem, "too many"));
    return 0;
}

static int packs_are_checked(void)
{
    WakeWorlds w = parsed("a|A|a.pack|X\nmissing|M|none.pack|X\nlist|L|loads.bin|X\nb|B|b.pack|X\n"
                          "tiny|T|tiny.pack|X\n");
    CHECK(w.count == 5);
    wake_worlds_check(&w, fixtures);
    CHECK(w.worlds[0].offered && w.worlds[3].offered && !w.worlds[0].refusal[0]);
    CHECK(!w.worlds[1].offered && strstr(w.worlds[1].refusal, "file: missing"));
    CHECK(!w.worlds[2].offered && strstr(w.worlds[2].refusal, "format: "));
    // The format accepts tiny.pack; the core's route rules refuse it when it is entered.
    CHECK(w.worlds[4].offered);
    char path[2048], failure[320];
    CHECK(wake_worlds_path(&w, &w.worlds[4], path, sizeof(path)));
    CHECK(!wake_world_enter(&w.worlds[4], path, NULL, failure, sizeof(failure)));
    CHECK(strstr(failure, "T: life: routes") && !w.worlds[4].offered && !wake_world());
    CHECK(strstr(w.worlds[4].refusal, "life: routes"));
    CHECK(!wake_worlds_path(&w, &w.worlds[0], path, strlen(fixtures)));
    // An unreadable directory refuses every entry, and no file is no worlds.
    wake_worlds_check(&w, "/nonexistent/");
    CHECK(!w.worlds[0].offered && !w.worlds[3].offered);
    WakeWorlds *none = wake_worlds("/nonexistent/", true);
    CHECK(!none->count && !none->problems && wake_worlds(fixtures, true) == none && !none->count);
    return 0;
}

static int modes(void)
{
    CHECK(!wake_world_refusal(&(WakeWorldModes) { 0 }));
    const struct {
        WakeWorldModes modes;
        const char *text;
    } refused[] = { { { .location = true }, "--location" }, { { .room = true }, "host or join" },
        { { .course = true }, "no course, replay or ghost" },
        { { .recording = true }, "records no runs" }, { { .plugin = true }, "no plugin" },
        { { .package = true }, "no bundled package" }, { { .work = true }, "no working harbour" },
        { { .study = true }, "studies" } };
    for (size_t i = 0; i < sizeof(refused) / sizeof(refused[0]); ++i) {
        const char *text = wake_world_refusal(&refused[i].modes);
        CHECK(text && strstr(text, refused[i].text));
    }
    return 0;
}

// ---------------------------------------------------------------------------------------------
static bool none_open(void)
{
    static struct {
        BoatGeneratedWorld world;
        BoatMapDescription map, surface;
    } all[BOAT_GENERATED_WORLDS];
    bool ok = true;
    memset(all, 0, sizeof(all));
    for (int i = 0; i < BOAT_GENERATED_WORLDS; ++i) {
        all[i].world.map = &all[i].map;
        all[i].world.water_surface = &all[i].surface;
        all[i].map.generated = &all[i].world;
        ok = ok && boat_generated_world_open(&all[i].world, &all[i].map, &all[i].surface);
    }
    for (int i = 0; i < BOAT_GENERATED_WORLDS; ++i)
        ok = boat_generated_world_close(&all[i].world) && ok;
    return ok;
}

// No world is loaded or open; a pack that still held its scenery slot could not be left.
static bool clean(void) { return !wake_world() && none_open(); }

static bool enter(WakeWorld *world, const char *name)
{
    char path[2048], failure[320];
    snprintf(path, sizeof(path), "%s%s.pack", fixtures, name);
    if (wake_world_enter(world, path, NULL, failure, sizeof(failure)))
        return true;
    fprintf(stderr, "%s\n", failure);
    return false;
}

static WakeWorld entry(const char *id, const char *title)
{
    WakeWorld world = { .offered = true };
    snprintf(world.id, sizeof(world.id), "%s", id);
    snprintf(world.title, sizeof(world.title), "%s", title);
    return world;
}

static bool at(const Boat *boat, BoatVec2 p)
{
    float x = boat->position.x - p.x, z = boat->position.y - p.y;
    return x * x + z * z < .01f;
}

enum { WIDTH = 64, HEIGHT = 40 };
static BoatColor pixels[WIDTH * HEIGHT];

// A run as the game runs one: the named start, the local authority, R, the chart, discovery and
// CPU frames; *HASH is of the last frame. Everything that borrows the world is gone afterwards.
static int play(unsigned long long *hash)
{
    static BoatSession session;
    static ObjectStudy objects;
    static WakeLocal local;
    static BoatWorldResources no_table[BOAT_LOCATION_COUNT];
    const BoatWorldPack *world = wake_world();
    const BoatWorldDefinition *location = &world->definition;
    boat_session_init(
        &session, &world->resources, boat_world_test_water(location, false, false, false));
    BoatLaunch launch;
    const char *rejected;
    CHECK(boat_world_launch(&world->resources, "far", &launch, &rejected) && !rejected);
    CHECK(!boat_world_launch(&world->resources, "nowhere", &launch, &rejected));
    boat_session_set_launch(&session, launch.position, launch.heading);
    BoatVec2 start = launch.position;
    CHECK(at(&session.boat, start));
    object_study_reset(
        &objects, &session, false, BOAT_OBJECT_LIFE_TICKS, BOAT_OBJECT_DEFAULT_HEIGHT);
    // The archipelago's table entry is not ready: the session can only use the pack's.
    local = (WakeLocal) { 0 };
    CHECK(wake_local_open(&local, &session, &objects, no_table, 10));
    CHECK(local.local.client.fleet.world.resources == &world->resources);
    CHECK(local.local.server.fleet.world.resources == &world->resources);
    CHECK(wake_local_scripted_drive(&local, &session, &objects, 240));
    CHECK(!at(&session.boat, start));
    boat_session_restart(&session, boat_world_test_water(location, false, false, false)); // R.
    CHECK(at(&session.boat, start) && session.world.resources == &world->resources);
    object_study_reset(
        &objects, &session, false, BOAT_OBJECT_LIFE_TICKS, BOAT_OBJECT_DEFAULT_HEIGHT);
    CHECK(wake_local_restart(&local, &session, &objects, 20));
    CHECK(wake_local_scripted_drive(&local, &session, &objects, 24));
    WakeDiscovery found = { 0 };
    const BoatArchipelagoPlace *home = &world->world.places[0];
    const char *name = wake_discovery_update(&found, location->map, home->position, 1);
    CHECK(name && !strcmp(name, home->name));
    BoatMinimap minimap = { 0 };
    CHECK(boat_minimap_init(&minimap, location));
    CHECK(boat_minimap_compose(&minimap, BOAT_MINIMAP_CHART, NULL, start, 0));
    Renderer3D renderer = { 0 };
    BoatCpuView cpu = { 0 };
    BoatViewState view = boat_session_view(&session);
    CHECK(boat_draw_with_ghost(&renderer, &cpu, pixels, WIDTH, HEIGHT, &view, &session.presentation,
        &session.world, BOAT_CAMERA_DEFAULT, NULL, NULL, 0));
    *hash = 14695981039346656037ull;
    for (size_t i = 0; i < sizeof(pixels); ++i)
        *hash = (*hash ^ ((unsigned char *)pixels)[i]) * 1099511628211ull;
    wake_local_close(&local);
    boat_session_destroy(&session);
    boat_minimap_destroy(&minimap);
    boat_cpu_view_destroy(&cpu);
    renderer3d_destroy(&renderer);
    return 0;
}

static int reenter(void)
{
    WakeWorld a = entry("a", "KIRKVIK");
    unsigned long long first = 0, hash;
    for (int i = 0; i < 10; ++i) {
        CHECK(clean() && enter(&a, "a"));
        const BoatWorldDefinition *location = &wake_world()->definition;
        CHECK(location->id == BOAT_LOCATION_ARCHIPELAGO && location->map == &wake_world()->map);
        CHECK(!strcmp(location->name, "a") && !strcmp(location->title, "KIRKVIK"));
        if (play(&hash))
            return 1;
        first = i ? first : hash;
        CHECK(hash == first);
        CHECK(wake_world_leave() && wake_world_leave());
    }
    CHECK(clean());
    return 0;
}

// The same storage holds each world in turn.
static int switching(void)
{
    WakeWorld worlds[2] = { entry("a", "KIRKVIK"), entry("b", "BATVIK") };
    const char *const files[2] = { "a", "b" };
    const char *const homes[2] = { "HOME", "PORT" };
    unsigned long long hash[2] = { 0 };
    const BoatMapDescription *map = NULL;
    for (int i = 0; i < 9; ++i) {
        int k = i % 2;
        CHECK(enter(&worlds[k], files[k])); // Leaves the last world itself.
        CHECK(!map || map == wake_world()->definition.map);
        map = wake_world()->definition.map;
        CHECK(!strcmp(wake_world()->definition.title, worlds[k].title));
        CHECK(!strcmp(wake_world()->world.places[0].name, homes[k]));
        unsigned long long drawn;
        if (play(&drawn))
            return 1;
        CHECK(i < 2 || drawn == hash[k]);
        hash[k] = drawn;
        if (i % 3 == 0)
            CHECK(wake_world_leave());
    }
    CHECK(hash[0] != hash[1]);
    CHECK(wake_world_leave() && clean());
    return 0;
}

static int refused_leave(void)
{
    WakeWorld a = entry("a", "KIRKVIK"), b = entry("b", "BATVIK");
    CHECK(enter(&a, "a"));
    const BoatWorldPack *world = wake_world();
    BoatMinimap minimap = { 0 };
    BoatWorldResources extra = { 0 };
    CHECK(boat_minimap_init(&minimap, &world->definition));
    CHECK(boat_world_resources_init(&extra, &world->definition));
    CHECK(!wake_world_leave() && wake_world() == world && boat_scenery_of(&world->map));
    char path[2048], failure[320];
    snprintf(path, sizeof(path), "%sb.pack", fixtures);
    CHECK(!wake_world_enter(&b, path, NULL, failure, sizeof(failure)) && b.offered);
    CHECK(!strcmp(failure, "KIRKVIK is still in use."));
    CHECK(!strcmp(world->definition.title, "KIRKVIK") && world->arena);
    boat_minimap_destroy(&minimap);
    CHECK(!wake_world_leave());
    boat_world_resources_destroy(&extra);
    CHECK(wake_world_leave() && clean());
    CHECK(enter(&b, "b") && wake_world_leave() && clean());
    return 0;
}

static int failed_load(void)
{
    WakeWorld a = entry("a", "KIRKVIK"), gone = entry("gone", "GONE");
    char path[2048], failure[320];
    snprintf(path, sizeof(path), "%snone.pack", fixtures);
    CHECK(enter(&a, "a"));
    CHECK(!wake_world_enter(&gone, path, NULL, failure, sizeof(failure)));
    CHECK(strstr(failure, "GONE: file: missing") && !gone.offered && clean());
    snprintf(path, sizeof(path), "%sa.pack", fixtures);
    CHECK(!wake_world_enter(&a, path, "missing.terrain", failure, sizeof(failure)));
    CHECK(strstr(failure, "terrain_patch") && a.offered && clean());
    CHECK(enter(&a, "a"));
    unsigned long long hash;
    if (play(&hash))
        return 1;
    CHECK(wake_world_leave() && clean());
    // Too many open worlds is not the pack's fault, so it stays offered.
    static struct {
        BoatGeneratedWorld world;
        BoatMapDescription map, surface;
    } all[BOAT_GENERATED_WORLDS];
    for (int i = 0; i < BOAT_GENERATED_WORLDS; ++i) {
        all[i].world.map = &all[i].map;
        all[i].world.water_surface = &all[i].surface;
        all[i].map.generated = &all[i].world;
        CHECK(boat_generated_world_open(&all[i].world, &all[i].map, &all[i].surface));
    }
    snprintf(path, sizeof(path), "%sa.pack", fixtures);
    CHECK(
        !wake_world_enter(&a, path, NULL, failure, sizeof(failure)) && a.offered && !wake_world());
    for (int i = 0; i < BOAT_GENERATED_WORLDS; ++i)
        CHECK(boat_generated_world_close(&all[i].world));
    CHECK(clean());
    return 0;
}

static int named_file(void)
{
    WakeWorld file = wake_world_file();
    CHECK(enter(&file, "a"));
    CHECK(!strcmp(wake_world()->definition.name, "pack"));
    CHECK(!strcmp(wake_world()->definition.title, "SEED 24"));
    CHECK(!strcmp(file.title, "WORLD PACK"));
    CHECK(wake_world_leave() && clean());
    return 0;
}

static int music_package(void)
{
    WakeWorlds w = parsed("a|A|a.pack|X| plugins/music-fjords \nb|B|b.pack|X");
    CHECK(w.count == 2 && !w.problems);
    CHECK(!strcmp(w.worlds[0].music, "plugins/music-fjords") && !w.worlds[1].music[0]);
    CHECK(!wake_world_music());
    CHECK(enter(&w.worlds[0], "a"));
    CHECK(wake_world_music() && !strcmp(wake_world_music(), "plugins/music-fjords"));
    CHECK(enter(&w.worlds[1], "b") && !wake_world_music());
    // The registry alone decides: the name of a file says nothing.
    WakeWorld file = wake_world_file();
    CHECK(enter(&file, "a") && !wake_world_music());
    CHECK(wake_world_leave() && clean() && !wake_world_music());
    return 0;
}

static bool copy(const char *folder, const char *from, const char *name)
{
    static unsigned char bytes[8192];
    char path[2048];
    size_t size;
    snprintf(path, sizeof(path), "%s%s.pack", fixtures, from);
    return boat_file_read(path, bytes, sizeof(bytes), &size)
        && !boat_made_worlds_add(folder, name, bytes, size);
}

// WB7: the player's own worlds after the registry's, however full that is.
static int made_worlds(void)
{
    char folder[1100], text[1024] = "", path[2300], failure[320], name[32];
    BoatMadeWorld old[BOAT_MADE_WORLDS];
    snprintf(folder, sizeof(folder), "%smade", fixtures);
    for (unsigned i = 0, n = boat_made_worlds_list(folder, old, BOAT_MADE_WORLDS); i < n; ++i)
        CHECK(boat_made_worlds_delete(folder, old[i].id));
    for (int i = 0; i < WAKE_WORLDS; ++i)
        snprintf(text + strlen(text), sizeof(text) - strlen(text), "w%d|W%d|w.pack|X\n", i, i);
    WakeWorlds w = parsed(text);
    wake_worlds_made(&w, folder);
    CHECK(w.count == WAKE_WORLDS);
    // Named as a registry world, and as a built-in place: the ids still differ.
    CHECK(copy(folder, "a", "W1") && copy(folder, "b", "OUTER") && copy(folder, "tiny", "TINY"));
    CHECK(!boat_made_worlds_add(folder, "BROKEN", "?", 1));
    wake_worlds_made(&w, folder);
    wake_worlds_made(&w, folder); // Replaces the made ones.
    CHECK(w.count == WAKE_WORLDS + 4 && !strcmp(w.worlds[7].id, "w7"));
    CHECK(wake_worlds_find(&w, "w1") == &w.worlds[1] && !wake_worlds_find(&w, "outer"));
    WakeWorld *mine = wake_worlds_find(&w, "made/w1"), *tiny = wake_worlds_find(&w, "made/tiny");
    CHECK(mine && mine->made && mine->offered && !strcmp(mine->title, "W1"));
    CHECK(!strcmp(mine->description, "MADE FROM SEED 24") && !w.worlds[1].made);
    CHECK(wake_worlds_path(&w, mine, path, sizeof(path)) && strstr(path, "made/w1.pack"));
    CHECK(wake_world_enter(mine, path, NULL, failure, sizeof(failure)));
    CHECK(!strcmp(wake_world()->definition.title, "W1") && wake_world_music());
    CHECK(wake_world_leave() && clean());
    // A damaged or refused one stays in the list, to be deleted, and says why.
    WakeWorld *broken = wake_worlds_find(&w, "made/broken");
    CHECK(broken && broken->offered && broken->refusal[0] && strstr(broken->description, "DELETE"));
    CHECK(tiny && !tiny->refusal[0] && wake_worlds_path(&w, tiny, path, sizeof(path)));
    CHECK(!wake_world_enter(tiny, path, NULL, failure, sizeof(failure)));
    CHECK(strstr(failure, "TINY: life: routes") && tiny->offered && clean());
    wake_worlds_made(&w, folder);
    tiny = wake_worlds_find(&w, "made/tiny");
    CHECK(tiny && strstr(tiny->refusal, "routes") && strstr(tiny->description, "DELETE"));
    // As many as the folder keeps.
    for (int i = 0; i < BOAT_MADE_WORLDS - 4; ++i) {
        snprintf(name, sizeof(name), "N%02d", i);
        CHECK(copy(folder, "a", name));
    }
    wake_worlds_made(&w, folder);
    CHECK(w.count == WAKE_WORLDS + BOAT_MADE_WORLDS && wake_worlds_find(&w, "made/n59"));
    wake_worlds_made(&w, "/nonexistent");
    CHECK(w.count == WAKE_WORLDS);
    return 0;
}

int main(int argc, char **argv)
{
    static const TestCase cases[] = { TEST_CASE(parsing), TEST_CASE(bad_lines),
        TEST_CASE(conflicts), TEST_CASE(packs_are_checked), TEST_CASE(modes), TEST_CASE(reenter),
        TEST_CASE(switching), TEST_CASE(refused_leave), TEST_CASE(failed_load),
        TEST_CASE(named_file), TEST_CASE(music_package), TEST_CASE(made_worlds) };
    if (argc < 2)
        return 2;
    snprintf(fixtures, sizeof(fixtures), "%s/", argv[1]);
    int result = test_cases_main(cases, TEST_CASE_COUNT(cases), argc - 1, argv + 1);
    if (!result)
        printf("wake_worlds=ok\n");
    return result;
}
