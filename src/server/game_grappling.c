#include "game_grappling.h"

#include "battle/contacts.h"
#include "battle/random.h"
#include "rules/combat/combat.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct GameGrapplingOrders {
    size_t ship_count;
    unsigned char *expected;
    unsigned char *submitted;
    unsigned char *attempts;
    unsigned char *grapple;
    size_t expected_count;
    size_t submitted_count;
    int active;
};

static size_t order_index(const struct GameGrapplingOrders *orders,
                          size_t ship, size_t target)
{
    return ship * orders->ship_count + target;
}

static void set_error(char *error, size_t capacity, const char *message)
{
    if (error != NULL && capacity > 0)
        snprintf(error, capacity, "%s", message);
}

static int build_owners(const struct GameSession *session, size_t ship_count,
                        uint32_t owners[NETSAIL_MAX_SHIPS])
{
    size_t ship;

    if (session == NULL || game_session_ship_count(session) != ship_count ||
        ship_count > NETSAIL_MAX_SHIPS)
        return 0;
    for (ship = 0; ship < ship_count; ++ship)
        owners[ship] = game_session_ship_owner(session, ship);
    return 1;
}

static int eligible_pair(const struct BattleView *battle,
                         size_t ship, size_t target)
{
    int range;

    if (battle_ships_are_grappled(battle->ships, battle->ship_count,
                                  ship, target))
        return 1;
    range = combat_range(&battle->ships[ship], &battle->ships[target]);
    return range >= 0 && range <= 1;
}

struct GameGrapplingOrders *game_grappling_orders_create(size_t ship_count)
{
    struct GameGrapplingOrders *orders;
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
    orders->grapple = calloc(cells, sizeof(*orders->grapple));
    if (orders->expected == NULL || orders->submitted == NULL ||
        orders->attempts == NULL || orders->grapple == NULL) {
        game_grappling_orders_destroy(orders);
        return NULL;
    }
    orders->ship_count = ship_count;
    return orders;
}

void game_grappling_orders_destroy(struct GameGrapplingOrders *orders)
{
    if (orders == NULL)
        return;
    free(orders->expected);
    free(orders->submitted);
    free(orders->attempts);
    free(orders->grapple);
    free(orders);
}

int game_grappling_orders_begin(struct GameGrapplingOrders *orders,
                                const struct GameTurn *turn,
                                const struct BattleView *battle)
{
    size_t ship;
    size_t cells;
    size_t expected_count = 0;

    if (orders == NULL || turn == NULL || battle == NULL ||
        battle->ships == NULL || orders->active ||
        turn->phase != GAME_PHASE_GRAPPLING ||
        battle->ship_count != orders->ship_count)
        return 0;
    cells = battle->ship_count * battle->ship_count;
    memset(orders->expected, 0, cells * sizeof(*orders->expected));
    memset(orders->submitted, 0, cells * sizeof(*orders->submitted));
    memset(orders->attempts, 0, cells * sizeof(*orders->attempts));
    memset(orders->grapple, 0, cells * sizeof(*orders->grapple));
    for (ship = 0; ship < battle->ship_count; ++ship) {
        size_t target;

        for (target = 0; target < battle->ship_count; ++target) {
            size_t index = order_index(orders, ship, target);
            int is_grappled;

            if (ship == target || !eligible_pair(battle, ship, target))
                continue;
            is_grappled = battle_ships_are_grappled(
                battle->ships, battle->ship_count, ship, target);
            orders->expected[index] = 1;
            orders->grapple[index] = (unsigned char)!is_grappled;
            ++expected_count;
        }
    }
    orders->expected_count = expected_count;
    orders->submitted_count = 0;
    orders->active = 1;
    return 1;
}

int game_grappling_order_required(const struct GameGrapplingOrders *orders,
                                  size_t ship_index, size_t target_index)
{
    if (orders == NULL || !orders->active ||
        ship_index >= orders->ship_count ||
        target_index >= orders->ship_count)
        return 0;
    return orders->expected[order_index(orders, ship_index, target_index)] != 0;
}

int game_grappling_order_is_grapple(const struct GameGrapplingOrders *orders,
                                    size_t ship_index, size_t target_index)
{
    if (!game_grappling_order_required(orders, ship_index, target_index))
        return 0;
    return orders->grapple[order_index(orders, ship_index, target_index)] != 0;
}

int game_grappling_order_submit(struct GameGrapplingOrders *orders,
                                const struct GameTurn *turn,
                                const struct BattleView *battle,
                                const struct GameSession *session,
                                uint32_t player_id, size_t ship_index,
                                size_t target_index, int attempt,
                                char *error, size_t error_capacity)
{
    uint32_t owners[NETSAIL_MAX_SHIPS];
    size_t index;

    if (orders == NULL || turn == NULL || battle == NULL ||
        battle->ships == NULL || !orders->active ||
        turn->phase != GAME_PHASE_GRAPPLING ||
        battle->ship_count != orders->ship_count ||
        ship_index >= orders->ship_count ||
        target_index >= orders->ship_count || ship_index == target_index ||
        (attempt != 0 && attempt != 1) ||
        !build_owners(session, battle->ship_count, owners) ||
        !game_session_player_owns_ship(session, player_id, ship_index)) {
        set_error(error, error_capacity, "invalid grappling order");
        return 0;
    }
    index = order_index(orders, ship_index, target_index);
    if (!orders->expected[index] || orders->submitted[index] ||
        !eligible_pair(battle, ship_index, target_index)) {
        set_error(error, error_capacity,
                  "ships are not eligible to grapple or ungrapple");
        return 0;
    }
    orders->submitted[index] = 1;
    orders->attempts[index] = (unsigned char)attempt;
    ++orders->submitted_count;
    if (error != NULL && error_capacity > 0)
        error[0] = '\0';
    return 1;
}

int game_grappling_orders_resolve(
    struct GameGrapplingOrders *orders, struct GameTurn *turn,
    struct BattleView *battle, const struct GameSession *session,
    GameGrapplingReport report, void *report_context)
{
    uint32_t owners[NETSAIL_MAX_SHIPS];
    size_t ship;

    if (orders == NULL || turn == NULL || battle == NULL ||
        battle->ships == NULL || !orders->active ||
        turn->phase != GAME_PHASE_GRAPPLING ||
        battle->ship_count != orders->ship_count ||
        orders->submitted_count != orders->expected_count ||
        !build_owners(session, battle->ship_count, owners))
        return 0;

    for (ship = 0; ship < battle->ship_count; ++ship) {
        size_t target;

        for (target = 0; target < battle->ship_count; ++target) {
            size_t index = order_index(orders, ship, target);
            int grappling;
            int succeeds;
            char result[160];

            if (!orders->submitted[index] || !orders->attempts[index])
                continue;
            grappling = orders->grapple[index] != 0;
            if (grappling) {
                if (battle_ships_are_grappled(
                        battle->ships, battle->ship_count, ship, target))
                    continue;
                succeeds = strcmp(battle->ships[ship].country,
                                  battle->ships[target].country) == 0 ||
                           battle_roll_d6(&battle->random_state) <= 2;
                if (succeeds) {
                    if (!battle_grapple_ships(battle->ships,
                                              battle->ship_count,
                                              ship, target))
                        return 0;
                    snprintf(result, sizeof(result),
                             "GRAPPLE %c%c grapples %c%c successfully.",
                             battle->ships[ship].bow_symbol,
                             battle->ships[ship].stern_symbol,
                             battle->ships[target].bow_symbol,
                             battle->ships[target].stern_symbol);
                } else {
                    snprintf(result, sizeof(result),
                             "GRAPPLE %c%c fails to grapple %c%c.",
                             battle->ships[ship].bow_symbol,
                             battle->ships[ship].stern_symbol,
                             battle->ships[target].bow_symbol,
                             battle->ships[target].stern_symbol);
                }
            } else {
                if (!battle_ships_are_grappled(
                        battle->ships, battle->ship_count, ship, target))
                    continue;
                succeeds = strcmp(battle->ships[ship].country,
                                  battle->ships[target].country) == 0 ||
                           battle_roll_d6(&battle->random_state) <= 2;
                if (succeeds) {
                    if (!battle_ungrapple_ships(battle->ships,
                                                battle->ship_count,
                                                ship, target))
                        return 0;
                    snprintf(result, sizeof(result),
                             "GRAPPLE %c%c ungrapples from %c%c successfully.",
                             battle->ships[ship].bow_symbol,
                             battle->ships[ship].stern_symbol,
                             battle->ships[target].bow_symbol,
                             battle->ships[target].stern_symbol);
                } else {
                    snprintf(result, sizeof(result),
                             "GRAPPLE %c%c fails to ungrapple from %c%c.",
                             battle->ships[ship].bow_symbol,
                             battle->ships[ship].stern_symbol,
                             battle->ships[target].bow_symbol,
                             battle->ships[target].stern_symbol);
                }
            }
            if (report != NULL && !report(turn->number, result,
                                          report_context))
                return 0;
        }
    }
    orders->active = 0;
    return game_turn_advance(turn);
}
