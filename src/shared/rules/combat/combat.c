#include "combat.h"
#include "combat_internal.h"
#include "combat_tables.h"
#include "battle/random.h"

#include <stdio.h>
#include <string.h>

static unsigned hit_table_index(const struct ShipView *shooter,
                                unsigned range, unsigned side)
{
    unsigned guns = shooter->fire.guns[side];
    unsigned index;

    if (range < 3)
        guns += shooter->fire.carronades[side];
    index = guns == 0 ? 0 : (guns - 1) / 3;
    if (index >= COMBAT_HIT_INDEX_COUNT)
        index = COMBAT_HIT_INDEX_COUNT - 1;
    return index;
}

static int base_hit_table_value(unsigned index, unsigned range, int rake)
{
    return rake
        ? combat_rake_hit_table[index][range - 1]
        : combat_hit_table[index][range - 1];
}

int combat_can_reload(const struct ShipView *ship, unsigned side)
{
    return ship != NULL && side < 2 && !ship->fire.struck &&
           ship->fire.crew[2] > 0 && !ship->fire.loaded[side] &&
           (ship->fire.guns[side] > 0 ||
            ship->fire.carronades[side] > 0);
}

void combat_update_status(struct ShipView *ship)
{
    if (ship == NULL || ship->fire.max_hull == 0)
        return;
    snprintf(ship->combat_status, sizeof(ship->combat_status),
             "Hull %u/%u; crew %u/%u/%u",
             ship->fire.hull, ship->fire.max_hull, ship->fire.crew[0],
             ship->fire.crew[1], ship->fire.crew[2]);
}

int combat_base_hit_modifier(const struct ShipView *from,
                             const struct ShipView *target,
                             int *modifier)
{
    int range;
    int side;
    unsigned index;
    int rake;

    if (from == NULL || target == NULL || modifier == NULL)
        return 0;
    range = combat_range_between(from, target);
    if (range < 1 || range > COMBAT_MAX_SHOT_RANGE)
        return 0;
    side = combat_guns_bear(from, target);
    if (side < 0)
        return 0;
    index = hit_table_index(from, (unsigned)range, (unsigned)side);
    rake = combat_is_raking(from, target);
    *modifier = base_hit_table_value(index, (unsigned)range, rake);
    return 1;
}

int combat_apply_fire(struct BattleView *battle, size_t shooter,
                      const struct FireOpportunity *opportunity,
                      enum FireAim aim, char *message, size_t capacity)
{
    struct ShipView *from;
    struct ShipView *target;
    struct CombatDamage damage;
    unsigned index;
    unsigned roll = 0;
    int hit;
    int rake;
    int stern_rake = 0;
    int target_side_value;
    unsigned wind_class;
    size_t i;
    const char *shot_name;
    const char *fire_mode;
    int hit_modifier;

    if (battle == NULL || opportunity == NULL || message == NULL ||
        shooter >= battle->ship_count ||
        opportunity->target >= battle->ship_count ||
        shooter == opportunity->target ||
        aim <= FIRE_HOLD || aim > FIRE_RIGGING ||
        opportunity->side > 1 || opportunity->shot < SHOT_GRAPE ||
        opportunity->shot > SHOT_DOUBLE ||
        opportunity->range < 1 ||
        opportunity->range > COMBAT_MAX_SHOT_RANGE ||
        battle->wind_speed > 6)
        return 0;
    from = &battle->ships[shooter];
    target = &battle->ships[opportunity->target];
    if (!from->fire.loaded[opportunity->side] ||
        from->fire.load[opportunity->side] != opportunity->shot)
        return 0;
    if (target->fire.struck || from->fire.struck || from->fire.crew[2] == 0 ||
        combat_range_between(from, target) != (int)opportunity->range ||
        combat_guns_bear(from, target) != (int)opportunity->side ||
        opportunity->range >
            (unsigned)combat_shot_range[opportunity->shot] ||
        (from->fire.guns[opportunity->side] == 0 &&
         opportunity->range >= 3) ||
        (aim == FIRE_HULL && !opportunity->choose_aim))
        return 0;

    index = hit_table_index(from, opportunity->range, opportunity->side);

    rake = combat_is_raking(from, target);
    {
        int temp = combat_angle((int)target->y - (int)from->y,
                                (int)from->x - (int)target->x) -
                   (int)combat_heading_direction(target->heading) + 1;
        while (temp < 1)
            temp += 8;
        while (temp > 8)
            temp -= 8;
        stern_rake = temp > 4 && temp < 6;
    }
    hit = base_hit_table_value(index, opportunity->range, rake);
    if (rake && stern_rake)
        ++hit;
    if (from->fire.quality == 0 || from->fire.quality > 5)
        return 0;
    hit += combat_quality_hit[index][from->fire.quality - 1];
    for (i = 0; i < 3 && !from->fire.captured; ++i) {
        if (from->fire.crew[i] == 0)
            hit -= index <= 5 ? 1 : 2;
    }
    if (from->fire.initial_load[opportunity->side])
        hit += index <= 3 ? 1 : 2;
    if (from->fire.captured)
        hit -= index <= 1 ? 1 : 2;
    hit += combat_ammo_hit[index][opportunity->shot - 1];
    wind_class = from->movement.ship_class;
    if (wind_class < 1 || wind_class > 6)
        return 0;
    if ((wind_class >= 5 || wind_class == 1) && battle->wind_speed == 5)
        --hit;
    if (battle->wind_speed == 6 && wind_class == 4)
        hit -= 2;
    if (battle->wind_speed == 6 && wind_class <= 3)
        --hit;
    hit_modifier = hit;

    if (hit >= 0) {
        roll = battle_roll_d6(&battle->random_state);
        if (opportunity->shot != SHOT_GRAPE && hit > 10)
            hit = 10;
        target_side_value = combat_target_side(from, target);
        combat_apply_hits(target, aim, opportunity->shot, hit, roll,
                          target_side_value, &damage);
    } else {
        memset(&damage, 0, sizeof(damage));
    }
    from->fire.loaded[opportunity->side] = 0;
    from->fire.load[opportunity->side] = SHOT_EMPTY;
    from->fire.initial_load[opportunity->side] = 0;
    combat_update_status(target);
    if (target->fire.struck)
        target->bow_symbol = '!';
    switch (opportunity->shot) {
    case SHOT_GRAPE: shot_name = "grape shot"; break;
    case SHOT_CHAIN: shot_name = "chain shot"; break;
    case SHOT_ROUND: shot_name = "round shot"; break;
    case SHOT_DOUBLE: shot_name = "double shot"; break;
    default: shot_name = "unknown shot"; break;
    }
    fire_mode = rake
        ? (stern_rake ? "STERN RAKE+1" : "RAKE")
        : "NORMAL";
    if (hit >= 0) {
        snprintf(message, capacity,
                 "FIRE %c%c %s>%c%c %s R%u %s hit %d roll %u "
                 "aim %c H%d G%d C%d R%d",
                 from->bow_symbol, from->stern_symbol,
                 opportunity->side == 0 ? "port" : "stbd",
                 target->bow_symbol, target->stern_symbol, shot_name,
                 opportunity->range, fire_mode, hit_modifier, roll,
                 aim == FIRE_HULL ? 'h' : 'r', damage.hull, damage.guns,
                 damage.crew, damage.rigging);
    } else {
        snprintf(message, capacity,
                 "MISS %c%c %s>%c%c %s R%u %s hit %d aim %c",
                 from->bow_symbol, from->stern_symbol,
                 opportunity->side == 0 ? "port" : "stbd",
                 target->bow_symbol, target->stern_symbol, shot_name,
                 opportunity->range, fire_mode, hit_modifier,
                 aim == FIRE_HULL ? 'h' : 'r');
    }
    return 1;
}
