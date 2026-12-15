#ifndef BATTLE_CONTACTS_H
#define BATTLE_CONTACTS_H

#include "view.h"

#include <stddef.h>
#include <stdint.h>

int battle_ships_are_fouled(const struct ShipView ships[], size_t ship_count,
                            size_t first, size_t second);
int battle_ships_are_grappled(const struct ShipView ships[], size_t ship_count,
                              size_t first, size_t second);
int battle_ship_is_fouled(const struct ShipView *ship);
int battle_ship_is_grappled(const struct ShipView *ship);
int battle_ship_is_snagged(const struct ShipView *ship);
int battle_foul_ships(struct ShipView ships[], size_t ship_count,
                      size_t first, size_t second);
int battle_unfoul_ships(struct ShipView ships[], size_t ship_count,
                        size_t first, size_t second);
int battle_grapple_ships(struct ShipView ships[], size_t ship_count,
                         size_t first, size_t second);
int battle_ungrapple_ships(struct ShipView ships[], size_t ship_count,
                           size_t first, size_t second);

#endif
