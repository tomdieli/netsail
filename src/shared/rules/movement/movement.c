#include "movement_internal.h"
#include "battle/contacts.h"

enum {
    MAP_MIN = 0,
    MAP_MAX = 100
};

unsigned movement_maximum_speed(const struct ShipView *ship,
                                enum Heading wind_from, unsigned wind_speed,
                                enum Heading heading)
{
    const struct MovementProfile *profile = &ship->movement;
    const struct MovementWindEffect *effect;
    unsigned speed;
    unsigned rigging_gone = profile->rigging_gone;
    unsigned relative;
    int adjusted;

    if (profile->ship_class < 1 || profile->ship_class > 6 ||
        wind_speed > 6)
        return 0;
    effect = &movement_wind_effects[wind_speed][profile->ship_class - 1];
    speed = profile->full_sails ? profile->full_speed : profile->battle_speed;
    relative = ((unsigned)heading + 8U - (unsigned)wind_from) % 8U;

    if (relative == 0)
        adjusted = (int)speed - (int)(1 + effect->b);
    else if (relative == 2 || relative == 6)
        adjusted = (int)speed - (int)(1 + effect->c);
    else if (relative == 3 || relative == 5)
        adjusted = (profile->full_sails ? 2 : 1) - (int)effect->d;
    else if (relative == 4)
        adjusted = 0;
    else
        adjusted = (int)speed - (int)effect->a;

    if (rigging_gone > 4)
        rigging_gone = 4;
    adjusted -= (int)rigging_gone;
    return adjusted > 0 ? (unsigned)adjusted : 0;
}

unsigned movement_turn_allowance(const struct MovementProfile *profile)
{
    unsigned turns = profile->turning_ability;

    if (profile->drift > 1 && turns > 0) {
        --turns;
        if (profile->full_sails)
            turns = 0;
    }
    return turns;
}

int movement_step_position(struct ShipView *ship, enum Heading heading,
                           int distance)
{
    int x;
    int y;

    if ((unsigned)heading > HEADING_NW ||
        ship->x > MAP_MAX || ship->y > MAP_MAX)
        return 0;
    x = (int)ship->x + movement_direction_dx[heading] * distance;
    y = (int)ship->y + movement_direction_dy[heading] * distance;
    if (x < MAP_MIN || x > MAP_MAX || y < MAP_MIN || y > MAP_MAX)
        return 0;
    ship->x = (unsigned)x;
    ship->y = (unsigned)y;
    return 1;
}

int movement_allowances(const struct ShipView *ship, enum Heading wind_from,
                        unsigned wind_speed, unsigned *moves,
                        unsigned *turns)
{
    if (ship == NULL || moves == NULL || turns == NULL ||
        (unsigned)ship->heading > HEADING_NW ||
        (unsigned)wind_from > HEADING_NW ||
        ship->movement.ship_class < 1 || ship->movement.ship_class > 6 ||
        wind_speed == 0 || wind_speed > 6 ||
        !ship->movement.crew_can_move || battle_ship_is_snagged(ship))
        return 0;
    *moves = movement_maximum_speed(ship, wind_from, wind_speed,
                                    ship->heading);
    *turns = movement_turn_allowance(&ship->movement);
    return 1;
}

int movement_order_required(const struct ShipView *ship,
                            enum Heading wind_from, unsigned wind_speed)
{
    unsigned moves;
    unsigned turns;

    return movement_allowances(ship, wind_from, wind_speed, &moves, &turns) &&
           (moves > 0 || turns > 0);
}
