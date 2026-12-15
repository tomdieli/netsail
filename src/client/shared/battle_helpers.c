#include "battle_helpers.h"

#include <stdint.h>
#include <string.h>

size_t battle_active_ship_index(const struct BattleView *battle)
{
    size_t i;

    if (battle == NULL)
        return 0;
    if (battle->has_active_ship)
        return battle->active_ship_index < battle->ship_count
                   ? battle->active_ship_index : battle->ship_count;
    for (i = 0; i < battle->ship_count; ++i) {
        if (strcmp(battle->ships[i].country, battle->active_country) == 0)
            return i;
    }
    return battle->ship_count;
}

const char *battle_ship_name(const struct BattleView *battle,
                             uint32_t target)
{
    if (battle == NULL || target >= battle->ship_count)
        return "unknown ship";
    return battle->ships[target].name;
}

const char *battle_heading_name(enum Heading heading)
{
    static const char *const names[] = {
        "N", "NE", "E", "SE", "S", "SW", "W", "NW"
    };

    if ((unsigned)heading > HEADING_NW)
        return "unknown";
    return names[heading];
}
