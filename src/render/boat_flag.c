#include "render/boat_flag.h"
#include "core/boat_clock.h"
#include "core/boat_math.h"
#include "render/boat_skin.h"

#include <math.h>

// Cross boundaries are actual mesh edges: 5:2:9 horizontally, 4:2:4 vertically.
static const float columns[BOAT_FLAG_COLS]
    = { 0, .15625f, .3125f, .4375f, .55f, .6625f, .775f, .8875f, 1 };
static const float width = BOAT_FLAG_WIDTH, height = BOAT_FLAG_HEIGHT;

// Each periodic wind component reduced once per evaluation time, shared by all cloth points.
typedef struct {
    float gust[2], eddy, lift, side;
} WindPhase;

static WindPhase wind_phase(double t)
{
    return (WindPhase) { { boat_phase(.73f, t), boat_phase(1.61f, t) }, boat_phase(8.3f, t),
        boat_phase(8.3f * 1.37f, t), boat_phase(8.3f * .83f, t) };
}

static BoatVec3 wind_at(BoatVec3 p, WindPhase phase)
{
    float gust
        = 1 + .18f * sinf(phase.gust[0] + .013f * p.z) + .10f * sinf(phase.gust[1] - .021f * p.x);
    // Small advected eddies give a sheet aligned with the mean wind a varying angle of attack.
    float space = -2.1f * p.x - .7f * p.z;
    return (BoatVec3) { .35f * gust + .035f * sinf(phase.eddy + space),
        .015f * sinf(phase.lift + space * 1.37f),
        .10f * gust + .04f * sinf(phase.side + space * .83f + p.y * 2) };
}

BoatVec3 boat_flag_wind(BoatVec3 p, double t) { return wind_at(p, wind_phase(t)); }

BoatVec3 boat_flag_attachment(Transform3D hull, int row)
{
    // Eleven-degree aft rake; hoist spacing follows distance along the staff.
    float y = BOAT_FLAG_HOIST_TOP - .9805807f * height * row / (BOAT_FLAG_ROWS - 1);
    BoatVec3 local = { .69f, y, 1.30f + .2f * (y - BOAT_FLAG_STAFF_BASE_Y) };
    return boat_vec3_add(
        hull.position, boat_vec3_transform(local, boat_mat4_rotate_xyz(hull.rotation)));
}

void boat_flag_reset(BoatFlag *flag, Transform3D hull, BoatVec3 velocity, double time)
{
    BoatVec3 air
        = boat_vec3_sub(boat_vec3_add(boat_flag_wind(hull.position, time), flag->breeze), velocity);
    // Begin hanging at low speed, including the initial frame at spawn/reset.
    float speed = boat_vec3_len(air);
    BoatVec3 direction = boat_vec3_norm((BoatVec3) { air.x, -9.81f / fmaxf(1, speed), air.z });
    if (boat_vec3_len_sqr(direction) < .1f)
        direction = (BoatVec3) { 1, 0, 0 };
    for (int y = 0; y < BOAT_FLAG_ROWS; ++y)
        for (int x = 0; x < BOAT_FLAG_COLS; ++x) {
            int i = y * BOAT_FLAG_COLS + x;
            BoatVec3 p = boat_vec3_add(
                boat_flag_attachment(hull, y), boat_vec3_scale(direction, columns[x] * width));
            flag->surface.points[i] = p;
            flag->previous[i] = boat_vec3_sub(p, boat_vec3_scale(velocity, BOAT_FLAG_STEP));
        }
    flag->flutter_phase = 0;
    flag->initialized = true;
}

static void constrain(BoatFlag *flag, int a, int b, float rest, float stiffness)
{
    float wa = a % BOAT_FLAG_COLS != 0, wb = b % BOAT_FLAG_COLS != 0;
    if (wa + wb == 0)
        return;
    BoatVec3 pa = flag->surface.points[a];
    BoatVec3 pb = flag->surface.points[b];
    BoatVec3 delta = boat_vec3_sub(pb, pa);
    float length = boat_vec3_len(delta);
    if (length < .00001f)
        return;
    delta = boat_vec3_scale(delta, stiffness * (length - rest) / (length * (wa + wb)));
    flag->surface.points[a] = boat_vec3_add(pa, boat_vec3_scale(delta, wa));
    flag->surface.points[b] = boat_vec3_sub(pb, boat_vec3_scale(delta, wb));
}

void boat_flag_step(BoatFlag *flag, Transform3D hull, BoatVec3 velocity, double time)
{
    if (!flag->initialized
        || boat_vec3_dist(flag->surface.points[0], boat_flag_attachment(hull, 0)) > 2)
        boat_flag_reset(flag, hull, velocity, time);
    WindPhase phase = wind_phase(time);
    float apparent_speed = boat_vec3_len(boat_vec3_sub(
        boat_vec3_add(wind_at(boat_flag_attachment(hull, 0), phase), flag->breeze), velocity));
    flag->flutter_phase = remainderf(
        flag->flutter_phase + 2 * BOAT_PI * (1.7f + .32f * apparent_speed) * BOAT_FLAG_STEP,
        2 * BOAT_PI);
    BoatVec3 acceleration[BOAT_FLAG_POINTS];
    for (int y = 0; y < BOAT_FLAG_ROWS; ++y)
        for (int x = 0; x < BOAT_FLAG_COLS; ++x) {
            int i = y * BOAT_FLAG_COLS + x;
            BoatVec3 p = flag->surface.points[i];
            BoatVec3 v = boat_vec3_scale(boat_vec3_sub(p, flag->previous[i]), 1 / BOAT_FLAG_STEP);
            BoatVec3 air = boat_vec3_sub(boat_vec3_add(wind_at(p, phase), flag->breeze), v);
            BoatVec3 across = boat_vec3_sub(
                flag->surface.points[y * BOAT_FLAG_COLS + (x < BOAT_FLAG_COLS - 1 ? x + 1 : x)],
                flag->surface.points[y * BOAT_FLAG_COLS + (x > 0 ? x - 1 : x)]);
            BoatVec3 down = boat_vec3_sub(
                flag->surface.points[(y < BOAT_FLAG_ROWS - 1 ? y + 1 : y) * BOAT_FLAG_COLS + x],
                flag->surface.points[(y > 0 ? y - 1 : y) * BOAT_FLAG_COLS + x]);
            BoatVec3 normal = boat_vec3_norm(boat_vec3_cross(across, down));
            // Unresolved wake turbulence acts as air pressure, not prescribed vertex motion.
            // Convect from hoist to fly; stronger apparent flow sheds faster, stronger eddies.
            float eddy = .18f * apparent_speed * columns[x]
                * sinf(flag->flutter_phase - 9 * columns[x] + .8f * y);
            float pressure = boat_vec3_dot(air, normal) + eddy;
            // Thin cloth: strong normal pressure, small skin drag, gravity. Acceleration
            // is bounded for hard contacts; constraints carry tension back to the hoist.
            BoatVec3 force
                = boat_vec3_add(boat_vec3_scale(normal, 2.8f * pressure * fabsf(pressure)),
                    boat_vec3_scale(air, .16f * boat_vec3_len(air)));
            force.y -= 9.81f;
            float magnitude = boat_vec3_len(force);
            acceleration[i] = boat_vec3_scale(force, magnitude > 180 ? 180 / magnitude : 1);
        }
    for (int i = 0; i < BOAT_FLAG_POINTS; ++i) {
        BoatVec3 p = flag->surface.points[i];
        flag->surface.points[i] = boat_vec3_add(p,
            boat_vec3_add(boat_vec3_scale(boat_vec3_sub(p, flag->previous[i]), .997f),
                boat_vec3_scale(acceleration[i], BOAT_FLAG_STEP * BOAT_FLAG_STEP)));
        flag->previous[i] = p;
    }
    for (int pass = 0; pass < 8; ++pass) {
        for (int y = 0; y < BOAT_FLAG_ROWS; ++y)
            flag->surface.points[y * BOAT_FLAG_COLS] = boat_flag_attachment(hull, y);
        for (int y = 0; y < BOAT_FLAG_ROWS; ++y)
            for (int x = 0; x < BOAT_FLAG_COLS; ++x) {
                int a = y * BOAT_FLAG_COLS + x;
                float dy = height / (BOAT_FLAG_ROWS - 1);
                if (x + 1 < BOAT_FLAG_COLS) {
                    float dx = width * (columns[x + 1] - columns[x]);
                    constrain(flag, a, a + 1, dx, 1);
                    if (y + 1 < BOAT_FLAG_ROWS) {
                        constrain(flag, a, a + BOAT_FLAG_COLS + 1, hypotf(dx, dy), .03f);
                        constrain(flag, a + 1, a + BOAT_FLAG_COLS, hypotf(dx, dy), .03f);
                    }
                }
                if (y + 1 < BOAT_FLAG_ROWS)
                    constrain(flag, a, a + BOAT_FLAG_COLS, dy, 1);
                // Soft bend resistance allows folds without making a hinged metal plate.
                if (x + 2 < BOAT_FLAG_COLS)
                    constrain(flag, a, a + 2, width * (columns[x + 2] - columns[x]), .0005f);
                if (y + 2 < BOAT_FLAG_ROWS)
                    constrain(flag, a, a + 2 * BOAT_FLAG_COLS, 2 * dy, .0005f);
                // Long-range, stretch-only tether prevents accumulated extension at speed.
                BoatVec3 root = flag->surface.points[y * BOAT_FLAG_COLS];
                BoatVec3 delta = boat_vec3_sub(flag->surface.points[a], root);
                float length = boat_vec3_len(delta), reach = width * columns[x];
                if (length > reach && x > 0)
                    flag->surface.points[a]
                        = boat_vec3_add(root, boat_vec3_scale(delta, reach / length));
            }
    }
}

Mesh3D boat_flag_mesh(const BoatFlagSurface *surface)
{
    static Triangle3D triangles[(BOAT_FLAG_COLS - 1) * (BOAT_FLAG_ROWS - 1) * 4];
    static bool initialized;
    if (!initialized) {
        int count = 0;
        for (int y = 0; y < BOAT_FLAG_ROWS - 1; ++y)
            for (int x = 0; x < BOAT_FLAG_COLS - 1; ++x) {
                unsigned int a = y * BOAT_FLAG_COLS + x, b = a + 1;
                unsigned int c = b + BOAT_FLAG_COLS, d = a + BOAT_FLAG_COLS;
                BoatColor color = x == 2 || y == 2 ? (BoatColor) { 255, 205, 0, 255 }
                                                   : (BoatColor) { 0, 106, 167, 255 };
                triangles[count++] = (Triangle3D) { { a, b, c }, color };
                triangles[count++] = (Triangle3D) { { a, c, d }, color };
                triangles[count++] = (Triangle3D) { { c, b, a }, color };
                triangles[count++] = (Triangle3D) { { d, c, a }, color };
            }
        initialized = true;
    }
    return (Mesh3D) { surface->points, triangles, sizeof(triangles) / sizeof(triangles[0]) };
}

// Keep the accepted Swedish cloth shape for every country. The national cross artwork is
// adapted to that common canvas; these are cosmetic ensigns, not flag manufacturing templates.
Mesh3D boat_flag_skin_mesh(const BoatFlagSurface *surface, unsigned int skin, BoatFlagMesh *mesh)
{
    const float u[BOAT_FLAG_MESH_COLS]
        = { 0, .15625f, .3125f, .35416667f, .39583333f, .4375f, .55f, .6625f, .775f, .8875f, 1 };
    const float v[BOAT_FLAG_MESH_ROWS] = { 0, .2f, .4f, .46666667f, .53333333f, .6f, .8f, 1 };
    const BoatColor white = { 250, 246, 237, 255 };
    BoatColor field, cross;
    skin = boat_skin_index(skin);
    switch (skin) {
    case BOAT_SKIN_FINLAND:
        field = white;
        cross = (BoatColor) { 0, 53, 128, 255 };
        break;
    case BOAT_SKIN_DENMARK:
        field = (BoatColor) { 198, 12, 48, 255 };
        cross = white;
        break;
    case BOAT_SKIN_NORWAY:
        field = (BoatColor) { 186, 12, 47, 255 };
        cross = white;
        break;
    case BOAT_SKIN_EXPLORER: // An authored expedition pennant, not a national flag.
        field = (BoatColor) { 242, 118, 28, 255 };
        cross = (BoatColor) { 58, 64, 70, 255 };
        break;
    default:
        field = (BoatColor) { 0, 106, 167, 255 };
        cross = (BoatColor) { 255, 205, 0, 255 };
        break;
    }
    for (int y = 0; y < BOAT_FLAG_MESH_ROWS; ++y)
        for (int x = 0; x < BOAT_FLAG_MESH_COLS; ++x) {
            int col = 0;
            while (col < BOAT_FLAG_COLS - 2 && u[x] > columns[col + 1])
                ++col;
            int row = (int)fminf(v[y] * (BOAT_FLAG_ROWS - 1), BOAT_FLAG_ROWS - 2);
            float tx = (u[x] - columns[col]) / (columns[col + 1] - columns[col]);
            float ty = v[y] * (BOAT_FLAG_ROWS - 1) - row;
            int a = row * BOAT_FLAG_COLS + col;
            BoatVec3 top = boat_vec3_lerp(surface->points[a], surface->points[a + 1], tx);
            BoatVec3 bottom = boat_vec3_lerp(
                surface->points[a + BOAT_FLAG_COLS], surface->points[a + BOAT_FLAG_COLS + 1], tx);
            mesh->vertices[y * BOAT_FLAG_MESH_COLS + x] = boat_vec3_lerp(top, bottom, ty);
        }
    size_t count = 0;
    for (int y = 0; y < BOAT_FLAG_MESH_ROWS - 1; ++y)
        for (int x = 0; x < BOAT_FLAG_MESH_COLS - 1; ++x) {
            unsigned int a = y * BOAT_FLAG_MESH_COLS + x, b = a + 1;
            unsigned int c = b + BOAT_FLAG_MESH_COLS, d = a + BOAT_FLAG_MESH_COLS;
            bool band = (x >= 2 && x <= 4) || (y >= 2 && y <= 4);
            BoatColor color = band ? cross : field;
            if (skin == BOAT_SKIN_NORWAY && (x == 3 || y == 3))
                color = (BoatColor) { 0, 32, 91, 255 };
            mesh->triangles[count++] = (Triangle3D) { { a, b, c }, color };
            mesh->triangles[count++] = (Triangle3D) { { a, c, d }, color };
            mesh->triangles[count++] = (Triangle3D) { { c, b, a }, color };
            mesh->triangles[count++] = (Triangle3D) { { d, c, a }, color };
        }
    return (Mesh3D) { mesh->vertices, mesh->triangles, count };
}
