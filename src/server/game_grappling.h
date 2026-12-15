#ifndef NETSAIL_GAME_GRAPPLING_H
#define NETSAIL_GAME_GRAPPLING_H

#include "game_session.h"
#include "game_turn.h"
#include "battle/view.h"

#include <stddef.h>
#include <stdint.h>

struct GameGrapplingOrders;
typedef int (*GameGrapplingReport)(uint32_t turn, const char *report,
                                   void *context);

struct GameGrapplingOrders *game_grappling_orders_create(size_t ship_count);
void game_grappling_orders_destroy(struct GameGrapplingOrders *orders);
int game_grappling_orders_begin(struct GameGrapplingOrders *orders,
                                const struct GameTurn *turn,
                                const struct BattleView *battle);
int game_grappling_order_required(const struct GameGrapplingOrders *orders,
                                  size_t ship_index, size_t target_index);
int game_grappling_order_is_grapple(const struct GameGrapplingOrders *orders,
                                    size_t ship_index, size_t target_index);
int game_grappling_order_submit(struct GameGrapplingOrders *orders,
                                const struct GameTurn *turn,
                                const struct BattleView *battle,
                                const struct GameSession *session,
                                uint32_t player_id, size_t ship_index,
                                size_t target_index, int attempt,
                                char *error, size_t error_capacity);
int game_grappling_orders_resolve(
    struct GameGrapplingOrders *orders, struct GameTurn *turn,
    struct BattleView *battle, const struct GameSession *session,
    GameGrapplingReport report, void *report_context);

#endif
