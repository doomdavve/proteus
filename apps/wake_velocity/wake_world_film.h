#ifndef WAKE_WORLD_FILM_H
#define WAKE_WORLD_FILM_H

// The show while a world is made: a chart that follows the work itself. Coasts rise from the sea
// and sink again when they are refused, sites are surveyed, houses go up in the order they were
// placed, boats try their routes and the mountains come last. Everything on it is taken from the
// generator; only the pace is the film's, so that a fast computer does not spoil it.
//
// Shots are taken on the thread that makes the world and then handed over; a film belongs to the
// drawing thread. Time comes from the caller.
#include "render/boat_ui_canvas.h"
#include "worldgen/world_make.h"

#include <stdbool.h>
#include <stdint.h>

typedef struct WakeShot WakeShot;
// What GLIMPSE shows, copied. NULL without memory: the film does without it.
WakeShot *wake_shot_take(const WorldGlimpse *glimpse);
void wake_shot_free(WakeShot *shot); // Accepts NULL.

typedef struct WakeFilm WakeFilm;
WakeFilm *wake_film_open(const char *name, uint32_t seed); // NULL without memory.
void wake_film_close(WakeFilm *film); // Accepts NULL.
// The next shot, which the film then owns.
void wake_film_add(WakeFilm *film, WakeShot *shot);
// No more shots come. MADE: the world is there.
void wake_film_finish(WakeFilm *film, bool made);
void wake_film_hurry(WakeFilm *film); // The rest at a run.
// SECONDS later. False once a finished film has been shown.
bool wake_film_step(WakeFilm *film, double seconds);
double wake_film_bar(const WakeFilm *film); // 0 to 1, never less than before.
const char *wake_film_line(const WakeFilm *film); // What it claims to be doing.
// On a canvas of WIDTH x HEIGHT, at least 320x200 or 160x320. HELP says which keys do something.
void wake_film_draw(WakeFilm *film, BoatUiCanvas *canvas, int width, int height, const char *help);

#endif
