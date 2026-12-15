#ifndef NETSAIL_GAME_UNFOULING_H
#define NETSAIL_GAME_UNFOULING_H

#include "game_turn.h"
#include "battle/view.h"
#include "game_session.h"

#include <stddef.h>
#include <stdint.h>

struct GameUnfoulingOrders;

struct GameUnfoulingOrders *game_unfouling_orders_create(size_t ship_count);
void game_unfouling_orders_destroy(struct GameUnfoulingOrders *orders);
int game_unfouling_orders_begin(struct GameUnfoulingOrders *orders,
                                struct GameTurn *turn,
                                const struct ShipView ships[],
                                size_t ship_count);
int game_unfouling_order_submit(struct GameUnfoulingOrders *orders,
                                struct GameTurn *turn,
                                const struct ShipView ships[],
                                size_t ship_count,
                                const struct GameSession *session,
                                uint32_t player_id, size_t ship_index,
                                size_t target_index, int attempt);
int game_unfouling_order_required(
    const struct GameUnfoulingOrders *orders,
    size_t ship_index, size_t target_index);
int game_unfouling_orders_resolve(
    struct GameUnfoulingOrders *orders, struct GameTurn *turn,
    struct ShipView ships[], size_t ship_count, uint32_t *random_state);

#endif
