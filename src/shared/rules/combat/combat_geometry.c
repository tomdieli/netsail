#include "combat_internal.h"
#include "combat_tables.h"
#include "battle/geometry.h"

unsigned combat_heading_direction(enum Heading heading)
{
    return (unsigned)heading + 1U;
}

int combat_angle(int dy, int dx)
/**
 * Calculate the angle between two points.
 * @param dy The difference in y-coordinates.
 * @param dx The difference in x-coordinates.
 * @return An integer representing the angle in compass directions (1-8).
 */
{
    int i;
    int abs_dy = dy < 0 ? -dy : dy;
    int abs_dx = dx < 0 ? -dx : dx;

    if (dx >= 0 && dy > 0)
        i = 0;
    else if (dy <= 0 && dx > 0)
        i = 2;
    else if (dx <= 0 && dy < 0)
        i = 4;
    else
        i = 6;

    if ((i == 0 || i == 4) && abs_dx * 12 > abs_dy * 5) {
        ++i;
        if (abs_dx * 5 > abs_dy * 12)
            ++i;
    } else if ((i == 2 || i == 6) && abs_dy * 12 > abs_dx * 5) {
        ++i;
        if (abs_dy * 5 > abs_dx * 12)
            ++i;
    }
    return i % 8 + 1;
}

int combat_range_between(const struct ShipView *from,
                         const struct ShipView *to)
{
    return battle_range_between(from, to);
}

int combat_range(const struct ShipView *from, const struct ShipView *to)
{
    if (from == NULL || to == NULL)
        return -1;
    return combat_range_between(from, to);
}

int combat_in_boarding_range(const struct BattleView *battle,
                             size_t from, size_t to)
{
    int range;

    if (battle == NULL || from >= battle->ship_count ||
        to >= battle->ship_count || from == to)
        return 0;
    range = combat_range_between(&battle->ships[from], &battle->ships[to]);
    return range >= 0 && range <= 1;
}

int combat_has_boarding_target(const struct BattleView *battle, size_t from)
{
    size_t to;

    if (battle == NULL || from >= battle->ship_count)
        return 0;
    for (to = 0; to < battle->ship_count; ++to) {
        if (combat_in_boarding_range(battle, from, to))
            return 1;
    }
    return 0;
}

const char *combat_relative_bearing(const struct ShipView *from,
                                    const struct ShipView *to)
{
    int dx;
    int dy;
    int abs_dx;
    int abs_dy;
    int bearing;
    int relative;

    if (from == NULL || to == NULL ||
        (unsigned)from->heading > HEADING_NW)
        return "unknown bearing";
    dx = (int)to->x - (int)from->x;
    dy = (int)to->y - (int)from->y;
    if (dx == 0 && dy == 0)
        return "same position";
    abs_dx = dx < 0 ? -dx : dx;
    abs_dy = dy < 0 ? -dy : dy;

    if (abs_dx > 2 * abs_dy)
        bearing = dx > 0 ? HEADING_E : HEADING_W;
    else if (abs_dy > 2 * abs_dx)
        bearing = dy > 0 ? HEADING_S : HEADING_N;
    else if (dx > 0)
        bearing = dy > 0 ? HEADING_SE : HEADING_NE;
    else
        bearing = dy > 0 ? HEADING_SW : HEADING_NW;

    relative = (bearing + 8 - (int)from->heading) % 8;
    return combat_bearings[relative];
}
