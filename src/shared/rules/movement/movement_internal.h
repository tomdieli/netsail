#ifndef MOVEMENT_INTERNAL_H
#define MOVEMENT_INTERNAL_H

#include "movement.h"

struct MovementWindEffect {
    unsigned a;
    unsigned b;
    unsigned c;
    unsigned d;
};

extern const struct MovementWindEffect movement_wind_effects[7][6];
extern const unsigned movement_diagonal_distance[8];
extern const int movement_direction_dx[8];
extern const int movement_direction_dy[8];

unsigned movement_maximum_speed(const struct ShipView *ship,
                                enum Heading wind_from, unsigned wind_speed,
                                enum Heading heading);
unsigned movement_turn_allowance(const struct MovementProfile *profile);
int movement_step_position(struct ShipView *ship, enum Heading heading,
                           int distance);

#endif
