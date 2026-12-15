#ifndef NETSAIL_GAME_MOVEMENT_H
#define NETSAIL_GAME_MOVEMENT_H

#include "game_turn.h"
#include "battle/view.h"
#include "game_session.h"

#include <stddef.h>

struct GameMovementOrders;

struct GameMovementOrders *game_movement_orders_create(size_t ship_count);
void game_movement_orders_destroy(struct GameMovementOrders *orders);
int game_movement_orders_begin(struct GameMovementOrders *orders,
                               struct GameTurn *turn,
                               struct ShipView *ships, size_t ship_count,
                               enum Heading wind_from,
                               unsigned wind_speed,
                               uint32_t *random_state);
int game_movement_order_required(
    const struct GameMovementOrders *orders, size_t ship_index);
int game_movement_order_submit(struct GameMovementOrders *orders,
                               struct GameTurn *turn, size_t ship_index,
                               const struct GameSession *session,
                               uint32_t player_id,
                               const char *notation,
                               char *error, size_t error_capacity);
int game_movement_orders_resolve(struct GameMovementOrders *orders,
                                 struct GameTurn *turn);

#endif
