#include "worldgen/settle_parts.h"

#include "core/boat_route_math.h"

#include <math.h>
#include <stdlib.h>

enum {
    HOUSES_START = SETTLE_HOUSES,
    HOUSES_FIRST = 48, // In the first village other than the start's,
    HOUSES = 40, // and in those after it.
    HOUSES_LEAST = 24,
    APRON = 130 // Near the ends of a route only the hull itself must clear.
};

#define SHORE_CLEAR 12.0 // Of a route,
#define SLACK 6.0 // less the staircase of its 16 m cells.
#define ROUTE_STEP 4.0

SettleFrame settle_frame(AtlasPoint origin, double angle)
{
    return (SettleFrame) { origin, angle, boat_route_cos(angle), boat_route_sin(angle) };
}

AtlasPoint settle_at(const SettleFrame *f, double x, double z)
{
    return (AtlasPoint) { f->origin.x + f->c * x - f->s * z, f->origin.z + f->s * x + f->c * z };
}

SiteRect settle_rect(AtlasPoint centre, double width, double depth, double angle)
{
    return (SiteRect) { centre.x, centre.z, width / 2, depth / 2, boat_route_cos(angle),
        boat_route_sin(angle) };
}

double settle_distance(AtlasPoint a, AtlasPoint b)
{
    double dx = b.x - a.x, dz = b.z - a.z;
    return sqrt(dx * dx + dz * dz);
}

SettleMark settle_mark(Settler *s)
{
    const Settlement *plan = settle_plan(s);
    return (SettleMark) { s->obstacle_count, s->berths, plan->dock_count, plan->berth_count };
}

void settle_return(Settler *s, SettleMark mark)
{
    s->obstacle_count = mark.obstacles;
    s->berths = mark.berths;
    settle_plan(s)->dock_count = mark.docks;
    settle_plan(s)->berth_count = mark.moored;
}

void settle_block_out(Settler *s, SiteRect rect, SiteKind kind)
{
    s->obstacles[s->obstacle_count++]
        = (SiteObstacle) { rect, (int32_t)kind, kind == SITE_DOCK ? s->world->count : -1 };
}

bool settle_clear(const Settler *s, SiteRect rect, double margin)
{
    return site_free(s->obstacles, s->obstacle_count, rect, margin, s->world->count);
}

// Compare the hulls along A-B, both ends included, with one dock.
static void squeeze(const SettleLine *dock, AtlasPoint a, AtlasPoint b, AtlasPoint first,
    AtlasPoint last, double hull, SettleBlock *worst)
{
    int steps = (int)fmax(1, settle_distance(a, b) / ROUTE_STEP);
    for (int k = 0; k <= steps; ++k) {
        AtlasPoint p = { a.x + (b.x - a.x) * k / steps, a.z + (b.z - a.z) * k / steps };
        double clear = atlas_segment_distance(dock->a, dock->b, p.x, p.z) - SETTLE_DOCK_HALF;
        bool end = settle_distance(p, first) < APRON || settle_distance(p, last) < APRON;
        double need = end ? hull : hull + SHORE_CLEAR - SLACK;
        if (clear < need && (!worst->blocked || clear - need < worst->clear_m - worst->need_m))
            *worst = (SettleBlock) { p, clear, need, hull, true, end };
    }
}

SettleBlock settle_blocked(const SettleBrief *brief, const SettleLine *docks, size_t count)
{
    SettleBlock worst = { 0 };
    for (size_t r = 0; r < brief->route_count; ++r) {
        const SettleRoute *route = &brief->routes[r];
        const AtlasPoint *points = brief->route_points + route->first;
        AtlasPoint first = points[0], last = points[route->count - 1];
        double reach = route->hull_m + SHORE_CLEAR + SETTLE_DOCK_HALF;
        for (int32_t k = 1; k < route->count; ++k) {
            AtlasPoint a = points[k - 1], b = points[k];
            for (size_t n = 0; n < count; ++n) {
                const SettleLine *d = &docks[n];
                if (fmin(a.x, b.x) - reach > fmax(d->a.x, d->b.x)
                    || fmax(a.x, b.x) + reach < fmin(d->a.x, d->b.x)
                    || fmin(a.z, b.z) - reach > fmax(d->a.z, d->b.z)
                    || fmax(a.z, b.z) + reach < fmin(d->a.z, d->b.z))
                    continue;
                squeeze(d, a, b, first, last, route->hull_m, &worst);
            }
        }
    }
    return worst;
}

bool settle_open(const Settler *s, SettleLine dock)
{
    return !s->world->count || s->world->plans[s->world->count].role != COAST_VILLAGE
        || !settle_blocked(s->brief, &dock, 1).blocked;
}

// Whether SITE keeps its distance from what is settled: GAP metres from places like it.
static bool apart(const Settler *s, const SettleSite *site, double gap)
{
    for (int32_t n = 0; n < s->world->count; ++n) {
        const Settlement *p = &s->world->plans[n];
        bool alike = p->role == site->role || site->role == COAST_BOATHOUSE;
        if (settle_distance(site->shore, p->centre) < (alike ? gap : 120))
            return false;
    }
    return true;
}

static int32_t count_role(const Settler *s, int32_t role)
{
    int32_t count = 0;
    for (int32_t n = 0; n < s->world->count; ++n)
        count += s->world->plans[n].role == role;
    return count;
}

static bool lay_out(Settler *s, const SettleSite *site)
{
    static const double around[COAST_ROLES] = { 250, 170, 170, 120 };
    bool start = !s->world->count;
    SiteShore *shore
        = site_shore_create(&s->brief->ground, site->shore.x, site->shore.z, around[site->role], 4);
    if (!shore) {
        s->failed = true;
        return false;
    }
    Settlement *plan = settle_plan(s);
    *plan = (Settlement) { .role = site->role, .rank = site->rank, .centre = site->shore };
    s->shore = shore;
    uint32_t stream = (uint32_t)(site->role * COAST_SITES + site->rank);
    WorldRandom random = world_random(s->brief->seed, stream);
    bool made = false, first = !count_role(s, COAST_VILLAGE);
    switch (site->role) {
    case COAST_VILLAGE:
        made = settle_village(s, site,
            start       ? HOUSES_START
                : first ? HOUSES_FIRST
                        : HOUSES,
            first, random);
        break;
    case COAST_MARINA:
        made = settle_marina(s, site, random);
        break;
    case COAST_FISHING:
        made = settle_fishing(s, site, random);
        break;
    default:
        made = settle_boathouses(s, site, random);
    }
    site_shore_destroy(shore);
    s->shore = NULL;
    settle_paint(plan, world_random(s->brief->seed, SETTLE_SITES + stream));
    return made;
}

static bool try_site(Settler *s, const SettleSite *site)
{
    size_t obstacles = s->obstacle_count;
    int32_t berths = s->berths;
    SettleDrop drop = { site->role, site->rank, SETTLE_NO_FIT, { 0 } };
    if (lay_out(s, site)) {
        const Settlement *plan = settle_plan(s);
        drop.block = settle_blocked(s->brief, plan->docks, (size_t)plan->dock_count);
        if (!drop.block.blocked
            && (site->role != COAST_VILLAGE || plan->house_count >= HOUSES_LEAST)) {
            ++s->world->count;
            return true;
        }
        drop.fault = drop.block.blocked ? SETTLE_BLOCKS_ROUTE : SETTLE_FEW_HOUSES;
    }
    s->obstacle_count = obstacles;
    s->berths = berths;
    s->world->drops[s->world->drop_count++] = drop;
    return false;
}

// Settle sites of ROLE until there are COUNT.
static void fill(Settler *s, bool *tried, int32_t role, int32_t count, double gap)
{
    const SettleBrief *brief = s->brief;
    for (int last = 0; last < 2; ++last) {
        for (size_t n = 0; n < brief->site_count; ++n) {
            const SettleSite *site = &brief->sites[n];
            if (count_role(s, role) >= count || s->failed)
                return;
            if (site->role != role || site->last != last || site->excluded || tried[n]
                || !apart(s, site, gap))
                continue;
            tried[n] = true;
            try_site(s, site);
        }
    }
}

// The village or marina whose water is the origin.
static const SettleSite *find_start(const SettleBrief *brief)
{
    for (int32_t role = COAST_VILLAGE; role <= COAST_MARINA; ++role)
        for (size_t n = 0; n < brief->site_count; ++n)
            if (brief->sites[n].role == role
                && settle_distance(brief->sites[n].approach, (AtlasPoint) { 0 }) < 1)
                return &brief->sites[n];
    return NULL;
}

static bool usable(const SettleBrief *b)
{
    int32_t wanted = 1; // The start's harbour may exceed its quota.
    bool seen[COAST_ROLES][COAST_SITES] = { 0 };
    if (!b || b->ground.side < 2 || !b->ground.height || !b->ground.ground || !(b->ground.cell > 0)
        || b->site_count > SETTLE_SITES || (b->site_count && !b->sites)
        || (b->route_count && (!b->routes || !b->route_points)))
        return false;
    for (int r = 0; r < COAST_ROLES; ++r) {
        if (b->quota[r] < 0 || b->quota[r] > SETTLE_PLANS)
            return false;
        wanted += b->quota[r];
    }
    for (size_t n = 0; n < b->site_count; ++n) {
        const SettleSite *s = &b->sites[n];
        if (s->role < 0 || s->role >= COAST_ROLES || s->rank < 0 || s->rank >= COAST_SITES
            || seen[s->role][s->rank])
            return false;
        seen[s->role][s->rank] = true;
    }
    for (size_t n = 0; n < b->route_count; ++n)
        if (b->routes[n].count < 1 || b->routes[n].first < 0)
            return false;
    return wanted <= SETTLE_PLANS;
}

static SettleStatus settle(Settler *s)
{
    const SettleBrief *brief = s->brief;
    const SettleSite *start = find_start(brief);
    if (!start)
        return SETTLE_NO_START;
    // The start's run and the water before every site stay free, and so do their shores.
    static const SiteRect run = { 0, -122, 38, 135, 1, 0 };
    s->reserved[s->reserved_count++] = run;
    for (size_t n = 0; n < brief->site_count; ++n)
        s->reserved[s->reserved_count++] = settle_rect(brief->sites[n].approach, 52, 52, 0);
    settle_block_out(s, settle_rect((AtlasPoint) { 0, 0 }, 60, 60, 0), SITE_OTHER);
    settle_block_out(s, settle_rect((AtlasPoint) { 0, -60 }, 40, 160, 0), SITE_OTHER);

    // The start is settled whatever its docks close.
    if (!lay_out(s, start))
        return s->failed ? SETTLE_NO_MEMORY : SETTLE_NO_START;
    s->world->start
        = settle_blocked(brief, s->world->plans[0].docks, (size_t)s->world->plans[0].dock_count);
    s->world->count = 1;

    // One of each and some scattered boathouses before the rest, so that none takes all the coast.
    static const struct {
        CoastRole role;
        int32_t most;
        double gap;
    } passes[] = { { COAST_MARINA, 1, 400 }, { COAST_FISHING, 1, 500 }, { COAST_BOATHOUSE, 5, 600 },
        { COAST_VILLAGE, SETTLE_PLANS, 500 }, { COAST_MARINA, SETTLE_PLANS, 400 },
        { COAST_FISHING, SETTLE_PLANS, 500 }, { COAST_BOATHOUSE, SETTLE_PLANS, 250 } };
    bool tried[SETTLE_SITES] = { 0 };
    tried[start - brief->sites] = true;
    for (size_t n = 0; n < sizeof(passes) / sizeof(passes[0]); ++n) {
        int32_t quota = brief->quota[passes[n].role];
        fill(s, tried, passes[n].role, quota < passes[n].most ? quota : passes[n].most,
            passes[n].gap);
    }
    return s->failed ? SETTLE_NO_MEMORY : SETTLE_DONE;
}

// Names go by role and order, so a site that is given up passes its name on.
static void name_plans(SettleWorld *world)
{
    static const char *const names[COAST_ROLES][20] = {
        { "SALTVIKA", "HAVNHOLMEN", "KIRKEVIK", "NORDVÅG", "GRYTHOLMEN", "SKJÆRVIK" },
        { "GJESTEHAVN", "BÅTVIK", "SEILHAVN", "LUNVIK", "ROSHAVN", "KALVHAVN" },
        { "FISKEVÆR", "SILDVIK", "LANGHAVN" },
        { "BADEHUS", "NOTHUS", "STRANDHUS", "BOTVIK", "KLINTHUS", "SJØBOD", "NAUST", "VIKA",
            "HOLMEN", "BRYGGA", "SKAGET", "LILLEVIK", "STORVIK", "ROSVIK", "ALHOLMEN", "KALVSUND",
            "SNEKKEVIK", "HAVNVIK", "BERGSHAVN", "BÅTHUS" },
    };
    static const int counts[COAST_ROLES] = { 6, 6, 3, 20 };
    int made[COAST_ROLES] = { 0 };
    for (int32_t n = 0; n < world->count; ++n) {
        Settlement *plan = &world->plans[n];
        const char *name = names[plan->role][made[plan->role]++ % counts[plan->role]];
        for (int i = 0; i < SETTLE_NAME - 1 && name[i]; ++i)
            plan->name[i] = name[i];
    }
}

SiteRect settle_dock_rect(SettleLine d)
{
    return settle_rect((AtlasPoint) { (d.a.x + d.b.x) / 2, (d.a.z + d.b.z) / 2 },
        settle_distance(d.a, d.b), 2 * SETTLE_DOCK_HALF, atan2(d.b.z - d.a.z, d.b.x - d.a.x));
}

SiteRect settle_hull_rect(const SettleBerth *b, bool roomy)
{
    AtlasPoint size = settle_boat_size((SettleBoat)b->boat);
    return settle_rect(b->at, size.x + (roomy ? 0.6 : 0), size.z + (roomy ? 0.5 : 0),
        atan2(-boat_route_cos(b->heading), boat_route_sin(b->heading)));
}

size_t settle_footprints(const Settlement *plan, SiteRect *out)
{
    size_t count = 0;
    for (int32_t n = 0; n < plan->house_count; ++n)
        out[count++] = plan->houses[n].rect;
    for (int32_t n = 0; n < plan->shed_count; ++n)
        out[count++] = plan->sheds[n].rect;
    if (plan->platform_count)
        out[count++] = plan->platform.rect;
    for (int32_t n = 0; n < plan->prop_count; ++n)
        if (!plan->props[n].crates)
            out[count++] = settle_rect(
                plan->props[n].at, SETTLE_YARD_X, SETTLE_YARD_Z, plan->props[n].angle);
    for (int32_t n = 0; n < plan->dock_count; ++n)
        out[count++] = settle_dock_rect(plan->docks[n]);
    for (int32_t n = 0; n < plan->berth_count; ++n)
        out[count++] = settle_hull_rect(&plan->berths[n], true);
    return count;
}

SettleStatus settle_world(const SettleBrief *brief, SettleWorld **world)
{
    *world = NULL;
    if (!usable(brief))
        return SETTLE_BAD_INPUT;
    Settler *s = calloc(1, sizeof(*s));
    SettleStatus status = SETTLE_NO_MEMORY;
    if (s) {
        // The widest search is that of a village's rows.
        SiteFrontQuery widest = { .length = 50, .radius = 150, .step = 4 };
        s->brief = brief;
        s->front_room = site_front_limit(&widest);
        s->fronts = malloc(s->front_room * sizeof(*s->fronts));
        s->parcels = malloc(SETTLE_PARCELS * sizeof(*s->parcels));
        s->world = calloc(1, sizeof(*s->world));
        if (s->fronts && s->parcels && s->world)
            status = settle(s);
        if (status == SETTLE_DONE) {
            name_plans(s->world);
            *world = s->world;
        } else {
            free(s->world);
        }
        free(s->fronts);
        free(s->parcels);
    }
    free(s);
    return status;
}

void settle_free(SettleWorld *world) { free(world); }
