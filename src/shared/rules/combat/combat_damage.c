#include "combat_internal.h"
#include "combat_tables.h"

#include <string.h>

void combat_apply_hits(struct ShipView *target, int shootat, int shot,
                       int hit, unsigned roll, int target_side_value,
                       struct CombatDamage *damage)
{
    int crew_hits;
    int displayed_crew_hits;
    int rigging_hits;
    int gun_hits;
    int hull_hits;
    const struct CombatDamageCell *cell;
    size_t i;

    memset(damage, 0, sizeof(*damage));
    if (shot == SHOT_GRAPE) {
        damage->crew = hit;
        crew_hits = hit;
    } else {
        cell = shootat == FIRE_RIGGING
            ? &combat_rigging_damage[hit][roll - 1]
            : &combat_hull_damage[hit][roll - 1];
        damage->hull = (int)cell->hull;
        damage->guns = (int)cell->guns;
        damage->crew = (int)cell->crew;
        damage->rigging = (int)cell->rigging;
        if (shot == SHOT_CHAIN) {
            damage->guns = 0;
            damage->hull = 0;
        }
        crew_hits = damage->crew;
    }

    displayed_crew_hits = crew_hits;
    if (target->fire.captured) {
        unsigned prize_losses = (unsigned)(crew_hits + 1) / 2U;

        target->fire.prize_crew =
            prize_losses >= target->fire.prize_crew
            ? 0 : target->fire.prize_crew - prize_losses;
        crew_hits /= 2;
    }
    for (i = 0; i < 3 && crew_hits > 0; ++i) {
        unsigned taken = (unsigned)crew_hits < target->fire.crew[i]
            ? (unsigned)crew_hits : target->fire.crew[i];
        target->fire.crew[i] -= taken;
        crew_hits -= (int)taken;
    }
    damage->crew = displayed_crew_hits;

    rigging_hits = damage->rigging;
    if (target->fire.full_sails && shot != SHOT_GRAPE)
        rigging_hits *= 2;
    for (i = 0; i < 4 && rigging_hits > 0; ++i) {
        int taken;

        if (target->fire.rigging[i] < 0)
            continue;
        taken = rigging_hits < target->fire.rigging[i]
            ? rigging_hits : target->fire.rigging[i];
        target->fire.rigging[i] -= taken;
        rigging_hits -= taken;
    }

    gun_hits = damage->guns;
    {
        unsigned *carronades = &target->fire.carronades[target_side_value];
        unsigned taken = (unsigned)gun_hits < *carronades
            ? (unsigned)gun_hits : *carronades;

        *carronades -= taken;
        gun_hits -= (int)taken;
    }
    if (gun_hits > 0) {
        unsigned *guns = &target->fire.guns[target_side_value];
        unsigned taken = (unsigned)gun_hits < *guns
            ? (unsigned)gun_hits : *guns;

        *guns -= taken;
        gun_hits -= (int)taken;
    }
    if (gun_hits > 0)
        target->fire.hull = gun_hits >= (int)target->fire.hull
            ? 0 : target->fire.hull - (unsigned)gun_hits;
    hull_hits = damage->hull;
    target->fire.hull = (unsigned)hull_hits >= target->fire.hull
        ? 0 : target->fire.hull - (unsigned)hull_hits;
}
