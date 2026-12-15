#ifndef NETSAIL_GAME_COMBAT_H
#define NETSAIL_GAME_COMBAT_H

#include "game_turn.h"
#include "game_session.h"
#include "battle/view.h"

#include <stddef.h>
#include <stdint.h>

struct GameCombatOrders;
typedef int (*GameCombatReport)(uint32_t turn, const char *report,
                                void *context);

struct GameCombatOrders *game_combat_orders_create(size_t ship_count);
void game_combat_orders_destroy(struct GameCombatOrders *orders);
int game_combat_orders_begin(struct GameCombatOrders *orders,
                             const struct GameTurn *turn,
                             const struct BattleView *battle,
                             const struct GameSession *session);
int game_combat_order_required(const struct GameCombatOrders *orders,
                               size_t ship_index, unsigned side);
int game_combat_order_submit(struct GameCombatOrders *orders,
                             const struct GameTurn *turn,
                             const struct BattleView *battle,
                             const struct GameSession *session,
                             uint32_t player_id, size_t ship_index,
                             unsigned side, int fire, char aim,
                             char *error, size_t error_capacity);
int game_combat_reload_order_submit(
    struct GameCombatOrders *orders, const struct GameTurn *turn,
    const struct BattleView *battle, const struct GameSession *session,
    uint32_t player_id, size_t ship_index, unsigned side, enum ShotType ammo,
    char *error, size_t error_capacity);
int game_combat_orders_resolve(struct GameCombatOrders *orders,
                               const struct GameTurn *turn,
                               struct BattleView *battle,
                               const struct GameSession *session,
                               GameCombatReport report,
                               void *report_context);

#endif
