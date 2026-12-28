#include "scenery/boat_world_write.h"
#include "wake_velocity/wake_world_job.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            fprintf(stderr, "world job check failed at %d: %s\n", __LINE__, #condition);           \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)

// A canvas that only sees that everything stays near the picture.
static int drawn;
static void rect(void *context, BoatRect r, BoatColor color)
{
    (void)context;
    (void)color;
    CHECK(r.width >= 0 && r.height >= 0 && r.x > -400 && r.y > -400 && r.x < 800 && r.y < 800);
    ++drawn;
}
static void line(void *context, BoatVec2 a, BoatVec2 b, float thickness, BoatColor color)
{
    (void)context;
    (void)thickness;
    (void)color;
    CHECK(a.x > -400 && b.x > -400 && a.y > -400 && b.y > -400);
}
static void circle(void *context, BoatVec2 center, float radius, BoatColor color)
{
    (void)context;
    (void)color;
    CHECK(center.x > -400 && radius >= 0);
}
static void scissor(void *context, BoatRect r)
{
    (void)context;
    (void)r;
}
static void end_scissor(void *context) { (void)context; }
static const BoatUiCanvasOps ops = { .fill_rect = rect,
    .draw_line = line,
    .fill_circle = circle,
    .stroke_circle = circle,
    .begin_scissor = scissor,
    .end_scissor = end_scissor };

static WorldInspection keep(void *context, const MadeWorld *made)
{
    (void)context;
    (void)made;
    return INSPECT_KEEP;
}

// The film runs on given seconds, never on the clock. Returns how long it was.
static double watch_film(WakeFilm *film, bool hurry)
{
    BoatUiCanvas canvas = { .ops = &ops, .width = 320, .height = 200 };
    double bar = 0, seconds = 0;
    if (hurry)
        wake_film_hurry(film);
    for (int frame = 0; wake_film_step(film, 1 / 30.); ++frame) {
        CHECK(wake_film_bar(film) >= bar && wake_film_bar(film) <= 1);
        CHECK(wake_film_line(film) && *wake_film_line(film));
        bar = wake_film_bar(film);
        if (frame % 5 == 0) {
            wake_film_draw(film, &canvas, 320, 200, "ESC");
            wake_film_draw(film, &canvas, 160, 346, NULL);
        }
        seconds += 1 / 30.;
        CHECK(seconds < 60);
    }
    return seconds;
}

static void check_made(void)
{
    // Seed 11's first coast is refused.
    WakeWorldJob *job = wake_world_job_start(11, STYLE_HIGH_MOUNTAINS, STYLE_SOME_VILLAGES);
    CHECK(job);
    const WorldOrder order = { .style = &world_style_lofoten, .seed = 11, .inspect = keep };
    MadeWorld *made; // At the same time, and with nobody watching.
    CHECK(world_make(&order, &made) == MAKE_DONE && made->tried == 2);
    size_t size, direct_size;
    unsigned char *direct = boat_world_write(made, &direct_size);
    world_made_free(made);
    wake_world_job_wait(job);
    CHECK(wake_world_job_done(job));
    const void *bytes;
    CHECK(wake_world_job_result(job, &bytes, &size) == WAKE_WORLD_MADE);
    CHECK(direct && size == direct_size && !memcmp(bytes, direct, size));
    free(direct);

    WakeFilm *films[2] = { wake_film_open("ALNES", 11), wake_film_open("ALNES", 11) };
    CHECK(films[0] && films[1]);
    int shots = 0;
    for (WakeShot *shot; (shot = wake_world_job_shot(job)); ++shots)
        wake_film_add(films[0], shot);
    CHECK(shots == 1 + MAKE_STEPS + 1); // The refused coast and the survey come on top.
    wake_world_job_close(job);
    CHECK(wake_film_step(films[0], 100) && wake_film_bar(films[0]) < 1); // A stall skips nothing.
    wake_film_finish(films[0], true);
    drawn = 0;
    const double seconds = watch_film(films[0], false);
    CHECK(drawn > 10000 && wake_film_bar(films[0]) == 1);
    CHECK(seconds > 8 && seconds < 20);
    printf("film: %.1f s\n", seconds);
    // One that nothing ever came of is short and does not fill the bar.
    wake_film_finish(films[1], false);
    CHECK(watch_film(films[1], true) < 2 && wake_film_bar(films[1]) < .5);
    wake_film_close(films[0]);
    wake_film_close(films[1]);
}

static void check_stopped(void)
{
    WakeWorldJob *job = wake_world_job_start(1, STYLE_NO_MOUNTAINS, STYLE_FEW_VILLAGES);
    CHECK(job);
    wake_world_job_stop(job);
    wake_world_job_wait(job);
    const void *bytes;
    size_t size;
    CHECK(wake_world_job_result(job, &bytes, &size) == WAKE_WORLD_STOPPED && !bytes && !size);
    wake_world_job_close(job);
    job = wake_world_job_start(1, STYLE_NO_MOUNTAINS, STYLE_FEW_VILLAGES);
    CHECK(job);
    wake_world_job_close(job); // While it works, as when the window closes.
    wake_world_job_close(NULL);
}

int main(void)
{
    check_stopped();
    check_made();
    return 0;
}
