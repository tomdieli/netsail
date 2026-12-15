#include "combat_internal.h"
#include "combat_tables.h"

#include <stdio.h>

enum {
    SIDE_LEFT = 0,
    SIDE_RIGHT = 1
};

int combat_guns_bear(const struct ShipView *from, const struct ShipView *to)
/**
 * Determine the bearing of the guns on a ship relative to another ship.
 * @param from The ship firing the guns.
 * @param to The target ship.
 * @return The bearing of the guns (1-8) or -1 if invalid.
 * 
 * For example, if the guns on a from ship heading east are firing at a target ship to the norththe bearing would be 2 (northeast).
 * If in a 
 */
{
    int dy = (int)from->y - (int)to->y;
    int dx = (int)to->x - (int)from->x;
    int dir = (int)combat_heading_direction(from->heading);
    int i;

    if ((unsigned)from->heading > HEADING_NW ||
        (unsigned)to->heading > HEADING_NW)
        return -1;
    for (i = 2; i > 0; --i) {
        int bearing = combat_angle(dy, dx);
        bearing = (bearing - dir + 8) % 8 + 1;

        if (bearing >= 2 && bearing <= 4)
            return 1;
        if (bearing >= 6 && bearing <= 7)
            return 0;
        dy += combat_direction_dr[combat_heading_direction(to->heading)];
        dx += combat_direction_dc[combat_heading_direction(to->heading)];
    }
    return -1;
}

int combat_is_raking(const struct ShipView *from, const struct ShipView *to)
{
    return from != NULL && to != NULL &&
           combat_guns_bear(from, to) >= 0 &&
           combat_guns_bear(to, from) < 0;
}

int combat_target_side(const struct ShipView *from,
                       const struct ShipView *target)
{
    int dr = (int)from->y - (int)target->y;
    int dc = (int)target->x - (int)from->x;
    int bearing = combat_angle(dr, dc);

    bearing = (bearing + 4 -
               (int)combat_heading_direction(target->heading) - 1) % 8 + 1;
    if (bearing < 1)
        bearing += 8;
    return bearing < 5 ? SIDE_RIGHT : SIDE_LEFT;
}

static size_t closest_target(const struct BattleView *battle, size_t shooter,
                             unsigned side, const uint32_t ship_owners[],
                             uint32_t player_id)
{
    size_t closest = battle->ship_count;
    unsigned closest_range = (unsigned)-1;
    size_t i;

    for (i = 0; i < battle->ship_count; ++i) {
        int distance;

        if (i == shooter ||
            (ship_owners != NULL && ship_owners[i] == player_id) ||
            (unsigned)battle->ships[i].heading > HEADING_NW ||
            combat_guns_bear(&battle->ships[shooter], &battle->ships[i]) !=
                (int)side)
            continue;
        distance = combat_range_between(&battle->ships[shooter],
                                        &battle->ships[i]);
        if (distance >= 0 && (unsigned)distance < closest_range) {
            closest = i;
            closest_range = (unsigned)distance;
        }
    }
    return closest;
}

static void set_reason(char *reason, size_t capacity, const char *text)
{
    if (reason != NULL && capacity > 0)
        snprintf(reason, capacity, "%s", text);
}

static int find_opportunity(const struct BattleView *battle,
                            size_t shooter, unsigned side,
                            const uint32_t ship_owners[], uint32_t player_id,
                            struct FireOpportunity *opportunity,
                            char *reason, size_t reason_capacity)
{
    const struct ShipView *ship;
    size_t target;
    unsigned guns;
    int distance;

    if (battle == NULL || opportunity == NULL || shooter >= battle->ship_count ||
        side > 1) {
        set_reason(reason, reason_capacity, "invalid firing request");
        return 0;
    }
    ship = &battle->ships[shooter];
    if (ship->fire.struck || ship->fire.crew[2] == 0) {
        set_reason(reason, reason_capacity, "ship cannot fire");
        return 0;
    }
    guns = ship->fire.guns[side] + ship->fire.carronades[side];
    if (ship->fire.load[side] < SHOT_GRAPE ||
        ship->fire.load[side] > SHOT_DOUBLE ||
        guns == 0 || !ship->fire.loaded[side]) {
        set_reason(reason, reason_capacity, "broadside is not loaded");
        return 0;
    }
    target = closest_target(battle, shooter, side, ship_owners, player_id);
    if (target == battle->ship_count) {
        set_reason(reason, reason_capacity, "no ship is in this broadside");
        return 0;
    }
    if (battle->ships[target].fire.struck) {
        set_reason(reason, reason_capacity, "closest ship has struck");
        return 0;
    }
    distance = combat_range_between(ship, &battle->ships[target]);
    if (distance < 1 ||
        distance > combat_shot_range[ship->fire.load[side]] ||
        (ship->fire.guns[side] == 0 && distance >= 3)) {
        set_reason(reason, reason_capacity, "target is out of range");
        return 0;
    }

    opportunity->target = target;
    opportunity->range = (unsigned)distance;
    opportunity->side = side;
    opportunity->shot = ship->fire.load[side];
    opportunity->choose_aim =
        opportunity->shot > SHOT_CHAIN && distance < 6;
    if (reason != NULL && reason_capacity > 0)
        reason[0] = '\0';
    return 1;
}

int combat_find_opportunity(const struct BattleView *battle,
                            size_t shooter, unsigned side,
                            struct FireOpportunity *opportunity,
                            char *reason, size_t reason_capacity)
{
    return find_opportunity(battle, shooter, side, NULL, 0, opportunity,
                            reason, reason_capacity);
}

int combat_find_opportunity_for_player(
    const struct BattleView *battle, size_t shooter, unsigned side,
    const uint32_t ship_owners[], uint32_t player_id,
    struct FireOpportunity *opportunity,
    char *reason, size_t reason_capacity)
{
    if (ship_owners == NULL) {
        set_reason(reason, reason_capacity, "invalid ship ownership");
        return 0;
    }
    return find_opportunity(battle, shooter, side, ship_owners, player_id,
                            opportunity, reason, reason_capacity);
}
