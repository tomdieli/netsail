#include "game_turn.h"

#include <stddef.h>

int game_turn_init(struct GameTurn *turn, uint32_t movement_orders_expected)
{
    if (turn == NULL || movement_orders_expected == 0)
        return 0;
    turn->number = 1;
    turn->phase = GAME_PHASE_UNFOULING;
    turn->unfouling_orders_expected = 0;
    turn->unfouling_orders_received = 0;
    turn->movement_orders_expected = movement_orders_expected;
    turn->movement_orders_received = 0;
    turn->movement_resolved = 0;
    return 1;
}

int game_turn_set_unfouling_orders_expected(struct GameTurn *turn,
                                           uint32_t expected)
{
    if (turn == NULL || turn->phase != GAME_PHASE_UNFOULING ||
        turn->unfouling_orders_received != 0)
        return 0;
    turn->unfouling_orders_expected = expected;
    return 1;
}

int game_turn_set_movement_orders_expected(struct GameTurn *turn,
                                           uint32_t expected)
{
    if (turn == NULL || turn->phase != GAME_PHASE_MOVEMENT_NOTATION ||
        turn->movement_orders_received != 0)
        return 0;
    turn->movement_orders_expected = expected;
    return 1;
}

int game_turn_record_unfouling_order(struct GameTurn *turn)
{
    if (turn == NULL || turn->phase != GAME_PHASE_UNFOULING ||
        turn->unfouling_orders_received >= turn->unfouling_orders_expected)
        return 0;
    ++turn->unfouling_orders_received;
    return 1;
}

int game_turn_record_movement_order(struct GameTurn *turn)
{
    if (turn == NULL || turn->phase != GAME_PHASE_MOVEMENT_NOTATION ||
        turn->movement_orders_received >= turn->movement_orders_expected)
        return 0;
    ++turn->movement_orders_received;
    return 1;
}

int game_turn_mark_movement_resolved(struct GameTurn *turn)
{
    if (turn == NULL || turn->phase != GAME_PHASE_MOVEMENT_EXECUTION)
        return 0;
    turn->movement_resolved = 1;
    return 1;
}

int game_turn_advance(struct GameTurn *turn)
{
    if (turn == NULL || turn->number == 0 ||
        turn->phase < GAME_PHASE_UNFOULING ||
        turn->phase > GAME_PHASE_WIND_DIRECTION_CHANGE ||
        (turn->phase == GAME_PHASE_UNFOULING &&
         turn->unfouling_orders_received !=
             turn->unfouling_orders_expected) ||
        (turn->phase == GAME_PHASE_MOVEMENT_NOTATION &&
         turn->movement_orders_received != turn->movement_orders_expected) ||
        (turn->phase == GAME_PHASE_MOVEMENT_EXECUTION &&
         !turn->movement_resolved))
        return 0;

    if (turn->phase == GAME_PHASE_WIND_DIRECTION_CHANGE) {
        if (turn->number == UINT32_MAX)
            return 0;
        ++turn->number;
        turn->phase = GAME_PHASE_UNFOULING;
        turn->unfouling_orders_received = 0;
        turn->movement_orders_received = 0;
        turn->movement_resolved = 0;
    } else {
        turn->phase = (enum GamePhase)(turn->phase + 1);
        if (turn->phase == GAME_PHASE_UNFOULING) {
            turn->unfouling_orders_expected = 0;
            turn->unfouling_orders_received = 0;
        }
        if (turn->phase == GAME_PHASE_MOVEMENT_NOTATION) {
            turn->movement_orders_received = 0;
            turn->movement_resolved = 0;
        }
    }
    return 1;
}
