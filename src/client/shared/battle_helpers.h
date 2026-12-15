#ifndef BATTLE_HELPERS_H
#define BATTLE_HELPERS_H

#include "battle/view.h"

#include <stddef.h>
#include <stdint.h>

size_t battle_active_ship_index(const struct BattleView *battle);
const char *battle_ship_name(const struct BattleView *battle,
                             uint32_t target);
const char *battle_heading_name(enum Heading heading);

#endif
