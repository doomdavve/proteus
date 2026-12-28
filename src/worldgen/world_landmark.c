#include "worldgen/world_shape.h"

// What each village is known by, on its wharf. The proportions are a cartoon's: they are meant to
// be told apart from a boat, in a picture 320 pixels wide.

#define DECK SETTLE_DECK

static const SettleColour white = { 255, 250, 232 }, red = { 226, 52, 38 }, dark = { 44, 46, 52 },
                          wood = { 150, 106, 66 }, orange = { 250, 148, 40 };

static void lighthouse(WorldDrawing *d, double z)
{
    world_box(d, 0, z, 3.4, 3.4, DECK, 1.0, (SettleColour) { 134, 134, 130 });
    double y = DECK + 1, wide = 2.9;
    for (int i = 0; i < 5; ++i, y += 1.75, wide -= .22)
        world_box(d, 0, z, wide, wide, y, 1.75, i % 2 ? white : red);
    world_box(d, -1.5, z, .1, 1.0, DECK + 1, 2.1, (SettleColour) { 40, 84, 82 });
    world_box(d, 0, z, 2.9, 2.9, y, .3, dark);
    for (int i = 0; i < 4; ++i)
        world_box(d, i < 2 ? -1.35 : 1.35, z + (i % 2 ? 1.35 : -1.35), .14, .14, y + .3, .9, white);
    world_box(d, 0, z, 1.5, 1.5, y + .3, 1.7, (SettleColour) { 255, 226, 124 });
    world_add_lantern(d, (SurfacePoint) { 0, y + 1.15, z }, 1.56);
    world_box(d, 0, z, 2.1, 2.1, y + 2.0, .4, red);
    world_box(d, 0, z, 1.2, 1.2, y + 2.4, .5, red);
    world_box(d, 0, z, .16, .16, y + 2.9, 1.1, dark);
}

// The biggest cod ever landed here, or so they say. It hangs along the wharf with its mouth open.
static void cod(WorldDrawing *d, double z)
{
    static const SettleColour back = { 214, 112, 58 }, spot = { 176, 82, 44 },
                              belly = { 250, 236, 196 };
    static const double at[] = { -2.7, -.6, 1.5, 3.1 }, tall[] = { 2.7, 3.4, 2.4, 1.2 },
                        thick[] = { 1.6, 1.9, 1.4, .8 }, along[] = { 2.1, 2.2, 2.1, 1.3 };
    const double middle = DECK + 6.4;
    for (int s = -1; s <= 1; s += 2)
        world_box(d, 0, z + s * 1.9, .4, .4, DECK - .1, 5.4, wood);
    for (int i = 0; i < 4; ++i) {
        world_box(d, 0, z + at[i], thick[i], along[i], middle - tall[i] * .1, tall[i] * .6, back);
        world_box(
            d, 0, z + at[i], thick[i] * .9, along[i], middle - tall[i] * .5, tall[i] * .4, belly);
        for (int s = -1; s <= 1 && i; s += 2)
            world_box(d, s * thick[i] / 2, z + at[i] + .2, .1, .6, middle + tall[i] * .15,
                tall[i] * .2, spot);
    }
    world_box(d, 0, z + 4.3, .36, 1.1, middle - 1.7, 3.8, back); // Tail,
    world_box(d, 0, z - .4, .34, 2.0, middle + 1.6, 1.3, spot); // fins,
    world_box(d, 0, z + 1.8, .34, 1.2, middle + 1.1, .9, spot);
    world_box(d, 0, z - 4.0, 1.3, .8, middle + .2, .9, back); // lips
    world_box(d, 0, z - 3.9, 1.2, .8, middle - 1.2, .5, belly);
    world_box(d, 0, z - 3.8, .9, .2, middle - .7, .9, (SettleColour) { 150, 40, 44 });
    world_box(d, 0, z - 3.7, .16, .16, middle - 2.1, .9, belly); // and a beard.
    for (int s = -1; s <= 1; s += 2) {
        world_box(d, s * .84, z - 3.0, .2, 1.1, middle + .45, 1.1, white);
        world_box(d, s * .97, z - 3.15, .12, .5, middle + .7, .55, dark);
    }
}

// Fish soup for everyone, always on.
static void pot(WorldDrawing *d, double z, uint32_t seed)
{
    static const SettleColour iron = { 58, 60, 68 }, soup = { 248, 170, 70 };
    for (int s = -1; s <= 1; s += 2) {
        world_box(d, s * .5, z, .4, 2.6, DECK, .4, wood);
        world_box(d, 0, z + s * .5, 2.6, .4, DECK + .3, .4, world_shade(wood, -18));
        world_box(d, s * .4, z + s * .4, .5, .5, DECK + .6, .6, orange);
        world_box(d, s * 1.7, z, .24, .24, DECK, 6.2, wood);
    }
    world_box(d, 0, z, 3.8, .26, DECK + 6.1, .26, wood);
    world_box(d, 0, z, 2.2, 2.2, DECK + 1.2, .5, iron);
    world_box(d, 0, z, 3.0, 2.2, DECK + 1.6, 1.7, iron);
    world_box(d, 0, z, 2.2, 3.0, DECK + 1.6, 1.7, world_shade(iron, -6));
    world_box(d, 0, z, 2.7, 2.7, DECK + 1.6, 1.7, iron);
    for (int s = -1; s <= 1; s += 2) {
        world_box(d, s * 1.45, z, .3, 2.9, DECK + 3.3, .3, world_shade(iron, 24));
        world_box(d, 0, z + s * 1.45, 2.9, .3, DECK + 3.3, .3, world_shade(iron, 24));
        world_box(d, s * 1.45, z, .1, .1, DECK + 3.6, 2.6, dark);
    }
    world_box(d, 0, z, 2.6, 2.6, DECK + 3.2, .2, soup);
    world_box(d, .5, z - .6, .7, .3, DECK + 3.35, .3, (SettleColour) { 238, 110, 80 }); // A tail,
    world_box(d, -.6, z + .5, .4, .4, DECK + 3.35, .25, white); // a potato
    world_slab(d,
        (SurfacePoint[]) { { -.1, DECK + 3.4, z + .2 }, { .1, DECK + 3.4, z + .2 },
            { .1, DECK + 5.4, z + 1.9 }, { -.1, DECK + 5.4, z + 1.9 } },
        .2, (SettleColour) { 206, 160, 104 }); // and the ladle.
    world_add_prop(d, WORLD_SMOKE, (SurfacePoint) { 0, DECK + 3.6, z }, 0, 2.2,
        (SettleColour) { 250, 248, 240 }, white, seed);
}

// Drying its wings, as they do.
static void cormorant(WorldDrawing *d, double z)
{
    static const SettleColour feather = { 40, 46, 50 }, sheen = { 52, 84, 82 };
    world_box(d, 0, z, 2.4, 2.4, DECK, .9, (SettleColour) { 128, 126, 120 });
    world_box(d, 0, z, 1.6, 1.7, DECK + .9, .7, (SettleColour) { 146, 144, 136 });
    for (int s = -1; s <= 1; s += 2)
        world_box(d, -.2, z + s * .4, .5, .4, DECK + 1.6, .5, orange);
    world_box(d, .1, z, 1.2, 1.3, DECK + 2.0, 2.4, feather);
    world_box(d, -.35, z, .5, 1.0, DECK + 2.3, 1.8, sheen);
    world_box(d, .7, z, .5, .8, DECK + 1.4, 1.2, feather); // Tail.
    world_box(d, -.1, z, .6, .6, DECK + 4.4, 1.5, feather); // Neck.
    world_box(d, -.35, z, 1.1, .8, DECK + 5.8, .8, feather);
    world_box(d, -1.05, z, .5, .5, DECK + 5.8, .5, (SettleColour) { 255, 206, 70 });
    world_box(d, -1.55, z, .8, .26, DECK + 5.95, .24, orange);
    for (int s = -1; s <= 1; s += 2) {
        world_box(d, -.55, z + s * .42, .3, .1, DECK + 6.2, .28, white);
        const double in = z + s * .6, out = z + s * 2.8;
        world_slab(d,
            (SurfacePoint[]) { { -.15, DECK + 4.1, in }, { .25, DECK + 4.1, in },
                { .25, DECK + 5.2, out }, { -.15, DECK + 5.2, out } },
            .5, feather);
        for (int i = 0; i < 4; ++i) // Feathers hang from the wing.
            world_box(d, .05, z + s * (.9 + .55 * i), .2, .42, DECK + 2.3 + .3 * i, 1.7, sheen);
    }
}

void world_draw_landmark(WorldDrawing *d, Landmark landmark, double z, uint32_t seed)
{
    switch (landmark) {
    case LIGHTHOUSE:
        lighthouse(d, z);
        break;
    case COD:
        cod(d, z);
        break;
    case POT:
        pot(d, z, seed);
        break;
    case CORMORANT:
        cormorant(d, z);
        break;
    case NO_LANDMARK:
        break;
    }
}
