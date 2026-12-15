#include "game_combat.h"

#include "rules/combat/combat.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct GameCombatOrders {
    size_t ship_count;
    unsigned char *expected;
    unsigned char *submitted;
    unsigned char *fire;
    unsigned char *reload;
    char *aim;
    enum ShotType *ammo;
    size_t expected_count;
    size_t submitted_count;
    int active;
};

static size_t order_index(size_t ship, unsigned side)
{
    return ship * 2 + side;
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

struct GameCombatOrders *game_combat_orders_create(size_t ship_count)
{
    struct GameCombatOrders *orders;
    size_t count;

    if (ship_count == 0 || ship_count > NETSAIL_MAX_SHIPS)
        return NULL;
    count = ship_count * 2;
    orders = calloc(1, sizeof(*orders));
    if (orders == NULL)
        return NULL;
    orders->expected = calloc(count, sizeof(*orders->expected));
    orders->submitted = calloc(count, sizeof(*orders->submitted));
    orders->fire = calloc(count, sizeof(*orders->fire));
    orders->reload = calloc(count, sizeof(*orders->reload));
    orders->aim = calloc(count, sizeof(*orders->aim));
    orders->ammo = calloc(count, sizeof(*orders->ammo));
    if (orders->expected == NULL || orders->submitted == NULL ||
        orders->fire == NULL || orders->reload == NULL ||
        orders->aim == NULL || orders->ammo == NULL) {
        game_combat_orders_destroy(orders);
        return NULL;
    }
    orders->ship_count = ship_count;
    return orders;
}

void game_combat_orders_destroy(struct GameCombatOrders *orders)
{
    if (orders == NULL)
        return;
    free(orders->expected);
    free(orders->submitted);
    free(orders->fire);
    free(orders->reload);
    free(orders->aim);
    free(orders->ammo);
    free(orders);
}

int game_combat_orders_begin(struct GameCombatOrders *orders,
                             const struct GameTurn *turn,
                             const struct BattleView *battle,
                             const struct GameSession *session)
{
    uint32_t owners[NETSAIL_MAX_SHIPS];
    size_t ship;
    size_t expected_count = 0;
    size_t count;

    if (orders == NULL || turn == NULL || battle == NULL ||
        battle->ships == NULL || orders->active ||
        turn->phase != GAME_PHASE_COMBAT ||
        battle->ship_count != orders->ship_count ||
        !build_owners(session, battle->ship_count, owners))
        return 0;
    count = battle->ship_count * 2;
    memset(orders->expected, 0, count * sizeof(*orders->expected));
    memset(orders->submitted, 0, count * sizeof(*orders->submitted));
    memset(orders->fire, 0, count * sizeof(*orders->fire));
    memset(orders->reload, 0, count * sizeof(*orders->reload));
    memset(orders->aim, 0, count * sizeof(*orders->aim));
    memset(orders->ammo, 0, count * sizeof(*orders->ammo));
    for (ship = 0; ship < battle->ship_count; ++ship) {
        unsigned side;

        for (side = 0; side < 2; ++side) {
            struct FireOpportunity opportunity;
            size_t index = order_index(ship, side);

            if (combat_find_opportunity_for_player(
                    battle, ship, side, owners, owners[ship],
                    &opportunity, NULL, 0) ||
                combat_can_reload(&battle->ships[ship], side)) {
                orders->expected[index] = 1;
                ++expected_count;
            }
        }
    }
    orders->expected_count = expected_count;
    orders->submitted_count = 0;
    orders->active = 1;
    return 1;
}

int game_combat_order_required(const struct GameCombatOrders *orders,
                               size_t ship_index, unsigned side)
{
    if (orders == NULL || !orders->active ||
        ship_index >= orders->ship_count || side > 1)
        return 0;
    return orders->expected[order_index(ship_index, side)] != 0;
}

int game_combat_order_submit(struct GameCombatOrders *orders,
                             const struct GameTurn *turn,
                             const struct BattleView *battle,
                             const struct GameSession *session,
                             uint32_t player_id, size_t ship_index,
                             unsigned side, int fire, char aim,
                             char *error, size_t error_capacity)
{
    uint32_t owners[NETSAIL_MAX_SHIPS];
    struct FireOpportunity opportunity;
    size_t index;

    if (orders == NULL || turn == NULL || battle == NULL ||
        !orders->active || turn->phase != GAME_PHASE_COMBAT ||
        battle->ship_count != orders->ship_count ||
        ship_index >= orders->ship_count || side > 1 ||
        (fire != 0 && fire != 1) ||
        (fire ? (aim != 'h' && aim != 'r') : aim != 'n') ||
        !build_owners(session, battle->ship_count, owners) ||
        !game_session_player_owns_ship(session, player_id, ship_index)) {
        set_error(error, error_capacity, "invalid combat order");
        return 0;
    }
    index = order_index(ship_index, side);
    if (!orders->expected[index] || orders->submitted[index]) {
        set_error(error, error_capacity,
                  "ship broadside cannot submit a combat order");
        return 0;
    }
    if (fire &&
        (!combat_find_opportunity_for_player(
             battle, ship_index, side, owners, player_id, &opportunity,
             NULL, 0) || (aim == 'h' && !opportunity.choose_aim))) {
        set_error(error, error_capacity,
                  "broadside no longer has a legal shot");
        return 0;
    }
    if (!fire &&
        !combat_find_opportunity_for_player(
            battle, ship_index, side, owners, player_id, &opportunity,
            NULL, 0) &&
        !combat_can_reload(&battle->ships[ship_index], side)) {
        set_error(error, error_capacity,
                  "broadside cannot fire or reload");
        return 0;
    }
    orders->submitted[index] = 1;
    orders->fire[index] = (unsigned char)fire;
    orders->aim[index] = aim;
    ++orders->submitted_count;
    if (error != NULL && error_capacity > 0)
        error[0] = '\0';
    return 1;
}

int game_combat_reload_order_submit(
    struct GameCombatOrders *orders, const struct GameTurn *turn,
    const struct BattleView *battle, const struct GameSession *session,
    uint32_t player_id, size_t ship_index, unsigned side, enum ShotType ammo,
    char *error, size_t error_capacity)
{
    uint32_t owners[NETSAIL_MAX_SHIPS];
    size_t index;

    if (orders == NULL || turn == NULL || battle == NULL ||
        !orders->active || turn->phase != GAME_PHASE_COMBAT ||
        battle->ship_count != orders->ship_count ||
        ship_index >= orders->ship_count || side > 1 ||
        ammo < SHOT_GRAPE || ammo > SHOT_DOUBLE ||
        !build_owners(session, battle->ship_count, owners) ||
        !game_session_player_owns_ship(session, player_id, ship_index)) {
        set_error(error, error_capacity, "invalid reload order");
        return 0;
    }
    index = order_index(ship_index, side);
    if (!orders->expected[index] || orders->submitted[index] ||
        !combat_can_reload(&battle->ships[ship_index], side)) {
        set_error(error, error_capacity,
                  "ship broadside cannot submit a reload order");
        return 0;
    }
    orders->submitted[index] = 1;
    orders->reload[index] = 1;
    orders->ammo[index] = ammo;
    ++orders->submitted_count;
    if (error != NULL && error_capacity > 0)
        error[0] = '\0';
    return 1;
}

int game_combat_orders_resolve(struct GameCombatOrders *orders,
                               const struct GameTurn *turn,
                               struct BattleView *battle,
                               const struct GameSession *session,
                               GameCombatReport report,
                               void *report_context)
{
    uint32_t owners[NETSAIL_MAX_SHIPS];
    size_t ship;

    if (orders == NULL || turn == NULL || battle == NULL ||
        battle->ships == NULL || !orders->active ||
        turn->phase != GAME_PHASE_COMBAT ||
        battle->ship_count != orders->ship_count ||
        orders->submitted_count != orders->expected_count ||
        !build_owners(session, battle->ship_count, owners))
        return 0;
    for (ship = 0; ship < battle->ship_count; ++ship) {
        unsigned side;

        for (side = 0; side < 2; ++side) {
            char result[160];
            size_t index = order_index(ship, side);
            const char *side_name = side == 0 ? "port" : "starboard";
            const char *ammo_name;

            if (!orders->submitted[index] || !orders->reload[index])
                continue;
            battle->ships[ship].fire.load[side] = orders->ammo[index];
            battle->ships[ship].fire.loaded[side] = 1;
            battle->ships[ship].fire.initial_load[side] = 0;
            switch (orders->ammo[index]) {
            case SHOT_GRAPE: ammo_name = "grape"; break;
            case SHOT_CHAIN: ammo_name = "chain"; break;
            case SHOT_ROUND: ammo_name = "round"; break;
            case SHOT_DOUBLE: ammo_name = "double"; break;
            default: return 0;
            }
            snprintf(result, sizeof(result),
                     "RELOAD %c%c %s broadside with %s shot.",
                     battle->ships[ship].bow_symbol,
                     battle->ships[ship].stern_symbol, side_name, ammo_name);
            if (report != NULL && !report(turn->number, result,
                                          report_context))
                return 0;
        }
    }
    for (ship = 0; ship < battle->ship_count; ++ship) {
        unsigned side;

        for (side = 0; side < 2; ++side) {
            struct FireOpportunity opportunity;
            char result[160];
            size_t index = order_index(ship, side);
            enum FireAim aim;

            if (!orders->submitted[index] || !orders->fire[index])
                continue;
            if (!combat_find_opportunity_for_player(
                    battle, ship, side, owners, owners[ship], &opportunity,
                    NULL, 0))
                continue;
            aim = orders->aim[index] == 'h' ? FIRE_HULL : FIRE_RIGGING;
            if (!combat_apply_fire(battle, ship, &opportunity, aim, result,
                                   sizeof(result)))
                return 0;
            if (report != NULL && !report(turn->number, result,
                                          report_context))
                return 0;
        }
    }
    orders->active = 0;
    return 1;
}
