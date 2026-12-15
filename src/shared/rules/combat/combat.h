#ifndef COMBAT_H
#define COMBAT_H

#include "battle/view.h"

#include <stddef.h>

enum FireAim {
    FIRE_HOLD,
    FIRE_HULL,
    FIRE_RIGGING
};

struct FireOpportunity {
    size_t target;
    unsigned range;
    unsigned side;
    enum ShotType shot;
    int choose_aim;
};

int combat_find_opportunity(const struct BattleView *battle,
                            size_t shooter, unsigned side,
                            struct FireOpportunity *opportunity,
                            char *reason, size_t reason_capacity);
int combat_find_opportunity_for_player(
    const struct BattleView *battle, size_t shooter, unsigned side,
    const uint32_t ship_owners[], uint32_t player_id,
    struct FireOpportunity *opportunity,
    char *reason, size_t reason_capacity);
int combat_is_raking(const struct ShipView *from, const struct ShipView *to);
int combat_range(const struct ShipView *from, const struct ShipView *to);
int combat_can_reload(const struct ShipView *ship, unsigned side);
int combat_base_hit_modifier(const struct ShipView *from,
                             const struct ShipView *target,
                             int *modifier);
int combat_in_boarding_range(const struct BattleView *battle,
                             size_t from, size_t to);
int combat_has_boarding_target(const struct BattleView *battle, size_t from);
const char *combat_relative_bearing(const struct ShipView *from,
                                    const struct ShipView *to);
int combat_apply_fire(struct BattleView *battle, size_t shooter,
                      const struct FireOpportunity *opportunity,
                      enum FireAim aim, char *message, size_t capacity);
void combat_update_status(struct ShipView *ship);

#endif
