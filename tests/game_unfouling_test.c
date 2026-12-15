#include "battle/contacts.h"
#include "game_session.h"
#include "game_turn.h"
#include "game_unfouling.h"

#include <assert.h>
#include <string.h>

static void initialize_ships(struct ShipView ships[2])
{
    memset(ships, 0, 2 * sizeof(*ships));
    ships[0].heading = HEADING_E;
    ships[1].heading = HEADING_W;
}

int main(void)
{
    static const uint32_t owners[] = {0, 1};
    struct ShipView ships[2];
    struct GameTurn turn;
    struct GameSession *session;
    struct GameUnfoulingOrders *orders;
    uint32_t random_state = 3;
    char error[128];

    session = game_session_create(2, 2, owners, error, sizeof(error));
    assert(session != NULL);
    orders = game_unfouling_orders_create(2);
    assert(orders != NULL);
    initialize_ships(ships);

    assert(game_turn_init(&turn, 2));
    assert(game_unfouling_orders_begin(orders, &turn, ships, 2));
    assert(turn.unfouling_orders_expected == 0);
    assert(game_unfouling_orders_resolve(orders, &turn, ships, 2,
                                         &random_state));
    assert(turn.phase == GAME_PHASE_MOVEMENT_NOTATION);

    initialize_ships(ships);
    assert(battle_foul_ships(ships, 2, 0, 1));
    assert(game_turn_init(&turn, 2));
    assert(game_unfouling_orders_begin(orders, &turn, ships, 2));
    assert(game_unfouling_order_submit(orders, &turn, ships, 2, session,
                                       0, 0, 1, 0));
    assert(game_unfouling_order_submit(orders, &turn, ships, 2, session,
                                       1, 1, 0, 0));
    assert(!game_unfouling_orders_resolve(orders, &turn, ships, 2, NULL));
    assert(turn.phase == GAME_PHASE_UNFOULING);
    assert(game_unfouling_orders_resolve(orders, &turn, ships, 2,
                                         &random_state));
    assert(battle_ships_are_fouled(ships, 2, 0, 1));

    initialize_ships(ships);
    assert(battle_foul_ships(ships, 2, 0, 1));
    assert(game_turn_init(&turn, 2));
    assert(game_unfouling_orders_begin(orders, &turn, ships, 2));
    assert(turn.unfouling_orders_expected == 2);
    assert(game_unfouling_order_required(orders, 0, 1));
    assert(game_unfouling_order_required(orders, 1, 0));
    assert(!game_turn_advance(&turn));
    assert(game_unfouling_order_submit(orders, &turn, ships, 2, session,
                                       0, 0, 1, 1));
    assert(!game_unfouling_order_submit(orders, &turn, ships, 2, session,
                                        0, 0, 1, 1));
    assert(!game_unfouling_orders_resolve(orders, &turn, ships, 2,
                                          &random_state));
    assert(game_unfouling_order_submit(orders, &turn, ships, 2, session,
                                       1, 1, 0, 1));
    assert(game_unfouling_orders_resolve(orders, &turn, ships, 2,
                                         &random_state));
    assert(turn.phase == GAME_PHASE_MOVEMENT_NOTATION);
    assert(!battle_ships_are_fouled(ships, 2, 0, 1));

    game_unfouling_orders_destroy(orders);
    game_session_destroy(session);
    return 0;
}
