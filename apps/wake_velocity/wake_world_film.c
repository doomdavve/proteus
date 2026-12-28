#include "wake_velocity/wake_world_film.h"

#include "core/boat_route_path.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    CROP = 188, // Samples across the coast, 32 m apart.
    SEA = 22, // More on each side in a finished world.
    LAND = CROP + 2 * SEA,
    MAP = 136, // Pixels of the chart.
    DEEP = -300, // Decimetres.
    LINES = 24, // Routes.
    LINE_POINTS = 1024,
    TRACK = 72, // Points of a craft's voyage.
    LOG = 3
};
static const double stamp_time = .3, sink_time = .35, turn_time = .7, finale_time = 3.6;

// Places on a shot are in crops from its corner: 0 to 1, or a little outside in the sea around.
typedef struct {
    float x, y;
} Spot;

typedef struct {
    Spot at;
    int role;
    bool built;
    char name[SETTLE_NAME];
} Site;

struct WakeShot {
    WakeShot *next;
    WorldMakeStep step;
    bool survey; // The sites before anything is built.
    int number; // Of the candidate, from 1.
    CandidateFault fault;
    int turns; // Clockwise quarter turns that the coast still has to make.
    int highest; // Decimetres.
    int site_count, line_count, craft_count, houses;
    Site sites[SETTLE_SITES];
    struct {
        int first, count;
    } lines[LINES];
    Spot line_points[LINE_POINTS];
    Spot tracks[TRAFFIC_CRAFT][TRACK];
    char fact[20], reason[32];
    int16_t land[LAND * LAND]; // Decimetres; 0 and below is water. Rows southwards.
};

struct WakeFilm {
    WakeShot *shot, *before, *queue; // BEFORE is of the same candidate, or NULL.
    int queued;
    char name[32];
    uint32_t seed;
    double clock, age, bar; // AGE is of the shot, which hurrying makes pass faster.
    double line_since;
    const char *const *line_set;
    unsigned line;
    bool finished, made, hurry;
    char facts[MAKE_STEPS][20], log[LOG][48];
    BoatColor pixels[MAP][MAP];
    bool wet[MAP][MAP];
};

// --- shots -----------------------------------------------------------------------------------

static const char *coast_fault(const Coast *c)
{
    if (!c->islands_ok)
        return "DULL ISLANDS";
    if (!c->journey_ok)
        return c->journey.fault == COAST_JOURNEY_FEW_PASSAGES ? "TOO FEW SOUNDS"
            : c->journey.fault == COAST_JOURNEY_FEW_ISLANDS   ? "TOO FEW ISLANDS"
                                                              : "NOWHERE TO SAIL";
    return "TOO FEW HARBOURS";
}

static const char *fault_text(const WorldGlimpse *g)
{
    switch (g->fault) {
    case CANDIDATE_COAST:
        return coast_fault(g->coast);
    case CANDIDATE_NO_RUN:
        return "NO OPEN WATER AHEAD";
    case CANDIDATE_UNSETTLED:
        return "NOBODY CAN LIVE HERE";
    case CANDIDATE_NO_START:
        return "NO VIEW OF A VILLAGE";
    case CANDIDATE_NO_RANGE:
        return "NO ROOM FOR MOUNTAINS";
    case CANDIDATE_OCEAN:
        return "THE SEA LEAKS";
    case CANDIDATE_REFUSED:
        return "FAILED ITS SEA TRIAL";
    default:
        return "";
    }
}

static int16_t decimetres(double metres)
{
    return (int16_t)(metres > 3000 ? 30000 : metres < -3000 ? -30000 : lround(metres * 10));
}

// The land as far as the work has come. The crop's samples run against the atlas's cells.
static void take_land(WakeShot *shot, const WorldGlimpse *g)
{
    const int32_t *depth = g->place && g->step != MAKE_COAST ? g->place->height : g->coast->height;
    const TerrainMesh *mesh = g->made->mesh.ground ? &g->made->mesh : NULL;
    const int left = mesh ? (int)lround((g->brief->x0 - (double)mesh->x0) / (double)mesh->step) : 0;
    const int top = mesh ? (int)lround((g->brief->z0 - (double)mesh->z0) / (double)mesh->step) : 0;
    for (int row = 0; row < LAND; ++row) {
        for (int column = 0; column < LAND; ++column) {
            const int x = column - SEA, y = row - SEA;
            int16_t height = DEEP;
            if (x >= 0 && y >= 0 && x < CROP && y < CROP) {
                const int last = ATLAS_HALO + TERRAIN_RANGE_SIDE - 1;
                const int cell = (last - 2 * y) * ATLAS_SIDE + last - 2 * x;
                height = decimetres(depth[cell] / 1000.);
                if (height > 0 && g->fields)
                    height = decimetres(fmax(.1, g->fields->heights[cell]));
            }
            const int across = x + left, down = y + top;
            if (mesh && across >= 0 && down >= 0 && across < mesh->columns && down < mesh->rows) {
                const int ground = mesh->ground[down * mesh->columns + across];
                height = ground ? decimetres(fmax(.1, ground / 100.)) : height > 0 ? -1 : height;
            }
            shot->land[row * LAND + column] = height;
            if (height > shot->highest)
                shot->highest = height;
        }
    }
}

static Spot spot(const WorldGlimpse *g, double x, double z)
{
    const double width = g->brief->x1 - g->brief->x0;
    return (Spot) { (float)((x - g->brief->x0) / width), (float)((z - g->brief->z0) / width) };
}

static void take_survey(WakeShot *shot, const WorldGlimpse *g)
{
    const SettleBrief *brief = &g->brief->settle;
    for (size_t n = 0; n < brief->site_count && shot->site_count < SETTLE_SITES; ++n)
        shot->sites[shot->site_count++]
            = (Site) { .at = spot(g, brief->sites[n].shore.x, brief->sites[n].shore.z),
                  .role = brief->sites[n].role };
    int points = 0;
    for (size_t n = 0; n < brief->route_count && shot->line_count < LINES; ++n) {
        const SettleRoute *route = &brief->routes[n];
        const int every = 1 + route->count / 64;
        const int count = 1 + (route->count - 1) / every;
        if (points + count > LINE_POINTS)
            break;
        shot->lines[shot->line_count].first = points;
        shot->lines[shot->line_count++].count = count;
        for (int k = 0; k < count; ++k) {
            const AtlasPoint *p = &brief->route_points[route->first + k * every];
            shot->line_points[points++] = spot(g, p->x, p->z);
        }
    }
}

static void take_world(WakeShot *shot, const WorldGlimpse *g)
{
    const SettleWorld *settled = g->made->world->settled;
    for (int32_t n = 0; settled && n < settled->count; ++n) {
        const Settlement *plan = &settled->plans[n];
        Site *site = &shot->sites[shot->site_count++];
        *site = (Site) {
            .at = spot(g, plan->centre.x, plan->centre.z), .role = plan->role, .built = true
        };
        memcpy(site->name, plan->name, sizeof(site->name));
        site->name[sizeof(site->name) - 1] = 0;
        shot->houses += plan->house_count + plan->shed_count;
    }
    const Traffic *traffic = g->made->traffic;
    for (int32_t n = 0; traffic && n < traffic->craft_count; ++n) {
        const TrafficCraft *craft = &traffic->crafts[n];
        Spot *track = shot->tracks[shot->craft_count];
        bool ok = craft->total_ticks > 0;
        for (int k = 0; k < TRACK && ok; ++k) {
            BoatRoutePose pose;
            double yaw;
            const uint64_t tick = (craft->total_ticks - 1) * (uint64_t)k / (TRACK - 1);
            ok = boat_route_path_evaluate_valid(
                &craft->path, craft->total_ticks, tick, &pose, &yaw);
            if (ok)
                track[k] = spot(g, pose.x, pose.z);
        }
        shot->craft_count += ok;
    }
}

WakeShot *wake_shot_take(const WorldGlimpse *g)
{
    WakeShot *shot = g->coast ? calloc(1, sizeof(*shot)) : NULL;
    if (!shot)
        return NULL;
    shot->step = g->step;
    shot->number = g->candidate + 1;
    shot->fault = g->fault;
    shot->survey = g->step == MAKE_SETTLE && !g->fault && !g->made->world;
    shot->turns = g->step == MAKE_COAST && g->place && !g->fault ? g->place->turns : 0;
    take_land(shot, g);
    if (shot->survey)
        take_survey(shot, g);
    else if (g->made->world && g->brief)
        take_world(shot, g);
    snprintf(shot->reason, sizeof(shot->reason), "%s", fault_text(g));
    switch (g->step) {
    case MAKE_COAST:
        snprintf(shot->fact, sizeof(shot->fact), "%d ISLANDS", (int)g->coast->island_count);
        break;
    case MAKE_SETTLE:
        if (shot->survey)
            snprintf(shot->fact, sizeof(shot->fact), "%d SITES", shot->site_count);
        else
            snprintf(shot->fact, sizeof(shot->fact), "%d HOUSES", shot->houses);
        break;
    case MAKE_TRAFFIC:
        snprintf(shot->fact, sizeof(shot->fact), "%d SAILING", shot->craft_count);
        break;
    case MAKE_INSPECT:
        snprintf(shot->fact, sizeof(shot->fact), "SEAWORTHY");
        break;
    default:
        snprintf(shot->fact, sizeof(shot->fact), "%d M", shot->highest / 10);
    }
    return shot;
}

void wake_shot_free(WakeShot *shot) { free(shot); }

// --- what it says ----------------------------------------------------------------------------

enum { SAYINGS = 10 };
static const char *const opening[SAYINGS]
    = { "UNFOLDING THE SEA", "WETTING THE WATER", "FINDING NORTH", "SHARPENING THE PENCILS",
          "ASKING A GULL FOR DIRECTIONS", "FILLING THE OCEAN", "LICKING A FINGER FOR WIND",
          "BORROWING A HORIZON", "UNTANGLING THE ROPES", "PUTTING THE KETTLE ON" };
static const char *const sayings[MAKE_STEPS][SAYINGS] = {
    { "FLABBERGASTING THE FJORDS", "ARCHIPELAGATING", "SKERRYFYING", "NIBBLING THE COASTLINE",
        "PULLING ISLANDS UP BY THE EARS", "CRINKLING THE EDGES", "SPRINKLING SKERRIES",
        "PERSUADING ROCKS TO FLOAT", "FJORDICATING", "COUNTING ISLANDS TWICE" },
    { "HUMPING UP THE HILLS", "COMBING THE GRASS", "MOSSIFYING", "FLUFFING THE HEATHER",
        "BOULDERIZING THE BEACHES", "IRONING THE MEADOWS", "ROUGHING UP THE SHORE",
        "PAINTING IT GREEN, MOSTLY", "UNDULATING", "HIDING A TROLL" },
    { "HAGGLING OVER SEA VIEWS", "BOATHOUSIFYING", "PAINTING IT FALU RED",
        "HAMMERING JETTIES TOGETHER", "INTRODUCING THE NEIGHBOURS", "HANGING UP THE CURTAINS",
        "NAILING DOWN THE VILLAGE", "ARGUING ABOUT THE FENCE", "COSYFICATING",
        "HOISTING THE FLAGPOLES" },
    { "TEACHING FERRIES THE TIME", "HERDING GULLS", "BRIBING THE HARBOUR MASTER",
        "TANGLING THE NETS", "LOOKING BOTH WAYS", "WAKING THE FISHERMEN", "DIESELIFICATING",
        "PRACTISING THE HORN", "SELLING TICKETS TO SHEEP", "UNTYING THE WRONG BOAT" },
    { "YANKING UP MOUNTAINS", "CRUMPLING THE GRANITE", "PEAKIFICATING", "APPLYING SNOW WITH CARE",
        "WAKING THE TROLL AGAIN", "STACKING ROCK ON ROCK", "ROLLING OUT THE OCEAN",
        "TUCKING IN THE HORIZON", "MOUNTAINEERING, BACKWARDS", "ADDING ECHOES" },
    { "KICKING THE HULLS", "CHECKING FOR LEAKS", "READING THE SMALL PRINT", "POKING IT WITH AN OAR",
        "TASTING THE WATER", "SEAWORTHIFYING", "COUNTING THE SHEEP", "SQUINTING AT THE MAP",
        "KNOCKING ON DOORS", "SWEEPING UP THE SAWDUST" },
};
static const char *const regrets[SAYINGS]
    = { "NO, NOT LIKE THAT", "PRETEND YOU DID NOT SEE IT", "BACK INTO THE SEA WITH IT",
          "THAT ONE WAS A POTATO", "WHO DREW THIS", "ONCE MORE, WITH FEELING", "BLAMING THE TIDE",
          "SINKING THE EVIDENCE", "WE DO NOT TALK ABOUT IT", "UNDO, UNDO, UNDO" };
static const char *const farewell[SAYINGS] = { "CAST OFF", "MIND THE GULLS", "ALL YOURS, SKIPPER",
    "STILL WET, DO NOT TOUCH", "SMELLS OF TAR AND COFFEE", "FRESH OUT OF THE SEA", "ANCHORS AWEIGH",
    "NOBODY HAS BEEN HERE BEFORE", "THE COFFEE IS READY", "GO AND SEE IT" };
static const char *const no_luck[] = { "THE SEA KEEPS THIS ONE" };
static const char *const stamps[] = { "NOPE", "SOGGY", "NEJ", "AGAIN" };

// --- its pace --------------------------------------------------------------------------------

static double ease(double t) { return t <= 0 ? 0 : t >= 1 ? 1 : t * t * (3 - 2 * t); }

static double show_time(const WakeShot *shot)
{
    static const double times[MAKE_STEPS] = { 1.3, 1.2, 1.7, 2.4, 2.2, 1.4 };
    if (!shot)
        return .8;
    if (shot->fault)
        return .5 + stamp_time + sink_time;
    if (shot->survey)
        return 1.3;
    return times[shot->step] + (shot->turns ? turn_time : 0);
}

// Where the bar is once SHOT has been shown. The film's own shares, not the work's.
static double bar_after(const WakeShot *shot)
{
    static const double ends[MAKE_STEPS] = { .16, .28, .56, .74, .9, 1 };
    return !shot ? .02 : shot->fault ? 0 : shot->survey ? .38 : ends[shot->step];
}

// The step that is waited for when SHOT is over.
static WorldMakeStep working(const WakeShot *shot)
{
    if (!shot || shot->fault)
        return MAKE_COAST;
    if (shot->survey)
        return MAKE_SETTLE;
    return shot->step == MAKE_INSPECT ? MAKE_INSPECT : (WorldMakeStep)(shot->step + 1);
}

static double waited(const WakeFilm *film) { return film->age - show_time(film->shot); }

static bool ended(const WakeFilm *film)
{
    return film->finished && !film->queue && waited(film) >= 0;
}

static void note(WakeFilm *film, const WakeShot *shot)
{
    if (shot->fault) {
        memmove(film->log[0], film->log[1], sizeof(film->log) - sizeof(film->log[0]));
        snprintf(film->log[LOG - 1], sizeof(film->log[0]), "%d. %s", shot->number, shot->reason);
        memset(film->facts, 0, sizeof(film->facts));
    } else
        memcpy(film->facts[shot->step], shot->fact, sizeof(shot->fact));
}

static void next_shot(WakeFilm *film)
{
    wake_shot_free(film->before);
    film->before = film->shot;
    film->shot = film->queue;
    film->queue = film->shot->next;
    film->shot->next = NULL;
    --film->queued;
    if (film->before && (film->before->fault || film->before->number != film->shot->number)) {
        wake_shot_free(film->before);
        film->before = NULL;
    }
    film->age = 0;
    note(film, film->shot);
}

static void choose_line(WakeFilm *film)
{
    const char *const *set;
    if (ended(film))
        set = film->made ? farewell : no_luck;
    else if (!film->shot)
        set = opening;
    else if (film->shot->fault)
        set = regrets;
    else
        set = sayings[waited(film) < 0 ? film->shot->step : working(film->shot)];
    // Coasts can be refused quicker than anyone reads.
    const double shown = film->clock - film->line_since;
    if ((set == film->line_set || !film->line_set) ? shown < 1.7 : shown < .7)
        return;
    if (set == film->line_set && ended(film))
        return; // The last words stay.
    film->line += set == film->line_set ? 1 : 3;
    film->line_set = set;
    film->line_since = film->clock;
}

WakeFilm *wake_film_open(const char *name, uint32_t seed)
{
    WakeFilm *film = calloc(1, sizeof(*film));
    if (!film)
        return NULL;
    snprintf(film->name, sizeof(film->name), "%s", name);
    film->seed = seed;
    film->line = seed % SAYINGS;
    film->line_set = opening;
    return film;
}

void wake_film_close(WakeFilm *film)
{
    if (!film)
        return;
    while (film->queue) {
        WakeShot *next = film->queue->next;
        wake_shot_free(film->queue);
        film->queue = next;
    }
    wake_shot_free(film->shot);
    wake_shot_free(film->before);
    free(film);
}

void wake_film_add(WakeFilm *film, WakeShot *shot)
{
    WakeShot **end = &film->queue;
    while (*end)
        end = &(*end)->next;
    shot->next = NULL;
    *end = shot;
    ++film->queued;
}

void wake_film_finish(WakeFilm *film, bool made)
{
    film->finished = true;
    film->made = made;
}

void wake_film_hurry(WakeFilm *film) { film->hurry = true; }

bool wake_film_step(WakeFilm *film, double seconds)
{
    film->clock += seconds;
    // A row of refused coasts goes by faster the longer it is.
    double speed = film->shot && film->shot->fault && film->queued > 1 ? 1 + .5 * film->queued : 1;
    speed = fmin(speed, 4) * (film->hurry ? 4 : 1);
    film->age += seconds * speed;
    if (film->queue && waited(film) >= 0)
        next_shot(film);
    const double from = film->before ? bar_after(film->before) : film->shot ? .02 : 0;
    double bar = bar_after(film->shot);
    if (film->shot && film->shot->fault)
        bar = film->bar;
    else if (waited(film) < 0)
        bar = from + (bar - from) * ease(film->age / show_time(film->shot));
    else if (!film->finished) { // On towards the next one, but never there.
        const WakeShot *shot = film->shot;
        const double next = !shot       ? .16
            : shot->survey              ? .56
            : shot->step >= MAKE_FINISH ? 1
                                        : bar + .1;
        bar += (next - bar) * .8 * (1 - exp(-waited(film) / 2.5));
    }
    film->bar = fmax(film->bar, fmin(bar, 1));
    choose_line(film);
    return !(
        ended(film) && waited(film) >= (film->hurry ? 4 : 1) * (film->made ? finale_time : 1.6));
}

double wake_film_bar(const WakeFilm *film) { return film->bar; }

const char *wake_film_line(const WakeFilm *film) { return film->line_set[film->line % SAYINGS]; }

// --- the chart -------------------------------------------------------------------------------

typedef struct {
    double angle, span; // Clockwise, and crops across the chart.
    double level; // Of the sea, in decimetres.
    double risen; // From BEFORE's land to the shot's.
    double painted; // How far the colours have come from the north-west corner.
    int shake;
} View;

static View look(const WakeFilm *film)
{
    const WakeShot *shot = film->shot;
    const double wide = (double)LAND / CROP, age = film->age;
    View v = { .span = 1, .risen = 1, .painted = 2 };
    if (!shot)
        return v;
    if (shot->step == MAKE_COAST) {
        v.painted = -1;
        v.level = shot->highest * (1 - ease(age / (shot->fault ? .45 : .8)));
        if (shot->turns)
            v.angle = shot->turns * 1.5707963267948966 * ease((age - 1) / turn_time);
    } else if (shot->step == MAKE_TERRAIN) {
        v.risen = ease(age / .8);
        v.painted = 2.2 * age / 1.1 - .1;
    } else if (shot->step == MAKE_FINISH && !shot->fault) {
        v.risen = ease((age - .3) / 1.2);
        v.span = 1 + (wide - 1) * ease((age - 1.2) / .9);
        v.shake = age > .2 && age < 1.5 ? (int)(age * 24) % 3 - 1 : 0;
    } else if (shot->step == MAKE_INSPECT) {
        v.span = wide;
    }
    if (shot->fault)
        v.level += (shot->highest + 1) * ease((age - .5 - stamp_time) / sink_time);
    return v;
}

static int height_at(const WakeShot *shot, int column, int row)
{
    return column < 0 || row < 0 || column >= LAND || row >= LAND ? DEEP
                                                                  : shot->land[row * LAND + column];
}

static double mixed_height(const WakeFilm *film, const View *v, int column, int row)
{
    const double now = height_at(film->shot, column, row);
    if (v->risen >= 1 || !film->before || film->before->turns)
        return now;
    const double then = height_at(film->before, column, row);
    return then + (now - then) * v->risen;
}

static BoatColor tone(int r, int g, int b, double light)
{
    const double c[3] = { r * light, g * light, b * light };
    return (BoatColor) { (uint8_t)fmin(c[0], 255), (uint8_t)fmin(c[1], 255),
        (uint8_t)fmin(c[2], 255), 255 };
}

static BoatColor land_colour(double height, double slope, bool painted)
{
    static const double lights[] = { .74, .9, 1, 1.14 };
    const double light = lights[slope < -25 ? 0 : slope < -4 ? 1 : slope < 12 ? 2 : 3];
    if (!painted) // A chart: sand, darker at each contour.
        return tone(221, 202, 148, .82 + .06 * (double)((int)(height / 60) % 4));
    const WorldStyle *style = &world_style_lofoten;
    int band = 0;
    while (band + 1 < style->palette_count && height / 10 >= style->palette[band].below)
        ++band;
    const SurfaceBand *b = &style->palette[band];
    return tone(b->rgb[0], b->rgb[1], b->rgb[2], light * 1.12);
}

static BoatColor sea_colour(double depth, int x, int y, double clock)
{
    const unsigned mix = (unsigned)(x * 73 + y * 179) ^ (unsigned)(y * 31);
    if ((mix + (unsigned)(clock * 3)) % 97 == 0)
        return tone(96, 160, 184, 1); // A glint.
    return depth < 25 ? tone(64, 134, 156, 1)
        : depth < 90  ? tone(48, 112, 142, 1)
        : depth < 200 ? tone(38, 94, 126, 1)
                      : tone(32, 80, 112, 1);
}

static void paint(WakeFilm *film, const View *v)
{
    const double turn = cos(v->angle), lean = sin(v->angle);
    for (int y = 0; y < MAP; ++y) {
        for (int x = 0; x < MAP; ++x) {
            const double a = ((x + .5) / MAP - .5) * v->span, b = ((y + .5) / MAP - .5) * v->span;
            const double u = a * turn + b * lean, w = b * turn - a * lean;
            const int column = SEA + (int)floor((u + .5) * CROP);
            const int row = SEA + (int)floor((w + .5) * CROP);
            const double height = film->shot ? mixed_height(film, v, column, row) : DEEP;
            film->wet[y][x] = height <= v->level;
            if (film->wet[y][x]) {
                film->pixels[y][x] = sea_colour(v->level - height, x, y, film->clock);
                continue;
            }
            const double front = v->painted - (double)(x + y) / MAP;
            const double slope = mixed_height(film, v, column + 1, row + 1)
                - mixed_height(film, v, column - 1, row - 1);
            film->pixels[y][x] = fabs(front) < .02 ? tone(255, 250, 214, 1)
                                                   : land_colour(height, slope, front > 0);
        }
    }
    for (int y = 1; y < MAP - 1; ++y) // Surf.
        for (int x = 1; x < MAP - 1; ++x)
            if (film->wet[y][x]
                && !(film->wet[y - 1][x] && film->wet[y + 1][x] && film->wet[y][x - 1]
                    && film->wet[y][x + 1]))
                film->pixels[y][x] = (x * 3 + y * 5 + (int)(film->clock * 5)) % 7 < 2
                    ? tone(226, 240, 236, 1)
                    : tone(104, 172, 184, 1);
}

static bool same(BoatColor a, BoatColor b) { return a.r == b.r && a.g == b.g && a.b == b.b; }

static void draw_pixels(const WakeFilm *film, BoatUiCanvas *canvas, int left, int top)
{
    for (int y = 0; y < MAP; ++y)
        for (int x = 0, end; x < MAP; x = end) {
            for (end = x + 1; end < MAP && same(film->pixels[y][x], film->pixels[y][end]);)
                ++end;
            boat_ui_canvas_fill_rect_i(canvas, left + x, top + y, end - x, 1, film->pixels[y][x]);
        }
}

// --- on the chart ----------------------------------------------------------------------------

static const BoatColor white = { 255, 255, 255, 255 }, black = { 14, 26, 36, 255 };
static const BoatColor red = { 206, 58, 46, 255 }, yellow = { 255, 218, 83, 255 };

typedef struct {
    BoatUiCanvas *canvas;
    int left, top; // Of the chart.
    double span;
} Chart;

static BoatVec2 on_chart(const Chart *c, Spot s)
{
    return (BoatVec2) { (float)(c->left + ((s.x - .5) / c->span + .5) * MAP),
        (float)(c->top + ((s.y - .5) / c->span + .5) * MAP) };
}

static void dot(const Chart *c, float x, float y, int width, int height, BoatColor colour)
{
    boat_ui_canvas_fill_rect_i(
        c->canvas, (int)floorf(x) - width / 2, (int)floorf(y) - height / 2, width, height, colour);
}

static BoatColor faded(BoatColor colour, double alpha)
{
    colour.a = (uint8_t)(255 * fmax(0, fmin(alpha, 1)));
    return colour;
}

// Houses, or the mast of a marina, or the shed of a boathouse; GROWN from 0 to 1.
static void draw_site(const Chart *c, const Site *site, double grown)
{
    const BoatVec2 p = on_chart(c, site->at);
    const float hop = (float)(3 * sin(grown * 3.14159265)); // They land with a bounce.
    if (grown <= 0)
        return;
    if (site->role == COAST_BOATHOUSE) {
        dot(c, p.x, p.y - hop, 3, 3, black);
        dot(c, p.x, p.y - hop, 2, 2, red);
        return;
    }
    dot(c, p.x, p.y - hop, 7, 6, black);
    dot(c, p.x, p.y - hop + 1, 5, 3, site->role == COAST_VILLAGE ? red : white);
    dot(c, p.x, p.y - hop - 1, 5, 1, site->role == COAST_FISHING ? yellow : white);
    if (site->role == COAST_MARINA)
        dot(c, p.x, p.y - hop - 4, 1, 4, white);
}

static void draw_survey(const Chart *c, const WakeFilm *film)
{
    const WakeShot *shot = film->shot;
    const double drawn = film->age / 1.1;
    for (int n = 0; n < shot->line_count; ++n)
        for (int k = 0; k < shot->lines[n].count * fmin(drawn, 1); ++k)
            if ((k + (int)(film->clock * 6)) % 3) { // Boats keep to these, so docks may not.
                const BoatVec2 p = on_chart(c, shot->line_points[shot->lines[n].first + k]);
                dot(c, p.x, p.y, 1, 1, faded(white, .7));
            }
    for (int n = 0; n < shot->site_count * fmin(drawn, 1); ++n) {
        const BoatVec2 p = on_chart(c, shot->sites[n].at);
        const float pulse = (float)(1.5 + fmod(film->clock * 2 + n * .37, 1) * 2.5);
        boat_ui_canvas_stroke_circle(c->canvas, p, pulse, faded(yellow, 1.2 - pulse / 4));
        dot(c, p.x, p.y, 1, 1, yellow);
    }
    if (film->age < .9 || !shot->site_count)
        return;
    // A surveyor who cannot decide.
    const Site *site = &shot->sites[(unsigned)(film->clock * 5) * 7u % (unsigned)shot->site_count];
    const BoatVec2 p = on_chart(c, site->at);
    boat_ui_canvas_draw_line_i(
        c->canvas, c->left, (int)p.y, c->left + MAP - 1, (int)p.y, faded(white, .25));
    boat_ui_canvas_draw_line_i(
        c->canvas, (int)p.x, c->top, (int)p.x, c->top + MAP - 1, faded(white, .25));
    boat_ui_canvas_stroke_rect_i(c->canvas, (int)p.x - 4, (int)p.y - 4, 9, 9, white);
}

static void draw_crafts(const Chart *c, const WakeFilm *film, double drawn)
{
    static const BoatColor hulls[]
        = { { 255, 246, 214, 255 }, { 255, 196, 84, 255 }, { 240, 116, 92, 255 } };
    const WakeShot *shot = film->shot;
    for (int n = 0; n < shot->craft_count; ++n) {
        const Spot *track = shot->tracks[n];
        for (int k = 0; k < TRACK * fmin(drawn, 1); ++k) {
            const BoatVec2 p = on_chart(c, track[k]);
            dot(c, p.x, p.y, 1, 1, faded(white, .45));
        }
        // Out and home again, each a little after the last, with a wake behind.
        const double lap = fmod(film->clock * .16 + n * .21, 1);
        const double head = drawn < 1 ? drawn : lap;
        for (int behind = 6; behind >= 0; --behind) {
            const double at = (head - behind * .008) * (TRACK - 1);
            if (at < 0)
                continue;
            const int k = at >= TRACK - 1 ? TRACK - 2 : (int)at;
            const float part = (float)fmin(at - k, 1);
            const BoatVec2 p = on_chart(c,
                (Spot) { track[k].x + (track[k + 1].x - track[k].x) * part,
                    track[k].y + (track[k + 1].y - track[k].y) * part });
            if (behind)
                dot(c, p.x, p.y, behind < 3 ? 2 : 1, 1, faded(white, .9 - behind * .12));
            else {
                dot(c, p.x, p.y, 5, 4, black);
                dot(c, p.x, p.y, 3, 2, hulls[n % 3]);
            }
        }
    }
}

// Looking for land.
static void draw_sweep(const Chart *c, double clock)
{
    const BoatVec2 middle = { (float)c->left + MAP / 2.f, (float)c->top + MAP / 2.f };
    for (int ring = 1; ring <= 3; ++ring)
        boat_ui_canvas_stroke_circle(c->canvas, middle, (float)ring * MAP / 6,
            faded((BoatColor) { 150, 224, 214, 255 }, .3));
    for (int n = 0; n < 14; ++n) {
        const double angle = clock * 2.6 - n * .045;
        const BoatVec2 end = { middle.x + (float)cos(angle) * MAP / 2.05f,
            middle.y + (float)sin(angle) * MAP / 2.05f };
        boat_ui_canvas_draw_line(
            c->canvas, middle, end, 1, faded((BoatColor) { 178, 255, 226, 255 }, .8 - n * .055));
    }
}

static void draw_glass(const Chart *c, double clock)
{
    const float x = (float)(c->left + MAP * (.5 + .3 * sin(clock * 1.3)));
    const float y = (float)(c->top + MAP * (.45 + .25 * sin(clock * 2.1 + 1)));
    const BoatVec2 middle = { x, y };
    boat_ui_canvas_fill_circle(c->canvas, middle, 15, faded(white, .14));
    for (int n = 0; n < 2; ++n)
        boat_ui_canvas_stroke_circle(c->canvas, middle, (float)(15 + n), n ? black : white);
    for (int n = -1; n < 2; ++n)
        boat_ui_canvas_draw_line(c->canvas, (BoatVec2) { x + 11 + (float)n, y + 11 },
            (BoatVec2) { x + 22 + (float)n, y + 22 }, 1, n ? black : yellow);
}

// --- text ------------------------------------------------------------------------------------

static const BoatUiFont *font_of(const BoatUiCanvas *canvas, bool small)
{
    const BoatUiFont *font = !canvas->fonts ? NULL
        : small                             ? &canvas->fonts->compact
                                            : &canvas->fonts->ui;
    return boat_ui_font_valid(font) ? font : NULL;
}

static int width_of(const BoatUiCanvas *canvas, bool small, const char *text, int scale)
{
    const BoatUiFont *font = font_of(canvas, small);
    return font ? boat_ui_font_measure(font, text, scale, 0).width
                : boat_ui_canvas_text_width(canvas, text, 8 * scale);
}

static void write(
    BoatUiCanvas *canvas, bool small, const char *text, int x, int y, int scale, BoatColor colour)
{
    const BoatUiFont *font = font_of(canvas, small);
    if (font)
        boat_ui_font_draw(canvas, font, text, x, y - font->cap_top * scale, scale, 0, colour);
    else
        boat_ui_canvas_text(canvas, text, x, y, 8 * scale, colour);
}

// With an outline, for reading it on the chart.
static void write_bold(
    BoatUiCanvas *canvas, bool small, const char *text, int x, int y, int scale, BoatColor colour)
{
    for (int n = 0; n < 9; ++n)
        if (n != 4)
            write(canvas, small, text, x + (n % 3 - 1) * scale, y + (n / 3 - 1) * scale, scale,
                black);
    write(canvas, small, text, x, y, scale, colour);
}

static void draw_stamp(const Chart *c, const char *text, double age, BoatColor colour)
{
    if (age < 0)
        return;
    const int scale = age < .06 ? 4 : age < .12 ? 3 : 2; // It comes down on the paper.
    const int width = width_of(c->canvas, false, text, scale), height = 7 * scale;
    const int x = c->left + (MAP - width) / 2, y = c->top + (MAP - height) / 2;
    boat_ui_canvas_fill_rect_i(c->canvas, x - 7, y - 6, width + 13, height + 12, white);
    boat_ui_canvas_fill_rect_i(c->canvas, x - 5, y - 4, width + 9, height + 8, colour);
    write(c->canvas, false, text, x, y, scale, white);
}

static void draw_names(const Chart *c, const WakeFilm *film, double age)
{
    const WakeShot *shot = film->shot;
    BoatRect used[3];
    int count = 0;
    for (int n = 0; n < shot->site_count && count < 3; ++n) {
        const Site *site = &shot->sites[n];
        if (site->role != COAST_VILLAGE)
            continue;
        const BoatVec2 p = on_chart(c, site->at);
        const int width = width_of(c->canvas, true, site->name, 1);
        int x = (int)p.x - width / 2;
        const int y = (int)p.y - 12;
        x = x < c->left + 2 ? c->left + 2 : x;
        x = x + width > c->left + MAP - 2 ? c->left + MAP - 2 - width : x;
        const BoatRect box = { (float)x, (float)y, (float)width, 8 };
        bool clear = y > c->top + 26; // Below the title.
        for (int k = 0; k < count; ++k)
            clear = clear
                && (box.x + box.width < used[k].x || used[k].x + used[k].width < box.x
                    || box.y + box.height < used[k].y || used[k].y + used[k].height < box.y);
        if (!clear || age < .4 + .25 * count)
            continue;
        used[count++] = box;
        write_bold(c->canvas, true, site->name, x, y, 1, white);
    }
}

static void draw_finale(const Chart *c, const WakeFilm *film)
{
    const double age = waited(film);
    int scale = 2, width = width_of(c->canvas, false, film->name, scale);
    if (width > MAP - 6)
        width = width_of(c->canvas, false, film->name, scale = 1);
    draw_names(c, film, age);
    const int fall = (int)(24 * (1 - ease(age / .35)));
    write_bold(c->canvas, false, film->name, c->left + (MAP - width) / 2, c->top + 8 - fall, scale,
        yellow);
}

static void draw_chart(WakeFilm *film, BoatUiCanvas *canvas, int left, int top)
{
    const WakeShot *shot = film->shot;
    const View v = look(film);
    const double age = film->age;
    const bool waiting = waited(film) >= 0;
    paint(film, &v);
    boat_ui_canvas_fill_rect_i(canvas, left - 3, top - 3, MAP + 6, MAP + 6, white);
    boat_ui_canvas_fill_rect_i(canvas, left - 2, top - 2, MAP + 4, MAP + 4, black);
    boat_ui_canvas_begin_scissor(canvas, (BoatRect) { (float)left, (float)top, MAP, MAP });
    const Chart c = { canvas, left + v.shake, top, v.span };
    draw_pixels(film, canvas, left + v.shake, top);
    if (!shot || (shot->fault && waiting && !film->finished))
        draw_sweep(&c, film->clock);
    else if (shot->survey)
        draw_survey(&c, film);
    else if (shot->step >= MAKE_SETTLE && v.level <= 0) {
        const bool building = shot->step == MAKE_SETTLE && !shot->fault;
        for (int n = 0; n < shot->site_count; ++n)
            draw_site(&c, &shot->sites[n],
                building ? fmin((age - 1.2 * n / shot->site_count) / .25, 1) : 1);
        if (shot->craft_count)
            draw_crafts(&c, film, shot->step == MAKE_TRAFFIC ? age / 2 : 2);
    }
    if (shot && shot->fault)
        draw_stamp(&c, stamps[(film->seed + (unsigned)shot->number) % 4], age - .5, red);
    else if (shot && waited(film) >= 0 && !ended(film) && shot->step == MAKE_FINISH)
        draw_glass(&c, film->clock);
    else if (shot && shot->step == MAKE_INSPECT && !waiting) {
        if (age < .5)
            draw_glass(&c, film->clock);
        draw_stamp(&c, "SEAWORTHY", age - .5, (BoatColor) { 44, 128, 92, 255 });
    } else if (shot && ended(film) && film->made)
        draw_finale(&c, film);
    boat_ui_canvas_end_scissor(canvas);
}

// --- beside and below it -----------------------------------------------------------------------

static void draw_mark(BoatUiCanvas *canvas, int x, int y, int state, double clock)
{
    const BoatUiThemePalette p = boat_ui_theme_palette();
    if (state > 0) { // Done.
        boat_ui_canvas_draw_line_i(canvas, x, y + 3, x + 2, y + 5, p.edge);
        boat_ui_canvas_draw_line_i(canvas, x + 2, y + 5, x + 6, y + 1, p.edge);
    } else if (!state) { // A propeller.
        const float angle = (float)(clock * 9), reach = 3.5f;
        const BoatVec2 m = { (float)x + 3.5f, (float)y + 3.5f };
        for (int n = 0; n < 3; ++n) {
            const float a = angle + (float)n * 2.0943951f;
            boat_ui_canvas_draw_line(canvas, m,
                (BoatVec2) { m.x + cosf(a) * reach, m.y + sinf(a) * reach }, 1.5f, p.text);
        }
    } else
        boat_ui_canvas_fill_rect_i(canvas, x + 2, y + 3, 2, 2, faded(p.border, .8));
}

static void draw_list(const WakeFilm *film, BoatUiCanvas *canvas, int x, int y, int width)
{
    static const char *const names[MAKE_STEPS]
        = { "COAST", "HILLS", "VILLAGES", "BOATS", "PEAKS", "SEA TRIAL" };
    const BoatUiThemePalette p = boat_ui_theme_palette();
    const WakeShot *shot = film->shot;
    char text[48];
    write(canvas, false, film->name, x, y, 1, p.edge);
    snprintf(text, sizeof(text), "SEED %u", (unsigned)film->seed);
    write(canvas, true, text, x, y + 11, 1, p.hint);
    const bool over = ended(film) && film->made;
    const int now = over           ? MAKE_STEPS
        : waited(film) < 0 && shot ? (int)shot->step
                                   : (int)working(shot);
    for (int n = 0; n < MAKE_STEPS; ++n) {
        const int row = y + 25 + n * 12;
        draw_mark(canvas, x, row, now > n ? 1 : now == n ? 0 : -1, film->clock);
        write(canvas, false, names[n], x + 12, row, 1, now >= n ? p.text : faded(p.text, .45));
        const char *fact = film->facts[n];
        if (n == MAKE_COAST && now == n && shot) {
            snprintf(
                text, sizeof(text), "TRY %d", shot->number + (shot->fault && waited(film) >= 0));
            fact = text;
        }
        write(canvas, true, fact, x + width - width_of(canvas, true, fact, 1), row, 1, p.hint);
    }
    for (int n = 0; n < LOG; ++n)
        write(canvas, true, film->log[n], x, y + 101 + n * 9, 1,
            faded(p.accent, n + 1 == LOG ? 1 : .35 + .25 * n));
}

// The bar is the sea, and the boat is how far it is.
static void draw_bar(const WakeFilm *film, BoatUiCanvas *canvas, int x, int y, int width)
{
    const BoatUiThemePalette p = boat_ui_theme_palette();
    const int height = 9, reach = width - 14;
    const int bow = (int)(film->bar * reach);
    const double clock = film->clock;
    boat_ui_canvas_fill_rect_i(canvas, x - 1, y - 1, width + 2, height + 2, p.border);
    boat_ui_canvas_fill_rect_i(canvas, x, y, width, height, tone(18, 48, 72, 1));
    for (int n = 0; n < width; ++n) {
        const bool sailed = n < bow + 3;
        const int crest
            = (int)lround(1.2 * sin(n * .21 - clock * 3) + .6 * sin(n * .09 + clock * 2));
        boat_ui_canvas_fill_rect_i(canvas, x + n, y + 3 + crest, 1, height - 3 - crest,
            sailed ? tone(70, 158, 180, 1) : tone(34, 82, 112, 1));
        if (sailed && (n * 7 + (int)(clock * 8)) % 11 < 4) // Its wake.
            boat_ui_canvas_fill_rect_i(canvas, x + n, y + 3 + crest, 1, 1, white);
    }
    // The buoy at the end.
    const int nod = (int)lround(sin(clock * 2.4));
    boat_ui_canvas_fill_rect_i(canvas, x + width - 4, y - 4 + nod, 1, 6, white);
    boat_ui_canvas_fill_rect_i(canvas, x + width - 3, y - 4 + nod, 3, 2, red);
    boat_ui_canvas_fill_rect_i(canvas, x + width - 6, y + 2 + nod, 5, 3, yellow);
    const int bob = (int)lround(sin(clock * 5)), bx = x + bow, by = y - 1 + bob;
    boat_ui_canvas_fill_rect_i(canvas, bx + 3, by - 5, 4, 4, white);
    boat_ui_canvas_fill_rect_i(canvas, bx + 5, by - 4, 2, 2, tone(54, 96, 130, 1));
    boat_ui_canvas_fill_rect_i(canvas, bx, by - 1, 12, 2, red);
    boat_ui_canvas_fill_rect_i(canvas, bx + 1, by + 1, 10, 2, white);
    boat_ui_canvas_fill_rect_i(canvas, bx + 2, by + 3, 8, 1, black);
    for (int n = 0; n < 3 && film->bar < 1; ++n) { // Puffs.
        const double rise = fmod(clock * .9 + n / 3., 1);
        boat_ui_canvas_fill_rect_i(canvas, bx + 3 - (int)(rise * 9), by - 6 - (int)(rise * 6), 2, 2,
            faded(white, .7 * (1 - rise)));
    }
}

static void draw_line(
    const WakeFilm *film, BoatUiCanvas *canvas, int x, int y, int width, bool small)
{
    const BoatUiThemePalette p = boat_ui_theme_palette();
    char text[64];
    const size_t typed = (size_t)((film->clock - film->line_since) * 60);
    const int dots = (int)(film->clock * 3) % 4;
    snprintf(text, sizeof(text), "%.*s", (int)(typed < 50 ? typed : 50), wake_film_line(film));
    if (typed > strlen(wake_film_line(film)) && !ended(film))
        snprintf(text + strlen(text), sizeof(text) - strlen(text), "%.*s", dots, "...");
    write(canvas, small, text, x, y, 1, p.text);
    snprintf(text, sizeof(text), "%d%%", (int)floor(film->bar * 100 + .001));
    write(canvas, small, text, x + width - width_of(canvas, small, text, 1), y, 1, p.edge);
}

void wake_film_draw(WakeFilm *film, BoatUiCanvas *canvas, int width, int height, const char *help)
{
    const BoatUiThemePalette p = boat_ui_theme_palette();
    BoatColor cover = p.shadow;
    cover.a = 238;
    boat_ui_canvas_fill_rect_i(canvas, 0, 0, width, height, cover);
    const bool tall = width < height;
    const int block = tall ? MAP : MAP + 14 + 146;
    const int left = (width - block) / 2, rest = tall ? 316 : 190;
    const int top = (height - rest) / 2 + 6;
    draw_chart(film, canvas, left, top);
    if (tall)
        draw_list(film, canvas, left, top + MAP + 10, MAP);
    else
        draw_list(film, canvas, left + MAP + 14, top + 1, 146);
    const int below = top + MAP + (tall ? 144 : 9);
    draw_line(film, canvas, left, below, block, tall);
    draw_bar(film, canvas, left, below + 18, block);
    if (help)
        write(canvas, true, help, (width - width_of(canvas, true, help, 1)) / 2,
            tall ? height - 14 : below + 33, 1, p.hint);
}
