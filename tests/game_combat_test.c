#include "game_combat.h"
#include "game_session.h"

#include "rules/combat/combat.h"

#include <assert.h>
#include <string.h>

static void initialize_ship(struct ShipView *ship, const char *name,
                            enum Heading heading, unsigned x, unsigned y)
{
    memset(ship, 0, sizeof(*ship));
    ship->name = name;
    ship->country = name;
    ship->bow_symbol = name[0];
    ship->heading = heading;
    ship->x = x;
    ship->y = y;
    ship->movement.ship_class = 3;
    ship->fire.quality = 5;
    ship->fire.hull = 12;
    ship->fire.max_hull = 12;
    ship->fire.crew[0] = 5;
    ship->fire.crew[1] = 4;
    ship->fire.crew[2] = 3;
    ship->fire.guns[0] = 24;
    ship->fire.guns[1] = 24;
    ship->fire.load[0] = SHOT_ROUND;
    ship->fire.load[1] = SHOT_ROUND;
    ship->fire.loaded[0] = 1;
    ship->fire.loaded[1] = 1;
    ship->fire.initial_load[0] = 1;
    ship->fire.rigging[0] = 4;
    ship->fire.rigging[1] = 4;
    ship->fire.rigging[2] = 4;
    ship->fire.rigging[3] = 4;
}

int main(void)
{
    static const uint32_t owners[] = {0, 1};
    struct ShipView ships[2];
    struct BattleView battle;
    struct GameTurn turn;
    struct GameSession *session;
    struct GameCombatOrders *orders;
    char error[128];

    initialize_ship(&ships[0], "Ranger", HEADING_E, 48, 50);
    initialize_ship(&ships[1], "Drake", HEADING_N, 47, 46);
    ships[1].fire.loaded[0] = 0;
    ships[1].fire.guns[0] = 0;
    memset(&battle, 0, sizeof(battle));
    battle.ships = ships;
    battle.ship_count = 2;
    battle.wind_speed = 3;
    battle.random_state = 1;
    session = game_session_create(2, 2, owners, error, sizeof(error));
    assert(session != NULL);
    orders = game_combat_orders_create(2);
    assert(orders != NULL);
    assert(game_turn_init(&turn, 2));
    turn.phase = GAME_PHASE_COMBAT;

    assert(game_combat_orders_begin(orders, &turn, &battle, session));
    assert(game_combat_order_required(orders, 0, 0));
    assert(!game_combat_order_required(orders, 0, 1));
    assert(!game_combat_order_required(orders, 1, 0));
    assert(game_combat_order_submit(orders, &turn, &battle, session,
                                   0, 0, 0, 1, 'r', error, sizeof(error)));
    assert(game_combat_orders_resolve(orders, &turn, &battle, session,
                                      NULL, NULL));
    assert(!ships[0].fire.loaded[0]);
    assert(ships[0].fire.load[0] == SHOT_EMPTY);

    initialize_ship(&ships[0], "Ranger", HEADING_E, 48, 50);
    initialize_ship(&ships[1], "Drake", HEADING_N, 47, 46);
    ships[1].fire.loaded[0] = 0;
    ships[1].fire.guns[0] = 0;
    ships[0].fire.loaded[0] = 0;
    ships[0].fire.load[0] = SHOT_EMPTY;
    assert(game_combat_orders_begin(orders, &turn, &battle, session));
    assert(game_combat_order_required(orders, 0, 0));
    assert(!game_combat_reload_order_submit(
        orders, &turn, &battle, session, 1, 0, 0, SHOT_DOUBLE,
        error, sizeof(error)));
    assert(game_combat_reload_order_submit(
        orders, &turn, &battle, session, 0, 0, 0, SHOT_DOUBLE,
        error, sizeof(error)));
    assert(game_combat_orders_resolve(orders, &turn, &battle, session,
                                      NULL, NULL));
    assert(ships[0].fire.loaded[0]);
    assert(ships[0].fire.load[0] == SHOT_DOUBLE);

    initialize_ship(&ships[0], "Ranger", HEADING_E, 48, 50);
    initialize_ship(&ships[1], "Drake", HEADING_N, 47, 46);
    ships[0].fire.loaded[0] = 0;
    ships[0].fire.load[0] = SHOT_EMPTY;
    ships[1].fire.guns[0] = 0;
    assert(game_combat_orders_begin(orders, &turn, &battle, session));
    assert(game_combat_order_submit(orders, &turn, &battle, session,
                                   0, 0, 0, 0, 'n', error, sizeof(error)));
    assert(game_combat_orders_resolve(orders, &turn, &battle, session,
                                      NULL, NULL));
    assert(!ships[0].fire.loaded[0]);

    ships[0].fire.loaded[0] = 0;
    ships[0].fire.guns[0] = 0;
    ships[0].fire.guns[1] = 0;
    ships[1].fire.guns[1] = 0;
    assert(game_combat_orders_begin(orders, &turn, &battle, session));
    assert(!game_combat_order_required(orders, 0, 0));
    assert(game_combat_orders_resolve(orders, &turn, &battle, session,
                                      NULL, NULL));

    game_combat_orders_destroy(orders);
    game_session_destroy(session);

    {
        static const uint32_t three_ship_owners[] = {0, 0, 1};
        struct ShipView three_ships[3];
        struct BattleView three_ship_battle;
        struct FireOpportunity opportunity;

        initialize_ship(&three_ships[0], "Ranger", HEADING_E, 48, 50);
        initialize_ship(&three_ships[1], "Allied", HEADING_N, 47, 46);
        initialize_ship(&three_ships[2], "Drake", HEADING_N, 46, 46);
        memset(&three_ship_battle, 0, sizeof(three_ship_battle));
        three_ship_battle.ships = three_ships;
        three_ship_battle.ship_count = 3;
        three_ship_battle.wind_speed = 3;
        session = game_session_create(3, 2, three_ship_owners,
                                      error, sizeof(error));
        assert(session != NULL);
        assert(combat_find_opportunity_for_player(
            &three_ship_battle, 0, 0, three_ship_owners, 0,
            &opportunity, error, sizeof(error)));
        assert(opportunity.target == 2);
        game_session_destroy(session);
    }
    return 0;
}
