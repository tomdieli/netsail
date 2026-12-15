#include "game_grappling.h"
#include "game_session.h"

#include "battle/contacts.h"

#include <assert.h>
#include <string.h>

static void initialize_ship(struct ShipView *ship, const char *name,
                            const char *country, unsigned x, unsigned y)
{
    memset(ship, 0, sizeof(*ship));
    ship->name = name;
    ship->country = country;
    ship->bow_symbol = name[0];
    ship->heading = HEADING_E;
    ship->x = x;
    ship->y = y;
    ship->movement.ship_class = 3;
}

int main(void)
{
    static const uint32_t owners[] = {0, 1, 1};
    struct ShipView ships[3];
    struct BattleView battle;
    struct GameTurn turn;
    struct GameSession *session;
    struct GameGrapplingOrders *orders;
    char error[128];

    initialize_ship(&ships[0], "Ranger", "British", 20, 20);
    initialize_ship(&ships[1], "Drake", "French", 21, 20);
    initialize_ship(&ships[2], "Distant", "French", 60, 60);
    memset(&battle, 0, sizeof(battle));
    battle.ships = ships;
    battle.ship_count = 3;
    battle.random_state = 1;
    session = game_session_create(3, 2, owners, error, sizeof(error));
    assert(session != NULL);
    orders = game_grappling_orders_create(3);
    assert(orders != NULL);
    assert(game_turn_init(&turn, 1));
    turn.phase = GAME_PHASE_GRAPPLING;

    assert(game_grappling_orders_begin(orders, &turn, &battle));
    assert(game_grappling_order_required(orders, 0, 1));
    assert(game_grappling_order_required(orders, 1, 0));
    assert(!game_grappling_order_required(orders, 0, 2));
    assert(game_grappling_order_is_grapple(orders, 0, 1));
    assert(!game_grappling_order_submit(
        orders, &turn, &battle, session, 1, 0, 1, 1,
        error, sizeof(error)));
    assert(game_grappling_order_submit(
        orders, &turn, &battle, session, 0, 0, 1, 1,
        error, sizeof(error)));
    assert(!game_grappling_order_submit(
        orders, &turn, &battle, session, 0, 0, 1, 0,
        error, sizeof(error)));
    assert(game_grappling_order_submit(
        orders, &turn, &battle, session, 1, 1, 0, 0,
        error, sizeof(error)));
    assert(game_grappling_orders_resolve(
        orders, &turn, &battle, session, NULL, NULL));
    assert(turn.phase == GAME_PHASE_COMBAT);
    assert(!battle_ships_are_grappled(ships, 3, 0, 1));

    turn.phase = GAME_PHASE_GRAPPLING;
    battle.random_state = 3;
    assert(game_grappling_orders_begin(orders, &turn, &battle));
    assert(game_grappling_order_submit(
        orders, &turn, &battle, session, 0, 0, 1, 1,
        error, sizeof(error)));
    assert(game_grappling_order_submit(
        orders, &turn, &battle, session, 1, 1, 0, 0,
        error, sizeof(error)));
    assert(game_grappling_orders_resolve(
        orders, &turn, &battle, session, NULL, NULL));
    assert(battle_ships_are_grappled(ships, 3, 0, 1));
    assert((ships[0].grappled_with[0] & (UINT64_C(1) << 1)) != 0);
    assert((ships[1].grappled_with[0] & UINT64_C(1)) != 0);

    ships[0].country = ships[1].country;
    turn.phase = GAME_PHASE_GRAPPLING;
    assert(game_grappling_orders_begin(orders, &turn, &battle));
    assert(!game_grappling_order_is_grapple(orders, 0, 1));
    assert(game_grappling_order_submit(
        orders, &turn, &battle, session, 0, 0, 1, 1,
        error, sizeof(error)));
    assert(game_grappling_order_submit(
        orders, &turn, &battle, session, 1, 1, 0, 0,
        error, sizeof(error)));
    assert(game_grappling_orders_resolve(
        orders, &turn, &battle, session, NULL, NULL));
    assert(!battle_ships_are_grappled(ships, 3, 0, 1));

    ships[1].x = 50;
    ships[1].y = 50;
    turn.phase = GAME_PHASE_GRAPPLING;
    assert(game_grappling_orders_begin(orders, &turn, &battle));
    assert(!game_grappling_order_required(orders, 0, 1));
    assert(game_grappling_orders_resolve(
        orders, &turn, &battle, session, NULL, NULL));

    game_grappling_orders_destroy(orders);
    game_session_destroy(session);
    return 0;
}
