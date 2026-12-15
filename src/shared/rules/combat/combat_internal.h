#ifndef COMBAT_INTERNAL_H
#define COMBAT_INTERNAL_H

#include "combat.h"

struct CombatDamage {
    int hull;
    int guns;
    int crew;
    int rigging;
};

unsigned combat_heading_direction(enum Heading heading);
int combat_angle(int dr, int dc);
int combat_range_between(const struct ShipView *from,
                         const struct ShipView *to);
int combat_guns_bear(const struct ShipView *from,
                     const struct ShipView *to);
int combat_target_side(const struct ShipView *from,
                       const struct ShipView *target);
void combat_apply_hits(struct ShipView *target, int shootat, int shot,
                       int hit, unsigned roll, int target_side_value,
                       struct CombatDamage *damage);

#endif
