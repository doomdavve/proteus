#include "core/boat_pose.h"
#include "core/boat_raylib_bridge.h"

#include <math.h>

BoatMat4 boat_pose_rotation(const Boat *boat)
{
    return boat_mat4_mul(
        boat_mat4_mul(boat_mat4_rotate_z(boat->roll), boat_mat4_rotate_x(boat->pitch)),
        boat_mat4_rotate_y(boat->heading));
}

// Raymath's XYZ Euler order is not local pitch followed by heading. Compose the attachment
// in hull space first, then convert to the existing renderer transform convention.
BoatVec3 boat_pose_euler(BoatMat4 rotation)
{
    // atan2 retains precision near +/-pi/2 where asin rounds the sine to one.
    float cy = hypotf(rotation.m0, rotation.m4);
    float y = atan2f(rotation.m8, cy);
    if (cy < .000001f)
        return (BoatVec3) { atan2f(rotation.m6, rotation.m5), y, 0 };
    return (BoatVec3) { atan2f(-rotation.m9, rotation.m10), y, atan2f(-rotation.m4, rotation.m0) };
}

BoatVec3 boat_pose_attachment(const Boat *boat, BoatVec3 local)
{
    return boat_vec3_add((BoatVec3) { -boat->position.x, boat->height, boat->position.y },
        boat_vec3_transform(local, boat_pose_rotation(boat)));
}

BoatPoseMotion boat_pose_motion(const Boat *boat, BoatVec3 local)
{
    BoatMat4 rotation = boat_pose_rotation(boat);
    BoatVec3 arm = boat_vec3_transform(local, rotation);
    BoatVec3 pitch_axis = { cosf(boat->heading), 0, -sinf(boat->heading) };
    BoatVec3 roll_axis = boat_vec3_transform((BoatVec3) { 0, 0, 1 },
        boat_mat4_mul(boat_mat4_rotate_x(boat->pitch), boat_mat4_rotate_y(boat->heading)));
    BoatPoseMotion motion = { .pitch = boat_vec3_cross(pitch_axis, arm),
        .roll = boat_vec3_cross(roll_axis, arm),
        .yaw = boat_vec3_cross((BoatVec3) { 0, 1, 0 }, arm),
        .velocity = { -boat->velocity.x, boat->vertical_velocity, boat->velocity.y } };
    motion.velocity
        = boat_vec3_add(motion.velocity, boat_vec3_scale(motion.pitch, boat->pitch_velocity));
    motion.velocity
        = boat_vec3_add(motion.velocity, boat_vec3_scale(motion.roll, boat->roll_velocity));
    motion.velocity
        = boat_vec3_add(motion.velocity, boat_vec3_scale(motion.yaw, boat->yaw_velocity));
    return motion;
}

float boat_pose_up(const Boat *boat)
{
    return boat_vec3_transform((BoatVec3) { 0, 1, 0 }, boat_pose_rotation(boat)).y;
}

BoatVec2 boat_pose_thrust_direction(const Boat *boat)
{
    float angle = boat->heading - boat->engine_angle;
    return (BoatVec2) { sinf(angle), -cosf(angle) };
}

BoatVec3 boat_pose_velocity(const Boat *boat)
{
    return (BoatVec3) { -boat->velocity.x, boat->vertical_velocity, boat->velocity.y };
}

Transform3D boat_pose_hull(const Boat *boat)
{
    return (Transform3D) { .position = { -boat->position.x, boat->height, boat->position.y },
        .rotation = boat_pose_euler(boat_pose_rotation(boat)),
        .scale = { 1, 1, 1 } };
}

BoatPoseParts boat_pose_parts(const Boat *boat)
{
    BoatPoseParts parts;
    BoatMat4 rotation = boat_pose_rotation(boat);
    parts.hull = (Transform3D) { .position = { -boat->position.x, boat->height, boat->position.y },
        .rotation = boat_pose_euler(rotation),
        .scale = { 1.4f, 1.4f, 1.4f } };
    parts.cabin = (Transform3D) { .position = boat_pose_attachment(boat, (BoatVec3) { 0, 1.1f, 0 }),
        .rotation = parts.hull.rotation,
        .scale = { 1, .7f, 1 } };
    parts.engine = (Transform3D) { .position
        = boat_pose_attachment(boat, (BoatVec3) { 0, .4f, BOAT_ENGINE_ARM }),
        .rotation
        = boat_pose_euler(boat_mat4_mul(boat_mat4_rotate_y(-boat->engine_angle), rotation)),
        .scale = { .55f, .65f, .9f } };
    return parts;
}
