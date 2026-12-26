#ifndef PROTEUS_BOAT_ROUTE_ROUND_H
#define PROTEUS_BOAT_ROUTE_ROUND_H

#include "core/boat_route_path.h"
#include "core/boat_route_search.h"

#include <stdbool.h>
#include <stddef.h>

// Turns the corners of a straightened route (boat_route_chart_straighten) into arcs, and the
// result into a path that craft can follow. The world bake and the game use the same code.
// Headings are those of BoatRoutePath: atan2(dx, -dz).

// A line or an arc without a speed.
typedef struct {
    BoatRoutePathKind kind;
    BoatRoutePoint start, end;
    double start_heading, end_heading;
    BoatRoutePoint centre; // From here on 0 for a line.
    double radius, start_angle, sweep;
} BoatRoundPiece;

BoatRoundPiece boat_round_line(BoatRoutePoint start, BoatRoutePoint end);
// The arc that starts at START with HEADING, or ends at END with it, and turns by TURN radians
// (positive to the right).
BoatRoundPiece boat_round_arc_from(
    BoatRoutePoint start, double heading, double radius, double turn);
BoatRoundPiece boat_round_arc_to(BoatRoutePoint end, double heading, double radius, double turn);

// The corner that no radius fits: POINT is its index, TURN the change of heading there, and ROOM_IN
// and ROOM_OUT the metres of the segments before and after it that an arc could use.
typedef struct {
    size_t point;
    double turn, room_in, room_out;
} BoatRoundCorner;

typedef enum {
    BOAT_ROUTE_ROUND_OK = 0,
    BOAT_ROUTE_ROUND_CORNER, // A corner is too tight for every radius; see CORNER.
    BOAT_ROUTE_ROUND_CAPACITY, // More pieces than the caller's array; COUNT has their number.
    BOAT_ROUTE_ROUND_INVALID
} BoatRouteRoundResult;

// Lines and arcs through POINTS, at most 2 * POINT_COUNT - 3 pieces. Each corner gets the first of
// RADII that fits, so list the largest first. The ends stay where they are and the first and last
// segments keep their direction. An arc cuts its corner on the inside: the pieces may have less
// room than the segments had, so check them against the chart. CORNER may be NULL.
BoatRouteRoundResult boat_route_round(const BoatRoutePoint *points, size_t point_count,
    const double *radii, size_t radius_count, BoatRoundPiece *pieces, size_t capacity,
    size_t *count, BoatRoundCorner *corner);

// The point and the heading of PIECE at the fraction U of its length.
BoatRoutePoint boat_round_piece_at(const BoatRoundPiece *piece, double u);
double boat_round_piece_heading(const BoatRoundPiece *piece, double u);
double boat_round_piece_length(const BoatRoundPiece *piece); // Metres.

// PIECE as a piece of a path, at a mean SPEED in metres per second. False for a bad speed; the path
// it ends up in still has to be validated.
bool boat_round_piece_path(const BoatRoundPiece *piece, double speed, BoatRoutePathPiece *out);
// PIECES as an open path without stops, at a mean SPEED in metres per second on each piece. False,
// leaving PATH unspecified, unless boat_route_path_validate accepts it: it does not when there are
// more than BOAT_ROUTE_PATH_PIECES or when they do not join.
bool boat_route_round_path(
    const BoatRoundPiece *pieces, size_t count, double speed, BoatRoutePath *path);

#endif
