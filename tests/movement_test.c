#include "movement.h"

#include <assert.h>
#include <string.h>

int main(void)
{
    struct ShipView ship = {
        .bow_symbol = 'a',
        .stern_symbol = '0',
        .heading = HEADING_E,
        .country = "United States",
        .name = "Resolute",
        .condition = "Sound",
        .x = 23,
        .y = 28,
        .movement = {3, 4, 6, 3, 0, 0, 0, 1, 0}
    };
    struct ShipView original = ship;
    struct ShipView trace[4];
    size_t trace_count;
    char error[128];

    assert(movement_is_valid("r2"));
    assert(movement_is_valid("l3 r1"));
    assert(movement_is_valid("1l1"));
    assert(movement_is_valid("b2"));
    assert(movement_is_valid("d"));
    assert(movement_is_valid("0"));
    assert(!movement_is_valid(""));
    assert(!movement_is_valid("rr2"));
    assert(!movement_is_valid("rr"));
    assert(!movement_is_valid("22"));
    assert(!movement_is_valid("d1"));
    assert(!movement_is_valid("r8"));

    {
        unsigned moves;
        unsigned turns;

        assert(movement_allowances(&ship, HEADING_W, 4, &moves, &turns));
        assert(moves == 0);
        assert(turns == 3);

        ship.heading = HEADING_W;
        assert(movement_allowances(&ship, HEADING_W, 4, &moves, &turns));
        assert(moves == 2);

        ship.heading = HEADING_S;
        assert(movement_allowances(&ship, HEADING_W, 4, &moves, &turns));
        assert(moves == 3);

        ship.heading = HEADING_SW;
        assert(movement_allowances(&ship, HEADING_W, 4, &moves, &turns));
        assert(moves == 3);

        ship.movement.ship_class = 1;
        assert(movement_allowances(&ship, HEADING_W, 4, &moves, &turns));
        assert(moves == 4);
        ship.heading = HEADING_W;
        assert(movement_allowances(&ship, HEADING_W, 4, &moves, &turns));
        assert(moves == 3);
        ship.movement.ship_class = 3;

        ship.heading = HEADING_E;
        ship.movement.rigging_gone = 2;
        assert(movement_allowances(&ship, HEADING_W, 4, &moves, &turns));
        assert(moves == 0);
        ship.movement.rigging_gone = 0;

        ship.movement.drift = 2;
        assert(movement_allowances(&ship, HEADING_W, 4, &moves, &turns));
        assert(turns == 2);
        ship.movement.full_sails = 1;
        assert(movement_allowances(&ship, HEADING_W, 4, &moves, &turns));
        assert(turns == 0);
        ship.movement.full_sails = 0;
        ship.movement.drift = 0;
        ship.heading = HEADING_E;
    }

    assert(movement_apply(&ship, HEADING_E, 4, "r1",
                          error, sizeof(error)));
    assert(ship.heading == HEADING_SE);
    assert(ship.x == 24);
    assert(ship.y == 29);
    assert(error[0] == '\0');

    ship = original;
    assert(!movement_apply(&ship, HEADING_E, 4, "r2",
                           error, sizeof(error)));
    assert(strcmp(error, "movement exceeds available speed for the wind") == 0);
    assert(ship.heading == original.heading);
    assert(ship.x == original.x);
    assert(ship.y == original.y);

    ship = original;
    assert(movement_apply(&ship, HEADING_E, 4, "b",
                          error, sizeof(error)));
    assert(ship.heading == HEADING_E);
    assert(ship.x == 22);
    assert(ship.y == 28);

    ship = original;
    ship.x = 99;
    assert(!movement_apply(&ship, HEADING_E, 4, "2",
                           error, sizeof(error)));
    assert(strcmp(error, "movement would leave the chart") == 0);
    assert(ship.x == 99);
    assert(ship.y == original.y);
    assert(ship.heading == original.heading);

    ship = original;
    assert(!movement_apply(&ship, HEADING_W, 4, "rr",
                           error, sizeof(error)));
    assert(strcmp(error, "invalid movement notation") == 0);
    assert(ship.x == original.x);
    assert(ship.y == original.y);
    assert(ship.heading == original.heading);

    ship = original;
    ship.movement.turning_ability = 1;
    ship.movement.battle_speed = 6;
    assert(!movement_apply(&ship, HEADING_E, 4, "r1l1",
                           error, sizeof(error)));
    assert(strcmp(error, "movement exceeds turning ability") == 0);
    assert(ship.heading == original.heading);

    ship = original;
    assert(!movement_apply(&ship, HEADING_W, 4, "1",
                           error, sizeof(error)));
    assert(strcmp(error, "movement exceeds available speed for the wind") == 0);
    assert(ship.x == original.x);
    assert(ship.y == original.y);

    ship = original;
    assert(movement_apply(&ship, HEADING_E, 4, "r",
                          error, sizeof(error)));
    assert(ship.heading == HEADING_SE);
    assert(ship.x == original.x);
    assert(ship.y == original.y);

    ship = original;
    assert(movement_apply(&ship, HEADING_E, 3, "1l1",
                          error, sizeof(error)));
    assert(ship.heading == HEADING_NE);
    assert(ship.x == 25);
    assert(ship.y == 27);

    ship = original;
    ship.heading = HEADING_SW;
    assert(movement_apply(&ship, HEADING_W, 4, "1",
                          error, sizeof(error)));
    assert(ship.heading == HEADING_SW);
    assert(ship.x == original.x - 1);
    assert(ship.y == original.y + 1);

    ship = original;
    assert(!movement_apply(&ship, HEADING_W, 0, "1",
                           error, sizeof(error)));
    assert(strcmp(error, "the wind is calm; the ship cannot move") == 0);

    ship = original;
    ship.movement.drift = 2;
    assert(!movement_apply(&ship, HEADING_E, 4, "r1",
                           error, sizeof(error)));
    assert(strcmp(error, "a drifting ship must move forward before turning") == 0);

    ship = original;
    ship.movement.drift = 2;
    assert(movement_apply(&ship, HEADING_E, 4, "1r",
                          error, sizeof(error)));
    assert(ship.heading == HEADING_SE);
    assert(ship.x == 24);
    assert(ship.y == 28);
    assert(ship.movement.drift == 0);

    ship = original;
    assert(movement_apply_trace(&ship, HEADING_E, 3, "1l1",
                                trace, 4, &trace_count,
                                error, sizeof(error)));
    assert(trace_count == 3);
    assert(trace[0].x == original.x + 1);
    assert(trace[0].heading == HEADING_E);
    assert(trace[1].heading == HEADING_NE);
    assert(trace[1].x == trace[0].x && trace[1].y == trace[0].y);
    assert(trace[2].x == original.x + 2);
    assert(trace[2].y == original.y - 1);
    assert(ship.x == trace[2].x && ship.y == trace[2].y);

    return 0;
}
