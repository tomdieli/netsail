#include "game_turn.h"

#include <assert.h>
#include <stddef.h>
#include <stdint.h>

int main(void)
{
    static const enum GamePhase phases[] = {
        GAME_PHASE_UNFOULING,
        GAME_PHASE_MOVEMENT_NOTATION,
        GAME_PHASE_MOVEMENT_EXECUTION,
        GAME_PHASE_FOULING,
        GAME_PHASE_GRAPPLING,
        GAME_PHASE_COMBAT,
        GAME_PHASE_MELEE,
        GAME_PHASE_WIND_DIRECTION_CHANGE
    };
    struct GameTurn turn;
    unsigned i;

    assert(!game_turn_init(NULL, 2));
    assert(!game_turn_init(&turn, 0));
    assert(game_turn_init(&turn, 2));
    assert(turn.number == 1);
    assert(turn.phase == phases[0]);

    for (i = 1; i < sizeof(phases) / sizeof(phases[0]); ++i) {
        if (turn.phase == GAME_PHASE_MOVEMENT_NOTATION) {
            assert(!game_turn_advance(&turn));
            assert(game_turn_record_movement_order(&turn));
            assert(!game_turn_advance(&turn));
            assert(game_turn_record_movement_order(&turn));
            assert(!game_turn_record_movement_order(&turn));
        }
        if (turn.phase == GAME_PHASE_MOVEMENT_EXECUTION) {
            assert(!game_turn_advance(&turn));
            assert(game_turn_mark_movement_resolved(&turn));
        }
        assert(game_turn_advance(&turn));
        assert(turn.number == 1);
        assert(turn.phase == phases[i]);
    }
    assert(game_turn_advance(&turn));
    assert(turn.number == 2);
    assert(turn.phase == GAME_PHASE_UNFOULING);
    assert(turn.movement_orders_received == 0);
    assert(!turn.movement_resolved);

    assert(!game_turn_advance(NULL));
    turn.phase = (enum GamePhase)99;
    assert(!game_turn_advance(&turn));
    assert(turn.number == 2);
    assert(turn.phase == (enum GamePhase)99);

    turn.number = UINT32_MAX;
    turn.phase = GAME_PHASE_WIND_DIRECTION_CHANGE;
    assert(!game_turn_advance(&turn));
    assert(turn.number == UINT32_MAX);
    assert(turn.phase == GAME_PHASE_WIND_DIRECTION_CHANGE);

    return 0;
}
