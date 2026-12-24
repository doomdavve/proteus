/* G5i: the title's own launches of pack worlds, through the game's session function and back, with
 * the CPU renderer and no window. Argument: a directory with a worlds/ directory holding the
 * registry, a.pack, b.pack and tiny.pack (tests/app/world_cli_check.py makes it). */
#define main wake_velocity_main
#include "wake_velocity/wake_velocity.c"
#undef main

#define CHECK(test)                                                                                \
    do {                                                                                           \
        if (!(test)) {                                                                             \
            fprintf(stderr, "%s:%d: %s (%s)\n", __FILE__, __LINE__, #test, study_failure);         \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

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

static char shot[2048];

static int start(const BoatTitleSettings *settings, char *option, char *value)
{
    char *extra[] = { "--renderer", "cpu", "--screenshot", shot, "--time", "0.25", option, value };
    return title_single(settings, option ? 8 : 6, extra);
}

static int launches(const char *directory)
{
    BoatTitleSettings settings;
    char assets[2048];
    snprintf(assets, sizeof(assets), "%s/", directory);
    snprintf(shot, sizeof(shot), "%s/title.png", directory);
    WakeWorlds *worlds = wake_worlds(assets, true); // Before the game would read its own.
    CHECK(registry() == worlds && worlds->count == 4);
    boat_title_defaults(&settings);
    settings.worlds = worlds;
    CHECK(boat_title_select_world(&settings, "a"));
    for (int i = 0; i < 10; ++i) {
        CHECK(!start(&settings, NULL, NULL) && !study_failure[0]);
        CHECK(!wake_world() && none_open() && !boat_scenery_of(&waterfront_outer_map));
    }
    static const char *const route[] = { "a", "b", "a", "b" };
    for (int i = 0; i < 4; ++i) {
        CHECK(boat_title_select_world(&settings, route[i]));
        CHECK(!start(&settings, i % 2 ? "--start" : NULL, "FAR") && !wake_world() && none_open());
        settings.location = BOAT_LOCATION_ARCHIPELAGO; // A built-in place between two worlds.
        CHECK(i != 1 || !start(&settings, NULL, NULL));
    }
    // A session that stops early leaves its world too.
    CHECK(boat_title_select_world(&settings, "a"));
    CHECK(start(&settings, "--start", "NOWHERE") && strstr(study_failure, "No start named"));
    CHECK(!wake_world() && none_open() && boat_title_world(&settings)->offered);
    // The pack of "late" passes the format and is refused when it loads: back to the title with
    // the reason, and the place is not offered again.
    CHECK(!strcmp(worlds->worlds[2].id, "late") && worlds->worlds[2].offered);
    CHECK(boat_title_select_world(&settings, "late"));
    CHECK(start(&settings, NULL, NULL) && strstr(study_failure, "LATE: life: routes"));
    CHECK(!wake_world() && none_open());
    boat_title_check_place(&settings);
    CHECK(settings.location == BOAT_LOCATION_OUTER && !boat_title_select_world(&settings, "late"));
    CHECK(!boat_title_select_world(&settings, "gone") && !worlds->worlds[3].offered);
    CHECK(boat_title_select_world(&settings, "b") && !start(&settings, NULL, NULL));
    CHECK(!study_failure[0] && !wake_world() && none_open());
    return 0;
}

int main(int argc, char **argv)
{
    study_no_audio = true;
    if (argc != 2 || launches(argv[1]))
        return 1;
    printf("wake_world_title=ok\n");
    return 0;
}
