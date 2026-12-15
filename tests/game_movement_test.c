#include "game_movement.h"
#include "game_session.h"
#include "battle/contacts.h"
#include "movement.h"

#include <assert.h>
#include <string.h>

static void initialize_ship(struct ShipView *ship, enum Heading heading,
                            unsigned x, unsigned y)
{
    memset(ship, 0, sizeof(*ship));
    ship->heading = heading;
    ship->x = x;
    ship->y = y;
    ship->movement.ship_class = 1;
    ship->movement.battle_speed = 4;
    ship->movement.full_speed = 6;
    ship->movement.turning_ability = 3;
    ship->movement.crew_can_move = 1;
}

static void test_collision_resolution(uint32_t seed, int expect_foul)
{
    struct GameTurn turn;
    struct GameSession *session;
    struct GameMovementOrders *orders;
    struct ShipView ships[2];
    static const uint32_t owners[] = {0, 1};
    uint32_t random_state = seed;
    char error[128];

    session = game_session_create(2, 2, owners, error, sizeof(error));
    assert(session != NULL);
    initialize_ship(&ships[0], HEADING_E, 10, 10);
    initialize_ship(&ships[1], HEADING_W, 12, 10);
    assert(game_turn_init(&turn, 2));
    assert(game_turn_advance(&turn));
    orders = game_movement_orders_create(2);
    assert(orders != NULL);
    assert(game_movement_orders_begin(orders, &turn, ships, 2,
                                      HEADING_N, 3, &random_state));
    assert(game_movement_order_submit(orders, &turn, 0, session, 0, "1",
                                      error, sizeof(error)));
    assert(game_movement_order_submit(orders, &turn, 1, session, 1, "1",
                                      error, sizeof(error)));
    assert(game_turn_advance(&turn));
    assert(game_movement_orders_resolve(orders, &turn));
    assert(turn.phase == GAME_PHASE_FOULING);
    assert(ships[0].x == 11 && ships[0].y == 10);
    assert(ships[1].x == 11 && ships[1].y == 9);
    assert(battle_ships_are_fouled(ships, 2, 0, 1) == expect_foul);
    assert(battle_ships_are_fouled(ships, 2, 1, 0) == expect_foul);
    assert(movement_order_required(&ships[0], HEADING_N, 3) == !expect_foul);
    assert(movement_order_required(&ships[1], HEADING_N, 3) == !expect_foul);

    game_movement_orders_destroy(orders);
    game_session_destroy(session);
}

int main(void)
{
    struct GameTurn turn;
    struct GameSession *session;
    struct GameMovementOrders *orders;
    struct ShipView ships[2];
    struct ShipView before[2];
    static const uint32_t owners[] = {0, 1};
    uint32_t random_state = 1;
    char error[128];

    session = game_session_create(2, 2, owners, error, sizeof(error));
    assert(session != NULL);
    initialize_ship(&ships[0], HEADING_SW, 40, 40);
    initialize_ship(&ships[1], HEADING_W, 60, 60);
    memcpy(before, ships, sizeof(ships));
    assert(game_turn_init(&turn, 2));
    orders = game_movement_orders_create(2);
    assert(orders != NULL);

    assert(game_turn_advance(&turn));
    assert(turn.phase == GAME_PHASE_MOVEMENT_NOTATION);
    assert(!game_movement_orders_begin(orders, &turn, ships, 1,
                                       HEADING_W, 4, &random_state));
    assert(game_movement_orders_begin(orders, &turn, ships, 2,
                                      HEADING_W, 4, &random_state));
    assert(!game_movement_orders_resolve(orders, &turn));
    assert(!game_movement_order_submit(orders, &turn, 0, session, 0, "rr",
                                       error, sizeof(error)));
    assert(error[0] != '\0');
    assert(!game_turn_advance(&turn));

    assert(!game_movement_order_submit(orders, &turn, 1, session, 0, "1",
                                       error, sizeof(error)));
    assert(strcmp(error, "player does not own this ship") == 0);
    assert(turn.movement_orders_received == 0);
    assert(game_movement_order_submit(orders, &turn, 1, session, 1, "1",
                                      error, sizeof(error)));
    assert(ships[0].x == before[0].x && ships[0].y == before[0].y);
    assert(ships[1].x == before[1].x && ships[1].y == before[1].y);
    assert(!game_movement_order_submit(orders, &turn, 1, session, 1, "1",
                                       error, sizeof(error)));
    assert(strcmp(error, "ship already has a movement order") == 0);
    assert(!game_movement_orders_resolve(orders, &turn));
    assert(!game_turn_advance(&turn));

    assert(game_movement_order_submit(orders, &turn, 0, session, 0, "1",
                                      error, sizeof(error)));
    assert(ships[0].x == before[0].x && ships[0].y == before[0].y);
    assert(ships[1].x == before[1].x && ships[1].y == before[1].y);
    assert(game_turn_advance(&turn));
    assert(turn.phase == GAME_PHASE_MOVEMENT_EXECUTION);
    assert(!game_turn_advance(&turn));
    assert(game_movement_orders_resolve(orders, &turn));
    assert(turn.phase == GAME_PHASE_FOULING);
    assert(ships[0].heading == HEADING_SW);
    assert(ships[0].x == before[0].x - 1);
    assert(ships[0].y == before[0].y + 1);
    assert(ships[1].heading == HEADING_W);
    assert(ships[1].x == before[1].x - 1);
    assert(ships[1].y == before[1].y);

    game_movement_orders_destroy(orders);
    game_movement_orders_destroy(NULL);
    game_session_destroy(session);
    test_collision_resolution(3, 1);
    test_collision_resolution(1, 0);
    return 0;
}
