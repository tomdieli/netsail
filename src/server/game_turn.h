#ifndef NETSAIL_GAME_TURN_H
#define NETSAIL_GAME_TURN_H

#include <stdint.h>

enum GamePhase {
    GAME_PHASE_UNFOULING,
    GAME_PHASE_MOVEMENT_NOTATION,
    GAME_PHASE_MOVEMENT_EXECUTION,
    GAME_PHASE_FOULING,
    GAME_PHASE_GRAPPLING,
    GAME_PHASE_COMBAT,
    GAME_PHASE_MELEE,
    GAME_PHASE_WIND_DIRECTION_CHANGE
};

struct GameTurn {
    uint32_t number;
    enum GamePhase phase;
    uint32_t unfouling_orders_expected;
    uint32_t unfouling_orders_received;
    uint32_t movement_orders_expected;
    uint32_t movement_orders_received;
    int movement_resolved;
};

int game_turn_init(struct GameTurn *turn, uint32_t movement_orders_expected);
int game_turn_set_unfouling_orders_expected(struct GameTurn *turn,
                                           uint32_t expected);
int game_turn_set_movement_orders_expected(struct GameTurn *turn,
                                           uint32_t expected);
int game_turn_record_unfouling_order(struct GameTurn *turn);
int game_turn_record_movement_order(struct GameTurn *turn);
int game_turn_mark_movement_resolved(struct GameTurn *turn);
int game_turn_advance(struct GameTurn *turn);

#endif
