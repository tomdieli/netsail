#include "game_movement.h"

#include "battle/contacts.h"
#include "battle/geometry.h"
#include "battle/random.h"
#include "movement.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct GameMovementOrders {
    size_t ship_count;
    struct ShipView *starting_ships;
    struct ShipView *traces;
    size_t *trace_counts;
    unsigned char *submitted;
    struct ShipView *live_ships;
    uint32_t *random_state;
    enum Heading wind_from;
    unsigned wind_speed;
    size_t expected_count;
    size_t submitted_count;
    int active;
};

static void set_error(char *error, size_t capacity, const char *message)
{
    if (error != NULL && capacity > 0)
        snprintf(error, capacity, "%s", message);
}

struct GameMovementOrders *game_movement_orders_create(size_t ship_count)
{
    struct GameMovementOrders *orders;

    if (ship_count == 0 || ship_count > UINT32_MAX ||
        ship_count > (size_t)-1 / MOVEMENT_MAX_ORDER_LENGTH ||
        ship_count * MOVEMENT_MAX_ORDER_LENGTH >
            (size_t)-1 / sizeof(struct ShipView))
        return NULL;
    orders = calloc(1, sizeof(*orders));
    if (orders == NULL)
        return NULL;
    orders->starting_ships = malloc(ship_count * sizeof(struct ShipView));
    orders->traces = malloc(ship_count * MOVEMENT_MAX_ORDER_LENGTH *
                            sizeof(*orders->traces));
    orders->trace_counts = calloc(ship_count, sizeof(*orders->trace_counts));
    orders->submitted = calloc(ship_count, sizeof(*orders->submitted));
    if (orders->starting_ships == NULL ||
        orders->traces == NULL || orders->trace_counts == NULL ||
        orders->submitted == NULL) {
        game_movement_orders_destroy(orders);
        return NULL;
    }
    orders->ship_count = ship_count;
    return orders;
}

void game_movement_orders_destroy(struct GameMovementOrders *orders)
{
    if (orders == NULL)
        return;
    free(orders->starting_ships);
    free(orders->traces);
    free(orders->trace_counts);
    free(orders->submitted);
    free(orders);
}

int game_movement_orders_begin(struct GameMovementOrders *orders,
                               struct GameTurn *turn,
                               struct ShipView *ships, size_t ship_count,
                               enum Heading wind_from,
                               unsigned wind_speed,
                               uint32_t *random_state)
{
    size_t ship;
    size_t expected_count = 0;

    if (orders == NULL || turn == NULL || ships == NULL || orders->active ||
        turn->phase != GAME_PHASE_MOVEMENT_NOTATION ||
        turn->movement_orders_received != 0 || random_state == NULL ||
        (unsigned)wind_from > HEADING_NW || wind_speed == 0 ||
        wind_speed > 6 || ship_count != orders->ship_count)
        return 0;

    memcpy(orders->starting_ships, ships,
           ship_count * sizeof(*orders->starting_ships));
    memset(orders->trace_counts, 0,
           ship_count * sizeof(*orders->trace_counts));
    memset(orders->submitted, 0, ship_count * sizeof(*orders->submitted));
    for (ship = 0; ship < ship_count; ++ship) {
        orders->submitted[ship] =
            (unsigned char)!movement_order_required(&ships[ship],
                                                   wind_from, wind_speed);
        if (!orders->submitted[ship])
            ++expected_count;
    }
    if (expected_count > UINT32_MAX ||
        !game_turn_set_movement_orders_expected(turn,
                                                (uint32_t)expected_count))
        return 0;
    orders->live_ships = ships;
    orders->random_state = random_state;
    orders->wind_from = wind_from;
    orders->wind_speed = wind_speed;
    orders->expected_count = expected_count;
    orders->submitted_count = 0;
    orders->active = 1;
    return 1;
}

int game_movement_order_required(
    const struct GameMovementOrders *orders, size_t ship_index)
{
    if (orders == NULL || !orders->active ||
        ship_index >= orders->ship_count)
        return 0;
    return !orders->submitted[ship_index];
}

int game_movement_order_submit(struct GameMovementOrders *orders,
                               struct GameTurn *turn, size_t ship_index,
                               const struct GameSession *session,
                               uint32_t player_id,
                               const char *notation,
                               char *error, size_t error_capacity)
{
    struct ShipView proposed;

    if (orders == NULL || turn == NULL || !orders->active ||
        turn->phase != GAME_PHASE_MOVEMENT_NOTATION ||
        ship_index >= orders->ship_count || notation == NULL) {
        set_error(error, error_capacity, "movement order cannot be submitted");
        return 0;
    }
    if (game_session_ship_count(session) != orders->ship_count ||
        !game_session_player_owns_ship(session, player_id, ship_index)) {
        set_error(error, error_capacity, "player does not own this ship");
        return 0;
    }
    if (!movement_order_required(&orders->starting_ships[ship_index],
                                orders->wind_from, orders->wind_speed)) {
        set_error(error, error_capacity,
                  "ship cannot submit a movement order this phase");
        return 0;
    }
    if (orders->submitted[ship_index]) {
        set_error(error, error_capacity, "ship already has a movement order");
        return 0;
    }

    proposed = orders->starting_ships[ship_index];
    if (!movement_apply_trace(
            &proposed, orders->wind_from, orders->wind_speed, notation,
            &orders->traces[ship_index * MOVEMENT_MAX_ORDER_LENGTH],
            MOVEMENT_MAX_ORDER_LENGTH, &orders->trace_counts[ship_index],
            error, error_capacity))
        return 0;
    if (!game_turn_record_movement_order(turn)) {
        set_error(error, error_capacity, "movement order phase is not accepting orders");
        return 0;
    }

    orders->submitted[ship_index] = 1;
    ++orders->submitted_count;
    if (error != NULL && error_capacity > 0)
        error[0] = '\0';
    return 1;
}

static unsigned ship_gun_count(const struct ShipView *ship)
{
    return ship->fire.guns[0] + ship->fire.guns[1];
}

static int pushes(const struct ShipView ships[], size_t from, size_t to)
{
    unsigned from_guns = ship_gun_count(&ships[from]);
    unsigned to_guns = ship_gun_count(&ships[to]);

    if (to_guns != from_guns)
        return to_guns > from_guns;
    return from < to;
}

static void copy_movement_state(struct ShipView *destination,
                                const struct ShipView *source)
{
    destination->x = source->x;
    destination->y = source->y;
    destination->heading = source->heading;
    destination->movement.drift = source->movement.drift;
}

static void stop_pair(struct ShipView ships[], size_t first, size_t second)
{
    struct ShipView *from = &ships[first];
    struct ShipView *to = &ships[second];
    int x = (int)from->x;
    int y = (int)from->y - 1;
    int push_x = x;

    if (from->heading == HEADING_N || from->heading == HEADING_S)
        --push_x;
    if (push_x >= 0 && push_x <= 100 && y >= 0 && y <= 100) {
        to->x = (unsigned)push_x;
        to->y = (unsigned)y;
    }
    to->heading = from->heading;
}

static int resolve_collisions(struct GameMovementOrders *orders,
                              unsigned char stopped[])
{
    size_t from;

    for (from = 0; from < orders->ship_count; ++from) {
        size_t to;

        if (orders->live_ships[from].fire.struck)
            continue;
        for (to = 0; to < orders->ship_count; ++to) {
            int range;
            int snap = 0;

            if (from == to || orders->live_ships[to].fire.struck ||
                !pushes(orders->live_ships, from, to))
                continue;
            range = battle_range_between(&orders->live_ships[from],
                                         &orders->live_ships[to]);
            if (range < 0)
                continue;
            if (battle_ships_are_fouled(orders->live_ships,
                                        orders->ship_count, from, to) &&
                range > 1)
                ++snap;
            if (range == 0 &&
                !battle_ships_are_fouled(orders->live_ships,
                                         orders->ship_count, from, to)) {
                if (battle_roll_d6(orders->random_state) < 4 &&
                    !battle_foul_ships(orders->live_ships,
                                       orders->ship_count, from, to))
                    return 0;
                ++snap;
            }
            if (snap) {
                stopped[from] = 1;
                stopped[to] = 1;
                stop_pair(orders->live_ships, from, to);
            }
        }
    }
    return 1;
}

int game_movement_orders_resolve(struct GameMovementOrders *orders,
                                 struct GameTurn *turn)
{
    unsigned char stopped[NETSAIL_MAX_SHIPS] = {0};
    size_t max_steps = 0;
    size_t ship;
    size_t step;

    if (orders == NULL || turn == NULL || !orders->active ||
        turn->phase != GAME_PHASE_MOVEMENT_EXECUTION ||
        turn->number == 0 ||
        orders->submitted_count != orders->expected_count ||
        turn->movement_orders_received != turn->movement_orders_expected)
        return 0;

    for (ship = 0; ship < orders->ship_count; ++ship) {
        if (orders->trace_counts[ship] > max_steps)
            max_steps = orders->trace_counts[ship];
    }
    for (step = 0; step < max_steps; ++step) {
        for (ship = 0; ship < orders->ship_count; ++ship) {
            if (!stopped[ship] && step < orders->trace_counts[ship]) {
                const struct ShipView *state =
                    &orders->traces[ship * MOVEMENT_MAX_ORDER_LENGTH + step];
                copy_movement_state(&orders->live_ships[ship], state);
            }
        }
        if (!resolve_collisions(orders, stopped))
            return 0;
    }
    orders->active = 0;
    if (!game_turn_mark_movement_resolved(turn))
        return 0;
    return game_turn_advance(turn);
}
