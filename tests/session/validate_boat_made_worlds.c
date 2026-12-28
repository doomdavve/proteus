// WB7: the folder of the worlds the player has made. Argument: a scratch directory of its own.
#include "platform/boat_file.h"
#include "session/boat_made_worlds.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            fprintf(stderr, "made worlds check failed at %d: %s\n", __LINE__, #condition);         \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)

static char folder[1024];
static BoatMadeWorld worlds[BOAT_MADE_WORLDS];

// A pack's header, which is all the folder reads.
static const unsigned char pack[64]
    = { 'P', 'W', 'L', 'D', '\r', '\n', 0x1A, '\n', 1, [32] = 1, [36] = 21, [37] = 1 };

static unsigned list(void) { return boat_made_worlds_list(folder, worlds, BOAT_MADE_WORLDS); }

static void check_names(void)
{
    char id[BOAT_MADE_NAME];
    CHECK(boat_made_worlds_id("Stora Vik 2", id) && !strcmp(id, "stora-vik-2"));
    CHECK(boat_made_worlds_id("ABCDEFGHIJKLMNOPQRSTUVW", id) && strlen(id) == 23);
    static const char *const bad[] = { "", " ", " A", "A ", "A  B", "A-B", "../A", "A/B", "A.B",
        "\xc3\x85", "ABCDEFGHIJKLMNOPQRSTUVWX", "CON", "nul", "COM1", "lpt9" };
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); ++i)
        CHECK(!boat_made_worlds_id(bad[i], id));
    char path[2048];
    CHECK(boat_made_worlds_path("f", "a-b", path, sizeof(path)) && !strcmp(path, "f/a-b.pack"));
    CHECK(!boat_made_worlds_path("f", "../a", path, sizeof(path)));
    CHECK(!boat_made_worlds_path("f", "a--b", path, sizeof(path)));
    CHECK(!boat_made_worlds_path("f", "A", path, sizeof(path)));
    CHECK(!boat_made_worlds_path("f", "", path, sizeof(path)));
    CHECK(!boat_made_worlds_path("f", "a-b", path, 5));
}

static void check_keeping(void)
{
    CHECK(list() == 0); // No folder yet.
    CHECK(boat_made_worlds_add(folder, "Stora Vik", pack, sizeof(pack)) == BOAT_MADE_OK);
    CHECK(boat_made_worlds_add(folder, "STORA VIK", "x", 1) == BOAT_MADE_TAKEN);
    CHECK(boat_made_worlds_add(folder, "../Vik", pack, sizeof(pack)) == BOAT_MADE_BAD_NAME);
    CHECK(boat_made_worlds_add(folder, "ALNES", "damaged", 7) == BOAT_MADE_OK);
    // Files that are not named like worlds are left alone.
    char path[2048];
    snprintf(path, sizeof(path), "%s/My World.pack", folder);
    CHECK(boat_file_write_atomic(path, pack, sizeof(pack)));
    CHECK(list() == 2);
    CHECK(!strcmp(worlds[0].id, "alnes") && !worlds[0].readable && !worlds[0].seed_set);
    CHECK(!strcmp(worlds[1].id, "stora-vik") && !strcmp(worlds[1].name, "STORA VIK"));
    CHECK(worlds[1].readable && worlds[1].seed_set && worlds[1].seed == 277);
    CHECK(boat_made_worlds_list(folder, worlds, 1) == 1);

    CHECK(boat_made_worlds_rename(folder, "stora-vik", "alnes") == BOAT_MADE_TAKEN);
    CHECK(boat_made_worlds_rename(folder, "stora-vik", "a.b") == BOAT_MADE_BAD_NAME);
    CHECK(boat_made_worlds_rename(folder, "stora-vik", "Stora Vik") == BOAT_MADE_OK);
    CHECK(boat_made_worlds_rename(folder, "gone", "new") == BOAT_MADE_FILE);
    CHECK(boat_made_worlds_rename(folder, "stora-vik", "Lilla Vik") == BOAT_MADE_OK);
    CHECK(list() == 2 && !strcmp(worlds[1].name, "LILLA VIK") && worlds[1].seed == 277);

    CHECK(!boat_made_worlds_delete(folder, "../worlds/alnes"));
    CHECK(boat_made_worlds_delete(folder, "alnes"));
    CHECK(list() == 1 && !strcmp(worlds[0].id, "lilla-vik") && boat_file_exists(path));
    CHECK(boat_file_remove_save(path) && boat_made_worlds_delete(folder, "lilla-vik"));
    CHECK(list() == 0);
}

// The same seed until the folder is full: every name is new, and the list keeps them all.
static void check_many(void)
{
    char name[BOAT_MADE_NAME], first[BOAT_MADE_NAME], id[BOAT_MADE_NAME];
    boat_made_worlds_suggest(folder, 7, first);
    for (unsigned i = 0; i < BOAT_MADE_WORLDS; ++i) {
        boat_made_worlds_suggest(folder, 7, name);
        CHECK(i ? !strncmp(name, first, strlen(first)) : !strcmp(name, first));
        CHECK(boat_made_worlds_add(folder, name, pack, sizeof(pack)) == BOAT_MADE_OK);
    }
    CHECK(list() == BOAT_MADE_WORLDS);
    CHECK(boat_made_worlds_add(folder, "ONE MORE", pack, sizeof(pack)) == BOAT_MADE_FULL);
    for (unsigned i = 0; i < BOAT_MADE_WORLDS; ++i)
        CHECK(boat_made_worlds_delete(folder, worlds[i].id));
    CHECK(list() == 0);
    // Any seed has a name that can be kept, and neighbours differ.
    for (uint32_t seed = 0; seed < 2000; ++seed) {
        boat_made_worlds_suggest(folder, seed, name);
        CHECK(boat_made_worlds_id(name, id));
        CHECK(!seed || strcmp(name, first));
        memcpy(first, name, sizeof(first));
    }
    boat_made_worlds_suggest(folder, UINT32_MAX, name);
    CHECK(boat_made_worlds_id(name, id));
}

int main(int argc, char **argv)
{
    CHECK(argc == 2 && boat_made_worlds_folder(argv[1], folder, sizeof(folder)));
    CHECK(!boat_made_worlds_folder(argv[1], folder, 4));
    CHECK(boat_made_worlds_folder(argv[1], folder, sizeof(folder)));
    // What a failed run left behind.
    for (unsigned i = 0, count = list(); i < count; ++i)
        CHECK(boat_made_worlds_delete(folder, worlds[i].id));
    check_names();
    check_keeping();
    check_many();
    printf("made_worlds=ok\n");
    return 0;
}
