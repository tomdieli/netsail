#include "mock_battle.h"

/// This file contains a mock battle view for testing purposes. It defines a static battle view structure with predefined ship data and messages, 
//  which can be used in unit tests to simulate a battle scenario without requiring actual game logic or user input.
//  The mock_battle function returns a pointer to this static structure, allowing test cases to access the mock data easily.

static struct ShipView ships[] = {
    {
        .bow_symbol = 'a',
        .stern_symbol = '0',
        .heading = HEADING_E,
        .country = "United States",
        .name = "Resolute",
        .condition = "Sound",
        .x = 48,
        .y = 50,
        .movement = {3, 4, 6, 3, 0, 0, 0, 1, 0},
        .fire = {
            .quality = 5, .hull = 14, .max_hull = 14,
            .crew = {6, 4, 4}, .guns = {4, 4},
            .carronades = {6, 6}, .load = {SHOT_ROUND, SHOT_ROUND},
            .initial_load = {1, 1}, .loaded = {1, 1},
            .rigging = {5, 5, 5, 5}, .max_rigging = {5, 5, 5, 5}
        }
    },
    {
        .bow_symbol = 'b',
        .stern_symbol = '0',
        .heading = HEADING_W,
        .country = "Britain",
        .name = "Vanguard",
        .condition = "Rigging damaged",
        .x = 48,
        .y = 46,
        .movement = {3, 4, 6, 3, 1, 0, 0, 1, 0},
        .fire = {
            .quality = 4, .hull = 12, .max_hull = 12,
            .crew = {5, 4, 3}, .guns = {5, 5},
            .carronades = {2, 2}, .load = {SHOT_ROUND, SHOT_ROUND},
            .initial_load = {1, 1}, .loaded = {1, 1},
            .rigging = {4, 4, 4, 4}, .max_rigging = {4, 4, 4, 4}
        }
    },
    {
        .bow_symbol = 'f',
        .stern_symbol = '0',
        .heading = HEADING_W,
        .country = "France",
        .name = "Mistral",
        .condition = "Engaging",
        .x = 48,
        .y = 51,
        .movement = {4, 4, 7, 3, 0, 0, 0, 1, 0},
        .fire = {
            .quality = 4, .hull = 10, .max_hull = 10,
            .crew = {4, 4, 3}, .guns = {4, 4},
            .carronades = {2, 2}, .load = {SHOT_ROUND, SHOT_ROUND},
            .initial_load = {1, 1}, .loaded = {1, 1},
            .rigging = {4, 4, 4, 4}, .max_rigging = {4, 4, 4, 4}
        }
    }
};

static const char *const messages[] = {
    "The wind holds steady toward the west.",
    "Vanguard reports damage to the rigging.",
    "Mistral is closing on the American line."
};

static const struct BattleView battle = {
    .scenario = "Atlantic exercise",
    .active_country = "United States",
    .wind_direction = "W",
    .wind_from = HEADING_W,
    .turn = 12,
    .wind_speed = 4,
    .random_state = 0x4e657453U,
    .ships = ships,
    .ship_count = sizeof(ships) / sizeof(ships[0]),
    .messages = messages,
    .message_count = sizeof(messages) / sizeof(messages[0])
};

const struct BattleView *mock_battle(void)
{
    return &battle;
}
