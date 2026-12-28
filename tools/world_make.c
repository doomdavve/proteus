// Makes worlds in the Lofoten style without Python: a world pack for each seed, checked as the game
// checks it when it loads one. A seed whose coast or a later step fails takes its next candidate.
#include "platform/boat_file.h"
#include "platform/host_clock.h"
#include "scenery/boat_world_pack.h"
#include "scenery/boat_world_write.h"
#include "session/boat_made_worlds.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *const usage
    = "usage: world_make [OPTIONS] --output DIRECTORY SEED...\n"
      "       world_make [OPTIONS] --made [--name NAME] SEED...\n"
      "Options: --quiet, --mountains none|low|high, --villages few|some|many.\n"
      "Writes DIRECTORY/SEED.pack for each seed, 0 to 4294967295. Open one in the game with\n"
      "wake_velocity --world-pack FILE.\n"
      "--made keeps the worlds with your own instead, where the game's title lists them under "
      "PLACE.\n"
      "Each gets a place name, or the first one NAME: up to 23 letters, digits and spaces.\n";

static const char *const steps[MAKE_STEPS]
    = { "coast", "terrain", "settlements", "traffic", "mountains and sea", "checking" };

typedef struct {
    bool quiet;
    WorldMakeStep step;
    double began;
    double seconds[MAKE_STEPS];
    unsigned char *pack; // Of the world that passed.
    size_t size;
    char refusal[256];
} Job;

static bool show(void *context, WorldMakeStep step, double done)
{
    Job *job = context;
    double now = host_clock_now();
    job->seconds[job->step] += now - job->began;
    job->began = now;
    job->step = step;
    if (!job->quiet) {
        printf("%3.0f%% %s\n", 100 * done, done < 1 ? steps[step] : "done");
        fflush(stdout);
    }
    return true;
}

static WorldInspection inspect(void *context, const MadeWorld *made)
{
    Job *job = context;
    BoatWorldPackFailure failure;
    job->pack = boat_world_write_checked(made, &job->size, &failure);
    if (job->pack)
        return INSPECT_KEEP;
    boat_world_pack_failure_text(&failure, job->refusal, sizeof(job->refusal));
    return failure.stage == BOAT_WORLD_PACK_MEMORY ? INSPECT_NO_MEMORY : INSPECT_REFUSE;
}

static const char *reason(const Job *job, const WorldCandidate *candidate)
{
    static const char *const faults[]
        = { "made", "its coast is not accepted", "no harbour has open water ahead",
              "it cannot be settled", "there is no start facing a village",
              "mountains do not fit its land", "the sea does not join its water" };
    static const char *const lay[] = { "", "", "", "no harbour fits at the start",
        "the water has a fault", "the start is unsuitable", "buildings or docks overlap" };
    if (candidate->fault == CANDIDATE_REFUSED)
        return job->refusal;
    return candidate->fault == CANDIDATE_UNSETTLED ? lay[candidate->lay] : faults[candidate->fault];
}

// Keep a pack in the FOLDER of made worlds, as NAME or a name of its own. PATH is where.
static bool keep(const char *folder, const char *name, const Job *job, uint32_t seed, char *path,
    size_t capacity)
{
    static const char *const problems[] = { "",
        "a name has up to 23 letters, digits and single spaces", "another world has that name",
        "there is no room for more worlds; delete one", "it cannot be written" };
    char suggested[BOAT_MADE_NAME], id[BOAT_MADE_NAME];
    if (!name) {
        boat_made_worlds_suggest(folder, seed, suggested);
        name = suggested;
    }
    BoatMadeStatus status = boat_made_worlds_add(folder, name, job->pack, job->size);
    if (status)
        fprintf(stderr, "seed %u: %s: %s\n", (unsigned)seed, name, problems[status]);
    return !status && boat_made_worlds_id(name, id)
        && boat_made_worlds_path(folder, id, path, capacity);
}

static bool make(uint32_t seed, const WorldStyle *style, const char *directory, bool made_worlds,
    const char *name, bool quiet)
{
    static const char *const problems[]
        = { "", "refused", "out of memory", "stopped", "no candidate makes a world" };
    Job job = { .quiet = quiet, .began = host_clock_now() };
    const double start = job.began;
    const WorldOrder order
        = { .style = style, .seed = seed, .progress = show, .inspect = inspect, .context = &job };
    MadeWorld *made;
    WorldMakeStatus status = world_make(&order, &made);
    for (int32_t n = 0; made && n < made->tried; ++n)
        if (made->candidates[n].fault)
            printf("seed %u candidate %d: %s\n", (unsigned)seed, (int)n,
                reason(&job, &made->candidates[n]));
    if (status) {
        fprintf(stderr, "seed %u: %s\n", (unsigned)seed, problems[status]);
    } else {
        char path[1024];
        int length = snprintf(path, sizeof(path), "%s/%u.pack", directory, (unsigned)seed);
        if (made_worlds) {
            if (!keep(directory, name, &job, seed, path, sizeof(path)))
                status = MAKE_STOPPED;
        } else if (length < 0 || (size_t)length >= sizeof(path)
            || !boat_file_write_atomic(path, job.pack, job.size)) {
            fprintf(stderr, "seed %u: cannot write %s\n", (unsigned)seed, path);
            status = MAKE_STOPPED;
        }
        if (!status) {
            printf("seed %u: %s, candidate %d, %d settlements, %d craft, %.1f s (", (unsigned)seed,
                path, (int)made->tried - 1, (int)made->world->settled->count,
                (int)made->traffic->craft_count, host_clock_now() - start);
            for (int n = 0; n < MAKE_STEPS; ++n)
                printf("%s%s %.2f", n ? ", " : "", steps[n], job.seconds[n]);
            printf(")\n");
        }
    }
    free(job.pack);
    world_made_free(made);
    return status == MAKE_DONE;
}

// The index of TEXT in WORDS, or -1.
static int choice(const char *text, const char *const words[3])
{
    for (int n = 0; n < 3; ++n)
        if (!strcmp(text, words[n]))
            return n;
    return -1;
}

static bool read_seed(const char *text, uint32_t *seed)
{
    char *rest;
    errno = 0;
    unsigned long long value = strtoull(text, &rest, 10);
    *seed = (uint32_t)value;
    return *text >= '0' && *text <= '9' && !*rest && !errno && value <= UINT32_MAX;
}

int main(int argc, char **argv)
{
    const char *directory = NULL, *name = NULL;
    char data[1024], folder[1024];
    bool quiet = false, made = false, wrong = false, ok = true;
    int seeds = 0, mountains = STYLE_HIGH_MOUNTAINS, villages = STYLE_SOME_VILLAGES;
    for (int n = 1; n < argc; ++n) {
        uint32_t seed;
        if (!strcmp(argv[n], "--help")) {
            fputs(usage, stdout);
            return 0;
        }
        if (!strcmp(argv[n], "--quiet"))
            quiet = true;
        else if (!strcmp(argv[n], "--output") && n + 1 < argc)
            directory = argv[++n];
        else if (!strcmp(argv[n], "--name") && n + 1 < argc)
            name = argv[++n];
        else if (!strcmp(argv[n], "--mountains") && n + 1 < argc)
            mountains = choice(argv[++n], (const char *const[]) { "none", "low", "high" });
        else if (!strcmp(argv[n], "--villages") && n + 1 < argc)
            villages = choice(argv[++n], (const char *const[]) { "few", "some", "many" });
        else if (!strcmp(argv[n], "--made"))
            made = true;
        else if (read_seed(argv[n], &seed))
            argv[++seeds] = argv[n];
        else
            wrong = true;
    }
    if (wrong || mountains < 0 || villages < 0 || made == !!directory || (name && !made)
        || !seeds) {
        fputs(usage, stderr);
        return 2;
    }
    if (made) {
        if (!boat_file_data_directory(data, sizeof(data))
            || !boat_made_worlds_folder(data, folder, sizeof(folder))) {
            fprintf(stderr, "there is no folder for your data\n");
            return 1;
        }
        directory = folder;
        char id[BOAT_MADE_NAME];
        if (name && !boat_made_worlds_id(name, id)) {
            fprintf(stderr, "a name has up to 23 letters, digits and single spaces\n");
            return 2;
        }
    }
    if (!boat_file_make_directories(directory)) {
        fprintf(stderr, "cannot make %s\n", directory);
        return 1;
    }
    const WorldStyle style = world_style_choose(
        &world_style_lofoten, (StyleMountains)mountains, (StyleVillages)villages);
    for (int n = 1; n <= seeds; ++n) {
        uint32_t seed;
        ok = read_seed(argv[n], &seed)
            && make(seed, &style, directory, made, n == 1 ? name : NULL, quiet) && ok;
    }
    return !ok;
}
