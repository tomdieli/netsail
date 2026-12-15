#include "movement.h"
#include "movement_internal.h"
#include "battle/contacts.h"

#include <ctype.h>
#include <stdio.h>

enum {
    MAP_MIN = 0,
    MAP_MAX = 100
};

static void set_error(char *error, size_t capacity, const char *message)
{
    if (error != NULL && capacity > 0)
        snprintf(error, capacity, "%s", message);
}

static int append_trace(struct ShipView trace[], size_t capacity,
                        size_t *count, const struct ShipView *ship)
{
    if (trace == NULL)
        return 1;
    if (count == NULL || *count >= capacity)
        return 0;
    trace[(*count)++] = *ship;
    return 1;
}

int movement_apply_trace(struct ShipView *ship, enum Heading wind_from,
                         unsigned wind_speed, const char *text,
                         struct ShipView trace[], size_t trace_capacity,
                         size_t *trace_count,
                         char *error, size_t error_capacity)
{
    struct ShipView updated;
    const unsigned char *p;
    unsigned move_allowance;
    unsigned turns_left;
    unsigned turns_used = 0;
    unsigned movement_used = 0;
    int available_speed;
    char previous = '\0';
    int has_forward_move = 0;
    int command_has_forward_move = 0;
    int first_is_turn = 0;
    const unsigned char *scan;

    if (trace_count != NULL)
        *trace_count = 0;
    if (ship == NULL || !movement_is_valid(text)) {
        set_error(error, error_capacity, "invalid movement notation");
        return 0;
    }
    if ((unsigned)ship->heading > HEADING_NW ||
        (unsigned)wind_from > HEADING_NW ||
        ship->x > MAP_MAX || ship->y > MAP_MAX) {
        set_error(error, error_capacity, "ship position or heading is invalid");
        return 0;
    }
    if (ship->movement.ship_class < 1 || ship->movement.ship_class > 6) {
        set_error(error, error_capacity, "ship class is invalid");
        return 0;
    }
    if (!ship->movement.crew_can_move || battle_ship_is_snagged(ship)) {
        set_error(error, error_capacity, "unable to move this ship");
        return 0;
    }
    if (wind_speed == 0) {
        set_error(error, error_capacity, "the wind is calm; the ship cannot move");
        return 0;
    }
    if (wind_speed > 6) {
        set_error(error, error_capacity,
                  "the wind speed is outside the movement rules");
        return 0;
    }

    updated = *ship;
    move_allowance = movement_maximum_speed(&updated, wind_from, wind_speed,
                                            updated.heading);
    available_speed = (int)move_allowance;
    turns_left = movement_turn_allowance(&updated.movement);

    for (scan = (const unsigned char *)text; *scan != '\0'; ++scan) {
        if (*scan >= '1' && *scan <= '7') {
            command_has_forward_move = 1;
            break;
        }
    }
    p = (const unsigned char *)text;
    while (*p != '\0') {
        unsigned distance;

        if (isspace(*p)) {
            ++p;
            continue;
        }
        if (previous == '\0')
            first_is_turn = (*p == 'l' || *p == 'r');
        if (*p == 'd' || *p == '0') {
            if (!append_trace(trace, trace_capacity, trace_count, &updated)) {
                set_error(error, error_capacity,
                          "movement trace exceeds its capacity");
                return 0;
            }
            break;
        }
        if (*p == 'l' || *p == 'r') {
            if (previous == 'T') {
                set_error(error, error_capacity,
                          "consecutive turns are not allowed");
                return 0;
            }
            if (++turns_used > turns_left) {
                set_error(error, error_capacity,
                          "movement exceeds turning ability");
                return 0;
            }
            if (++movement_used > move_allowance &&
                command_has_forward_move) {
                set_error(error, error_capacity,
                          "movement exceeds the total movement allowance");
                return 0;
            }
            updated.heading = *p == 'r'
                ? (enum Heading)(((unsigned)updated.heading + 1U) % 8U)
                : (enum Heading)(((unsigned)updated.heading + 7U) % 8U);
            available_speed = (int)movement_maximum_speed(
                &updated, wind_from, wind_speed, updated.heading);
            if (movement_used >= move_allowance)
                available_speed = 0;
            else if (available_speed >
                     (int)(move_allowance - movement_used))
                available_speed = (int)(move_allowance - movement_used);
            previous = 'T';
            if (!append_trace(trace, trace_capacity, trace_count, &updated)) {
                set_error(error, error_capacity,
                          "movement trace exceeds its capacity");
                return 0;
            }
            ++p;
            continue;
        }
        if (*p == 'b') {
            if (available_speed < 1) {
                set_error(error, error_capacity,
                          "movement exceeds available speed for the wind");
                return 0;
            }
            if (++movement_used > move_allowance) {
                set_error(error, error_capacity,
                          "movement exceeds the total movement allowance");
                return 0;
            }
            --available_speed;
            if (!movement_step_position(&updated,
                    (enum Heading)(((unsigned)updated.heading + 4U) % 8U), 1)) {
                set_error(error, error_capacity,
                          "movement would leave the chart");
                return 0;
            }
            previous = 'B';
            if (!append_trace(trace, trace_capacity, trace_count, &updated)) {
                set_error(error, error_capacity,
                          "movement trace exceeds its capacity");
                return 0;
            }
            ++p;
            continue;
        }

        distance = (unsigned)(*p - '0');
        if (distance > (unsigned)available_speed) {
            set_error(error, error_capacity,
                      "movement exceeds available speed for the wind");
            return 0;
        }
        movement_used += distance;
        if (movement_used > move_allowance) {
            set_error(error, error_capacity,
                      "movement exceeds the total movement allowance");
            return 0;
        }
        available_speed -= (int)distance;
        if (updated.heading % 2 != 0)
            distance = movement_diagonal_distance[distance];
        if (!movement_step_position(&updated, updated.heading, (int)distance)) {
            set_error(error, error_capacity,
                      "movement would leave the chart");
            return 0;
        }
        has_forward_move = 1;
        updated.movement.drift = 0;
        previous = 'F';
        if (!append_trace(trace, trace_capacity, trace_count, &updated)) {
            set_error(error, error_capacity,
                      "movement trace exceeds its capacity");
            return 0;
        }
        ++p;
    }

    if (ship->movement.drift > 1 && has_forward_move && first_is_turn) {
        set_error(error, error_capacity,
                  "a drifting ship must move forward before turning");
        return 0;
    }

    *ship = updated;
    if (error != NULL && error_capacity > 0)
        error[0] = '\0';
    return 1;
}

int movement_apply(struct ShipView *ship, enum Heading wind_from,
                   unsigned wind_speed, const char *text,
                   char *error, size_t error_capacity)
{
    return movement_apply_trace(ship, wind_from, wind_speed, text, NULL, 0,
                                NULL, error, error_capacity);
}
