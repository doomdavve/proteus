#include "scenery/boat_world_write.h"

#include "core/boat_clock.h"
#include "core/boat_scene_definition.h"
#include "scenery/boat_deflate.h"
#include "scenery/boat_sha256.h"
#include "scenery/boat_world_check.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

// The format, as in boat_world_pack.c. Everything is little-endian.
enum {
    HEADER = 96,
    ENTRY = 32,
    HASH_AT = 64,
    ALIGN = 8,
    SCENERY_MAGIC = 0x4E435350,
    RECIPE = 7, // Tells the game that a world of this size has open sea around it.
    LIFE_FLAGS = 31, // Berths, traffic, fishing boats, services and gulls.
    DEFLATE_LEVEL = 2,
    SECTIONS = 20,
    DECK_ROOM = BOAT_WORLD_DECK_TRIANGLES
};
static const uint8_t none[4] = { 0 };

typedef struct {
    char tag[5];
    size_t at, size;
    uint32_t stride;
} Section;

typedef struct {
    unsigned char *bytes;
    size_t size, room;
    bool failed;
    Section sections[SECTIONS];
    int count;
} Writer;

static void put(Writer *w, const void *bytes, size_t size)
{
    if (w->size + size > w->room && !w->failed) {
        size_t room = 2 * (w->size + size) + 4096;
        unsigned char *grown = realloc(w->bytes, room);
        w->failed = !grown;
        if (grown) {
            w->bytes = grown;
            w->room = room;
        }
    }
    if (w->failed || !size)
        return;
    memcpy(w->bytes + w->size, bytes, size);
    w->size += size;
}

static void put_u8(Writer *w, unsigned v) { put(w, &(uint8_t) { (uint8_t)v }, 1); }

static void put_u32(Writer *w, uint32_t v)
{
    put(w, (uint8_t[]) { v & 255, v >> 8 & 255, v >> 16 & 255, v >> 24 }, 4);
}

static void put_u64(Writer *w, uint64_t v)
{
    put_u32(w, (uint32_t)v);
    put_u32(w, (uint32_t)(v >> 32));
}

static void put_float(Writer *w, double v)
{
    float f = (float)v;
    uint32_t bits;
    memcpy(&bits, &f, sizeof(bits));
    put_u32(w, bits);
}

static void put_double(Writer *w, double v)
{
    uint64_t bits;
    memcpy(&bits, &v, sizeof(bits));
    put_u64(w, bits);
}

static void put_text(Writer *w, const char *text, size_t size)
{
    char out[32] = { 0 };
    for (size_t n = 0; n + 1 < size && text[n]; ++n)
        out[n] = text[n];
    put(w, out, size);
}

static void put_colour(Writer *w, SettleColour c) { put(w, (uint8_t[]) { c.r, c.g, c.b, 255 }, 4); }

// A hull of its recipe's own size, without a painted name.
static void put_look(Writer *w, SettleColour hull, const SettleColour *deck, SettleColour trim)
{
    for (int k = 0; k < 3; ++k)
        put_float(w, 0);
    put_colour(w, hull);
    if (deck)
        put_colour(w, *deck);
    else
        put(w, none, 4);
    put_colour(w, trim);
    put_text(w, "", 20);
}

static void begin(Writer *w, const char *tag, uint32_t stride)
{
    Section *s = &w->sections[w->count];
    memcpy(s->tag, tag, 4);
    s->at = w->size;
    s->stride = stride;
}

// A section without records is left out.
static void end(Writer *w)
{
    Section *s = &w->sections[w->count];
    s->size = w->size - s->at;
    w->count += s->size > 0;
    while (w->size % ALIGN && !w->failed)
        put_u8(w, 0);
}

static void write_world(Writer *w, const MadeWorld *made)
{
    const TerrainMesh *m = &made->mesh;
    begin(w, "WRLD", 72);
    put_text(w, "coast-atlas-1", 24);
    put_u32(w, BOAT_SCENE_VERSION);
    put_u32(w, LIFE_FLAGS);
    put_float(w, made->spawn.x);
    put_float(w, made->spawn.z);
    put_float(w, made->heading);
    put_u32(w, (uint32_t)m->water_count);
    put_u32(w, (uint32_t)m->columns);
    put_u32(w, (uint32_t)m->rows);
    put_float(w, m->x0);
    put_float(w, m->z0);
    put_float(w, m->step);
    put_u32(w, 0);
    end(w);
}

static void write_scenery(Writer *w, const MadeWorld *made)
{
    const TerrainMesh *m = &made->mesh;
    Writer payload = { 0 };
    for (size_t n = 0; n < m->vertex_count; ++n) {
        put_float(&payload, m->vertices[n].x);
        put_float(&payload, m->vertices[n].y);
        put_float(&payload, m->vertices[n].z);
    }
    for (size_t n = 0; n < m->triangle_count; ++n) {
        const Triangle3D *t = &m->triangles[n];
        for (int k = 0; k < 3; ++k)
            put_u32(&payload, t->vertices[k]);
        put(&payload, (uint8_t[]) { t->color.r, t->color.g, t->color.b, t->color.a }, 4);
    }
    size_t packed = 0;
    unsigned char *stream = payload.failed
        ? NULL
        : boat_deflate_level(payload.bytes, payload.size, DEFLATE_LEVEL, &packed);
    w->failed = w->failed || !stream;
    if (stream) {
        begin(w, "SCEN", 1);
        const size_t head[] = { SCENERY_MAGIC, 1, m->vertex_count, m->triangle_count,
            m->water_count, m->bridge_first, payload.size, packed };
        for (int k = 0; k < 8; ++k)
            put_u32(w, (uint32_t)head[k]);
        put(w, stream, packed);
        end(w);
    }
    free(stream);
    free(payload.bytes);
}

// Sea below the timber docks, in the colour of the rest.
static void write_deck_sea(Writer *w, const World *world)
{
    BoatVec3(*sea)[3] = malloc(DECK_ROOM * sizeof(*sea));
    const size_t count = sea ? world_deck_sea(world, sea, DECK_ROOM) : 0;
    w->failed = w->failed || !sea || count > DECK_ROOM;
    begin(w, "DECK", 40);
    for (size_t n = 0; n < count && !w->failed; ++n) {
        for (int k = 0; k < 3; ++k) {
            put_float(w, sea[n][k].x);
            put_float(w, sea[n][k].y);
            put_float(w, sea[n][k].z);
        }
        put_colour(w, world->mesh.colours[0]);
    }
    end(w);
    free(sea);
}

static void write_map(Writer *w, const MadeWorld *made)
{
    const TerrainMesh *m = &made->mesh;
    begin(w, "GRND", 2);
    for (int n = 0; n < m->columns * m->rows; ++n)
        put(w, (uint8_t[]) { m->ground[n] & 255, m->ground[n] >> 8 }, 2);
    end(w);
    begin(w, "PLAC", 44);
    for (int32_t n = 0; n < made->place_count; ++n) {
        const WorldPlace *p = &made->places[n];
        put_text(w, p->name, 32);
        put_float(w, p->at.x);
        put_float(w, p->at.z);
        put_float(w, p->radius);
    }
    end(w);
    begin(w, "STRT", 44);
    for (int32_t n = 0; n < made->place_count; ++n) {
        const WorldPlace *p = &made->places[n];
        if (!p->start)
            continue;
        put_text(w, p->name, 32);
        put_float(w, p->at.x);
        put_float(w, p->at.z);
        put_float(w, p->heading);
    }
    end(w);
}

static void write_berths(Writer *w, const MadeWorld *made)
{
    const Traffic *t = made->traffic;
    begin(w, "BRTH", 84);
    for (int32_t n = 0; n < t->berth_count; ++n) {
        const Settlement *plan = &made->world->settled->plans[t->berths[n].settlement];
        const SettleBerth *b = &plan->berths[t->berths[n].berth];
        bool quay = plan->role == COAST_FISHING && b->boat == SETTLE_WORKBOAT;
        put_text(w, t->berths[n].id, 24);
        put_u8(w, (unsigned)b->boat); // SettleBoat is in the order of BoatSceneBerthRecipe.
        put_u8(w, quay ? BOAT_SCENE_MOORING_QUAY : BOAT_SCENE_MOORING_PONTOON);
        put_u8(w, b->visitor);
        put_u8(w, 0);
        put_float(w, b->at.x);
        put_float(w, b->at.z);
        put_float(w, b->heading);
        put_look(w, b->hull, NULL, b->trim);
    }
    end(w);
    begin(w, "MOOR", 24); // Where the ropes end, as drawn: X is reflected.
    for (int32_t n = 0; n < t->berth_count; ++n) {
        const Settlement *plan = &made->world->settled->plans[t->berths[n].settlement];
        const SettleBerth *b = &plan->berths[t->berths[n].berth];
        const AtlasPoint ends[2] = { b->aft, b->bow };
        for (int k = 0; k < 2; ++k) {
            put_float(w, -ends[k].x);
            put_float(w, SETTLE_DECK);
            put_float(w, ends[k].z);
        }
    }
    end(w);
}

static void write_routes(Writer *w, const Traffic *t)
{
    uint32_t first = 0;
    begin(w, "ROUT", 64);
    for (int32_t n = 0; n < t->craft_count; ++n) {
        const TrafficCraft *c = &t->crafts[n];
        put_text(w, c->id, 24);
        put_u8(w, WATERFRONT_ROUTE_OPEN_PATH);
        put_u8(w, WATERFRONT_CRAFT_WORKBOAT);
        put_u8(w, 0xff);
        put_u8(w, 0);
        put_float(w, 5);
        put_float(w, 1);
        put_float(w, 0);
        put_double(w, (double)c->total_ticks / BOAT_TICK_HZ);
        put_u32(w, first);
        put_u32(w, c->path.count);
        put_u32(w, 0);
        put_u32(w, 0);
        first += c->path.count;
    }
    end(w);
    begin(w, "RPCE", 88);
    for (int32_t n = 0; n < t->craft_count; ++n) {
        for (unsigned k = 0; k < t->crafts[n].path.count; ++k) {
            const BoatRoutePathPiece *p = &t->crafts[n].path.pieces[k];
            const BoatRouteLeg *l = &p->shape.line;
            const BoatRouteArc *a = &p->shape.arc;
            const bool arc = p->kind == BOAT_ROUTE_PATH_ARC;
            put_u32(w, p->kind);
            put_u32(w, 0);
            put_double(w, arc ? a->centre_x : l->start_x);
            put_double(w, arc ? a->centre_z : l->start_z);
            put_double(w, arc ? a->radius : l->end_x);
            put_double(w, arc ? a->start_angle : l->end_z);
            put_double(w, arc ? a->sweep : 0);
            put_u64(w, arc ? a->duration_ticks : l->duration_ticks);
            put_double(w, arc ? a->tick_seconds : l->tick_seconds);
            put_double(w, arc ? a->max_speed : l->max_speed);
            put_double(w, arc ? a->max_acceleration : l->max_acceleration);
            put_u64(w, p->dwell_ticks);
        }
    }
    end(w);
}

static void write_services(Writer *w, const Traffic *t)
{
    begin(w, "VESL", 72);
    for (int32_t n = 0; n < t->craft_count; ++n) {
        const TrafficCraft *c = &t->crafts[n];
        put_text(w, c->vessel, 24);
        put_u8(w, (unsigned)c->look.boat);
        put(w, none, 3);
        put_look(w, c->look.hull, &c->look.deck, c->look.trim);
    }
    end(w);
    begin(w, "SERV", 204);
    for (int32_t n = 0; n < t->craft_count; ++n) {
        const TrafficCraft *c = &t->crafts[n];
        put_text(w, c->id, 24);
        put_text(w, c->vessel, 24);
        put_text(w, t->berths[c->calls[0].berth].id, 24);
        put_text(w, c->id, 24);
        put_u32(w, c->kind == TRAFFIC_FERRY ? BOAT_SERVICE_VISITOR : BOAT_SERVICE_RESIDENT);
        put_u32(w, (uint32_t)c->calls[0].piece);
        put_u32(w, (uint32_t)c->start_tick);
        put_u32(w, (uint32_t)c->repeat_ticks);
        put_u32(w, (uint32_t)c->runs);
        put_u32(w, (uint32_t)c->call_count - 1);
        for (int32_t k = 1; k < TRAFFIC_CALLS; ++k)
            put_text(w, k < c->call_count ? t->berths[c->calls[k].berth].id : "", 24);
        for (int32_t k = 1; k < TRAFFIC_CALLS; ++k)
            put_u32(w, k < c->call_count ? (uint32_t)c->calls[k].piece : 0);
    }
    end(w);
}

static void write_drawn(Writer *w, const MadeWorld *made)
{
    const Traffic *t = made->traffic;
    begin(w, "FLOK", 72);
    for (int32_t n = 0; n < t->flock_count; ++n) {
        const TrafficFlock *f = &t->flocks[n];
        put_text(w, f->id, 24);
        put_u8(w, 0);
        put_u8(w, 1); // Implicit cues.
        put(w, none, 2);
        put_float(w, f->x);
        put_float(w, f->z);
        put_u32(w, (uint32_t)f->count);
        put_u32(w, f->seed);
        put_float(w, 0);
        put_float(w, rint(f->radius));
        put_float(w, rint(f->height));
        put_float(w, .15);
        put_u32(w, (uint32_t)f->follow);
        put_u32(w, 0);
        put_u32(w, 0);
    }
    end(w);
    begin(w, "WIND", 36);
    const WorldDrawing *drawing = &made->world->drawing;
    for (size_t n = 0; n < drawing->window_count; ++n) {
        const WorldWindow *window = &drawing->windows[n];
        const double values[] = { window->at.x, window->at.y, window->at.z, window->normal.x,
            window->normal.y, window->normal.z, window->width, window->height };
        for (int k = 0; k < 8; ++k)
            put_float(w, values[k]);
        put_u32(w, window->seed);
    }
    end(w);
}

static void put_point(Writer *w, SurfacePoint p)
{
    put_float(w, p.x);
    put_float(w, p.y);
    put_float(w, p.z);
}

static void write_life(Writer *w, const WorldLife *life)
{
    begin(w, "LANT", 16);
    for (int32_t n = 0; n < life->lantern_count; ++n) {
        put_point(w, life->lanterns[n].at);
        put_float(w, life->lanterns[n].width);
    }
    end(w);
    begin(w, "RESD", 336);
    for (int32_t n = 0; n < life->resident_count; ++n) {
        const WorldResident *r = &life->residents[n];
        put_point(w, r->points[0]);
        put_point(w, r->points[r->count - 1]);
        put_float(w, r->period);
        put_float(w, r->phase);
        put_colour(w, r->coat);
        put_float(w, r->pause);
        put_u32(w, r->carry);
        put_u32(w, (uint32_t)r->count);
        for (int32_t k = 0; k < WORLD_WALK; ++k)
            put_point(w, k < r->count ? r->points[k] : (SurfacePoint) { 0 });
    }
    end(w);
    begin(w, "PROP", 36);
    for (int32_t n = 0; n < life->prop_count; ++n) {
        const WorldProp *p = &life->props[n];
        put_u32(w, (uint32_t)p->kind);
        put_point(w, p->at);
        put_float(w, p->angle);
        put_float(w, p->size);
        put_colour(w, p->colour);
        put_colour(w, p->second);
        put_u32(w, p->seed);
    }
    end(w);
}

// The header, the table and BODY.
static void assemble(Writer *w, const Writer *body, uint32_t seed)
{
    static const uint8_t magic[8] = { 'P', 'W', 'L', 'D', '\r', '\n', 0x1A, '\n' };
    static const uint8_t zeros[HEADER - 44] = { 0 };
    const size_t start = HEADER + (size_t)body->count * ENTRY;
    put(w, magic, sizeof(magic));
    put_u32(w, 1);
    put_u32(w, HEADER);
    put_u64(w, start + body->size);
    put_u32(w, (uint32_t)body->count);
    put_u32(w, ENTRY);
    put_u32(w, 1); // The seed is set.
    put_u32(w, seed);
    put_u32(w, RECIPE);
    put(w, zeros, sizeof(zeros));
    for (int n = 0; n < body->count; ++n) {
        const Section *s = &body->sections[n];
        put(w, s->tag, 4);
        put_u32(w, 0);
        put_u32(w, s->stride);
        put_u64(w, start + s->at);
        put_u64(w, s->size);
        put_u32(w, (uint32_t)(s->size / s->stride));
    }
    put(w, body->bytes, body->size);
    if (w->failed)
        return;
    BoatSha256 sha; // Of the file with zeros for the hash itself.
    boat_sha256_init(&sha);
    boat_sha256_add(&sha, w->bytes, w->size);
    boat_sha256_finish(&sha, w->bytes + HASH_AT);
}

unsigned char *boat_world_write(const MadeWorld *made, size_t *size)
{
    Writer body = { 0 }, out = { 0 };
    write_world(&body, made);
    write_scenery(&body, made);
    write_deck_sea(&body, made->world);
    write_map(&body, made);
    write_berths(&body, made);
    write_routes(&body, made->traffic);
    write_services(&body, made->traffic);
    write_drawn(&body, made);
    write_life(&body, &made->world->life);
    out.failed = body.failed;
    assemble(&out, &body, made->seed);
    free(body.bytes);
    if (out.failed || out.size > BOAT_WORLD_PACK_BYTES) {
        free(out.bytes);
        return NULL;
    }
    *size = out.size;
    return out.bytes;
}

unsigned char *boat_world_write_checked(
    const MadeWorld *made, size_t *size, BoatWorldPackFailure *failure)
{
    *failure = (BoatWorldPackFailure) { .stage = BOAT_WORLD_PACK_MEMORY, .rule = "write" };
    BoatWorldPack *pack = calloc(1, sizeof(*pack)); // Large.
    unsigned char *bytes = pack ? boat_world_write(made, size) : NULL;
    if (pack && !bytes)
        *failure = (BoatWorldPackFailure) { .stage = BOAT_WORLD_PACK_FORMAT, .rule = "size" };
    if (bytes && boat_world_pack_load_bytes(pack, bytes, *size, failure)) {
        boat_world_pack_leave(pack);
    } else {
        free(bytes);
        bytes = NULL;
    }
    free(pack);
    return bytes;
}
