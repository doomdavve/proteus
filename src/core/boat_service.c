#include "core/boat_service.h"

#include "core/boat_clock.h"

#include <limits.h>
#include <math.h>

static bool piece_ticks(const BoatRoutePathPiece *p, uint64_t *ticks)
{
    if (p->kind == BOAT_ROUTE_PATH_LINE)
        *ticks = p->shape.line.duration_ticks;
    else if (p->kind == BOAT_ROUTE_PATH_ARC)
        *ticks = p->shape.arc.duration_ticks;
    else
        return false;
    return true;
}

// The dwell interval of PIECE on a valid path.
static bool dock_interval(
    const BoatRoutePath *path, unsigned piece, uint64_t *begin, uint64_t *end)
{
    if (piece >= path->count || !path->pieces[piece].dwell_ticks)
        return false;
    uint64_t at = 0;
    for (unsigned i = 0; i <= piece; ++i) {
        uint64_t ticks;
        if (!piece_ticks(&path->pieces[i], &ticks))
            return false;
        at += ticks;
        if (i == piece) {
            *begin = at;
            *end = at + path->pieces[i].dwell_ticks;
            return true;
        }
        at += path->pieces[i].dwell_ticks;
    }
    return false;
}

bool boat_service_dock_interval(
    const BoatRoutePath *path, unsigned piece, uint64_t *begin, uint64_t *end)
{
    uint64_t total;
    return path && begin && end && boat_route_path_validate(path, &total)
        && dock_interval(path, piece, begin, end);
}

unsigned boat_service_stop_count(const BoatServiceDefinition *s)
{
    return s && s->kind == BOAT_SERVICE_VISITOR ? 1 + s->later_count : 1;
}

unsigned boat_service_stop_piece(const BoatServiceDefinition *s, unsigned stop)
{
    if (!s || stop >= boat_service_stop_count(s))
        return UINT_MAX;
    return stop ? s->later_docks[stop - 1] : s->dock_piece;
}

// Later stops are well formed: visitors only, at most MAX_STOPS in all, strictly increasing pieces.
static bool stops_shaped(const BoatServiceDefinition *s)
{
    if (!s->later_count)
        return true;
    if (s->kind != BOAT_SERVICE_VISITOR || s->later_count > BOAT_SERVICE_MAX_STOPS - 1)
        return false;
    unsigned previous = s->dock_piece;
    for (unsigned i = 0; i < s->later_count; ++i) {
        if (s->later_docks[i] <= previous)
            return false;
        previous = s->later_docks[i];
    }
    return true;
}

static bool usable(const BoatServiceDefinition *s, const BoatRoutePath *path, uint64_t *total)
{
    if (!s || !path || s->kind >= BOAT_SERVICE_KINDS || !stops_shaped(s) || path->loop
        || !boat_route_path_validate(path, total) || *total > UINT64_MAX - s->start_tick)
        return false;
    if (s->runs <= 1)
        return true;
    // Runs never overlap one another, and the last run's end must fit.
    return s->runs <= BOAT_SERVICE_MAX_RUNS && s->repeat_ticks >= *total
        && s->repeat_ticks <= (UINT64_MAX - s->start_tick - *total) / (s->runs - 1);
}

uint64_t boat_service_run_start(const BoatServiceDefinition *s, uint64_t tick)
{
    if (!s || tick < s->start_tick || s->runs <= 1 || !s->repeat_ticks)
        return s ? s->start_tick : 0;
    uint64_t run = (tick - s->start_tick) / s->repeat_ticks;
    if (run > s->runs - 1)
        run = s->runs - 1;
    return s->start_tick + run * s->repeat_ticks;
}

// TOTAL_TICKS is the path's, from the one validation this makes.
static bool state_at(const BoatServiceDefinition *service, const BoatRoutePath *path,
    uint64_t tick, BoatServiceState *state, uint64_t *total_ticks)
{
    uint64_t total, begin[BOAT_SERVICE_MAX_STOPS], end[BOAT_SERVICE_MAX_STOPS];
    if (!state || !usable(service, path, &total))
        return false;
    bool visitor = service->kind == BOAT_SERVICE_VISITOR;
    unsigned stops = visitor ? boat_service_stop_count(service) : 0;
    for (unsigned k = 0; k < stops; ++k)
        if (!dock_interval(path, boat_service_stop_piece(service, k), &begin[k], &end[k]))
            return false;
    BoatServiceState out = { 0 };
    uint64_t run = boat_service_run_start(service, tick);
    if (tick < run) {
        out.owner = visitor ? BOAT_OWNER_ABSENT : BOAT_OWNER_MOORED;
    } else if (tick - run >= total) {
        out.owner = visitor ? BOAT_OWNER_ABSENT : BOAT_OWNER_MOORED;
        out.path_tick = total;
    } else {
        out.path_tick = tick - run;
        out.owner = BOAT_OWNER_TRAVELLING;
        for (unsigned k = 0; k < stops; ++k)
            if (out.path_tick >= begin[k] && out.path_tick < end[k]) {
                out.owner = BOAT_OWNER_MOORED;
                out.stop = k;
            }
    }
    *state = out;
    *total_ticks = total;
    return true;
}

bool boat_service_state(const BoatServiceDefinition *service, const BoatRoutePath *path,
    uint64_t tick, BoatServiceState *state)
{
    uint64_t total;
    return state_at(service, path, tick, state, &total);
}

bool boat_service_motion(const BoatServiceDefinition *service, const BoatRoutePath *path,
    uint64_t tick, BoatServiceState *state, BoatRoutePose *pose, double *yaw_rate)
{
    uint64_t total;
    BoatServiceState at;
    if (!state || !pose || !state_at(service, path, tick, &at, &total)
        || at.owner == BOAT_OWNER_ABSENT
        || !boat_route_path_evaluate_valid(path, total, at.path_tick, pose, yaw_rate))
        return false;
    *state = at;
    return true;
}

bool boat_service_pose(const BoatServiceDefinition *service, const BoatRoutePath *path,
    uint64_t tick, BoatRoutePose *pose, double *yaw_rate)
{
    BoatServiceState state;
    // Before its window a resident rests at the path start (tick 0); after it, at the end.
    return boat_service_motion(service, path, tick, &state, pose, yaw_rate);
}

static bool near_pose(const BoatRoutePose *p, BoatServiceBerthPose b)
{
    return hypot(p->x - b.x, p->z - b.z) <= BOAT_SERVICE_POSE_TOLERANCE
        && fabs(remainder(p->heading - b.heading, BOAT_TWO_PI)) <= BOAT_SERVICE_POSE_TOLERANCE;
}

BoatServiceFault boat_service_validate_stop(const BoatServiceDefinition *service,
    const BoatRoutePath *path, unsigned stop, BoatServiceBerthPose berth, BoatRoutePose *got)
{
    uint64_t total;
    if (!usable(service, path, &total))
        return BOAT_SERVICE_FAULT_PATH;
    if (service->kind != BOAT_SERVICE_VISITOR || stop >= boat_service_stop_count(service))
        return BOAT_SERVICE_FAULT_STOPS;
    uint64_t begin, end;
    if (!boat_service_dock_interval(path, boat_service_stop_piece(service, stop), &begin, &end))
        return BOAT_SERVICE_FAULT_DWELL;
    BoatRoutePose pose = { 0 };
    if (boat_route_path_evaluate(path, begin, &pose, NULL) && near_pose(&pose, berth))
        return BOAT_SERVICE_OK;
    if (got)
        *got = pose;
    return BOAT_SERVICE_FAULT_DOCK;
}

BoatServiceFault boat_service_validate(const BoatServiceDefinition *service,
    const BoatRoutePath *path, BoatServiceBerthPose berth, BoatRoutePose *got)
{
    uint64_t total;
    if (service && !stops_shaped(service))
        return BOAT_SERVICE_FAULT_STOPS;
    if (!usable(service, path, &total))
        return BOAT_SERVICE_FAULT_PATH;
    if (service->kind == BOAT_SERVICE_VISITOR)
        return boat_service_validate_stop(service, path, 0, berth, got);
    BoatRoutePose pose = { 0 };
    BoatServiceFault fault = BOAT_SERVICE_OK;
    if (!boat_route_path_evaluate(path, 0, &pose, NULL) || !near_pose(&pose, berth))
        fault = BOAT_SERVICE_FAULT_START;
    else if (!boat_route_path_evaluate(path, total, &pose, NULL) || !near_pose(&pose, berth))
        fault = BOAT_SERVICE_FAULT_END;
    if (fault && got)
        *got = pose;
    return fault;
}

bool boat_service_reservation(
    const BoatServiceDefinition *service, const BoatRoutePath *path, uint64_t *begin, uint64_t *end)
{
    uint64_t total;
    if (!begin || !end || !usable(service, path, &total))
        return false;
    if (service->kind == BOAT_SERVICE_RESIDENT) {
        *begin = 0;
        *end = UINT64_MAX;
    } else {
        *begin = service->start_tick;
        *end = service->start_tick
            + (service->runs > 1 ? (service->runs - 1) * service->repeat_ticks : 0) + total;
    }
    return true;
}

bool boat_service_intervals_overlap(uint64_t a0, uint64_t a1, uint64_t b0, uint64_t b1)
{
    return a0 < b1 && b0 < a1;
}

bool boat_service_reservations_overlap(const BoatServiceDefinition *a, const BoatRoutePath *pa,
    const BoatServiceDefinition *b, const BoatRoutePath *pb)
{
    uint64_t ta, tb;
    if (!usable(a, pa, &ta) || !usable(b, pb, &tb))
        return false;
    if (a->kind == BOAT_SERVICE_RESIDENT || b->kind == BOAT_SERVICE_RESIDENT)
        return true;
    for (uint64_t i = 0; i < (a->runs > 1 ? a->runs : 1); ++i) {
        uint64_t a0 = a->start_tick + i * a->repeat_ticks;
        for (uint64_t j = 0; j < (b->runs > 1 ? b->runs : 1); ++j) {
            uint64_t b0 = b->start_tick + j * b->repeat_ticks;
            if (boat_service_intervals_overlap(a0, a0 + ta, b0, b0 + tb))
                return true;
        }
    }
    return false;
}
