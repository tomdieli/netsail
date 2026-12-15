#include "game_unfouling.h"

#include "battle/contacts.h"
#include "battle/random.h"

#include <stdint.h>
#include <stdlib.h>

struct GameUnfoulingOrders {
    size_t ship_count;
    unsigned char *expected;
    unsigned char *submitted;
    unsigned char *attempts;
    size_t expected_count;
    size_t submitted_count;
    int active;
};

static size_t order_index(const struct GameUnfoulingOrders *orders,
                          size_t ship, size_t target)
{
    return ship * orders->ship_count + target;
}

struct GameUnfoulingOrders *game_unfouling_orders_create(size_t ship_count)
{
    struct GameUnfoulingOrders *orders;
    size_t cells;

    if (ship_count == 0 || ship_count > NETSAIL_MAX_SHIPS ||
        ship_count > (size_t)-1 / ship_count)
        return NULL;
    cells = ship_count * ship_count;
    orders = calloc(1, sizeof(*orders));
    if (orders == NULL)
        return NULL;
    orders->expected = calloc(cells, sizeof(*orders->expected));
    orders->submitted = calloc(cells, sizeof(*orders->submitted));
    orders->attempts = calloc(cells, sizeof(*orders->attempts));
    if (orders->expected == NULL || orders->submitted == NULL ||
        orders->attempts == NULL) {
        game_unfouling_orders_destroy(orders);
        return NULL;
    }
    orders->ship_count = ship_count;
    return orders;
}

void game_unfouling_orders_destroy(struct GameUnfoulingOrders *orders)
{
    if (orders == NULL)
        return;
    free(orders->expected);
    free(orders->submitted);
    free(orders->attempts);
    free(orders);
}

int game_unfouling_orders_begin(struct GameUnfoulingOrders *orders,
                                struct GameTurn *turn,
                                const struct ShipView ships[],
                                size_t ship_count)
{
    size_t first;
    size_t second;
    size_t expected_count = 0;

    if (orders == NULL || turn == NULL || ships == NULL || orders->active ||
        turn->phase != GAME_PHASE_UNFOULING ||
        ship_count != orders->ship_count ||
        turn->unfouling_orders_received != 0)
        return 0;
    for (first = 0; first < ship_count; ++first) {
        for (second = 0; second < ship_count; ++second) {
            size_t index = order_index(orders, first, second);

            orders->expected[index] =
                (unsigned char)battle_ships_are_fouled(
                    ships, ship_count, first, second);
            orders->submitted[index] = 0;
            orders->attempts[index] = 0;
            if (orders->expected[index])
                ++expected_count;
        }
    }
    if (expected_count > UINT32_MAX ||
        !game_turn_set_unfouling_orders_expected(turn,
                                                 (uint32_t)expected_count))
        return 0;
    orders->expected_count = expected_count;
    orders->submitted_count = 0;
    orders->active = 1;
    return 1;
}

int game_unfouling_order_submit(struct GameUnfoulingOrders *orders,
                                struct GameTurn *turn,
                                const struct ShipView ships[],
                                size_t ship_count,
                                const struct GameSession *session,
                                uint32_t player_id, size_t ship_index,
                                size_t target_index, int attempt)
{
    size_t index;

    if (orders == NULL || turn == NULL || ships == NULL ||
        !orders->active || turn->phase != GAME_PHASE_UNFOULING ||
        ship_count != orders->ship_count ||
        ship_index >= ship_count || target_index >= ship_count ||
        ship_index == target_index || (attempt != 0 && attempt != 1) ||
        game_session_ship_count(session) != ship_count ||
        !game_session_player_owns_ship(session, player_id, ship_index))
        return 0;
    index = order_index(orders, ship_index, target_index);
    if (!orders->expected[index] || orders->submitted[index] ||
        !battle_ships_are_fouled(ships, ship_count,
                                 ship_index, target_index) ||
        !game_turn_record_unfouling_order(turn))
        return 0;
    orders->submitted[index] = 1;
    orders->attempts[index] = (unsigned char)attempt;
    ++orders->submitted_count;
    return 1;
}

int game_unfouling_order_required(
    const struct GameUnfoulingOrders *orders,
    size_t ship_index, size_t target_index)
{
    if (orders == NULL || !orders->active ||
        ship_index >= orders->ship_count ||
        target_index >= orders->ship_count)
        return 0;
    return orders->expected[order_index(orders, ship_index, target_index)] != 0;
}

int game_unfouling_orders_resolve(
    struct GameUnfoulingOrders *orders, struct GameTurn *turn,
    struct ShipView ships[], size_t ship_count, uint32_t *random_state)
{
    size_t first;
    size_t second;

    if (orders == NULL || turn == NULL || ships == NULL ||
        !orders->active || turn->phase != GAME_PHASE_UNFOULING ||
        ship_count != orders->ship_count ||
        orders->submitted_count != orders->expected_count ||
        random_state == NULL ||
        turn->unfouling_orders_received !=
            turn->unfouling_orders_expected)
        return 0;

    for (first = 0; first < ship_count; ++first) {
        for (second = first + 1; second < ship_count; ++second) {
            size_t first_order = order_index(orders, first, second);
            size_t second_order = order_index(orders, second, first);

            if (!battle_ships_are_fouled(ships, ship_count, first, second))
                continue;
            if (orders->submitted[first_order] &&
                orders->attempts[first_order] &&
                battle_roll_d6(random_state) <= 2)
                (void)battle_unfoul_ships(ships, ship_count, first, second);
            if (battle_ships_are_fouled(ships, ship_count, first, second) &&
                orders->submitted[second_order] &&
                orders->attempts[second_order] &&
                battle_roll_d6(random_state) <= 2)
                (void)battle_unfoul_ships(ships, ship_count, first, second);
        }
    }
    orders->active = 0;
    return game_turn_advance(turn);
}
