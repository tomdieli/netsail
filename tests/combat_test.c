#include "rules/combat/combat.h"
#include "mock_battle.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void initialize_ship(struct ShipView *ship, const char *name,
                            enum Heading heading, unsigned x, unsigned y)
{
    memset(ship, 0, sizeof(*ship));
    ship->bow_symbol = name[0] == 'R' ? 'a' : 'b';
    ship->stern_symbol = '0';
    ship->name = name;
    ship->country = name;
    ship->heading = heading;
    ship->x = x;
    ship->y = y;
    ship->movement.ship_class = 3;
    ship->fire.quality = 5;
    ship->fire.hull = 12;
    ship->fire.max_hull = 12;
    ship->fire.crew[0] = 5;
    ship->fire.crew[1] = 4;
    ship->fire.crew[2] = 3;
    ship->fire.guns[0] = 24;
    ship->fire.guns[1] = 24;
    ship->fire.load[0] = SHOT_ROUND;
    ship->fire.load[1] = SHOT_ROUND;
    ship->fire.loaded[0] = 1;
    ship->fire.loaded[1] = 1;
    ship->fire.initial_load[0] = 1;
    ship->fire.initial_load[1] = 1;
    ship->fire.rigging[0] = 4;
    ship->fire.rigging[1] = 4;
    ship->fire.rigging[2] = 4;
    ship->fire.rigging[3] = 4;
}

static void test_raking_fire(void)
{
    struct ShipView ships[2];
    struct BattleView battle;
    struct FireOpportunity opportunity;
    char reason[128];
    char message[256];
    unsigned modifier;
    enum Heading target_headings[] = {HEADING_N, HEADING_NE};
    size_t i;

    for (i = 0; i < sizeof(target_headings) / sizeof(target_headings[0]); ++i) {
        int base_modifier;

        initialize_ship(&ships[0], "Resolute", HEADING_E, 48, 50);
        initialize_ship(&ships[1], "Vanguard", target_headings[i], 47, 46);
        memset(&battle, 0, sizeof(battle));
        battle.ships = ships;
        battle.ship_count = 2;
        battle.wind_speed = 3;
        battle.random_state = 1;

        assert(combat_find_opportunity(&battle, 0, 0, &opportunity,
                                       reason, sizeof(reason)));
        assert(opportunity.range == 3);
        assert(combat_is_raking(&ships[0], &ships[1]) == (i == 0));
        assert(combat_base_hit_modifier(&ships[0], &ships[1],
                                        &base_modifier));
        assert(base_modifier == (i == 0 ? 6 : 3));
        assert(combat_apply_fire(&battle, 0, &opportunity, FIRE_RIGGING,
                                 message, sizeof(message)));
        if (i == 0) {
            assert(strstr(message, "STERN RAKE+1") != NULL);
            modifier = 11;
        } else {
            assert(strstr(message, "NORMAL") != NULL);
            modifier = 7;
        }
        {
            char expected[32];

            snprintf(expected, sizeof(expected), "hit %u", modifier);
            assert(strstr(message, expected) != NULL);
        }
    }
}

static void test_ranger_drake_rake_geometry(void)
{
    struct ShipView ships[2];
    struct BattleView battle;
    struct FireOpportunity opportunity;
    char reason[128];
    char message[256];

    initialize_ship(&ships[0], "Ranger", HEADING_E, 31, 9);
    initialize_ship(&ships[1], "Drake", HEADING_S, 31, 7);
    memset(&battle, 0, sizeof(battle));
    battle.ships = ships;
    battle.ship_count = 2;
    battle.wind_speed = 3;
    battle.random_state = 1;

    assert(combat_range(&ships[0], &ships[1]) == 2);
    assert(strcmp(combat_relative_bearing(&ships[0], &ships[1]),
                  "port beam") == 0);
    assert(!combat_is_raking(&ships[0], &ships[1]));
    assert(combat_find_opportunity(&battle, 0, 0, &opportunity,
                                   reason, sizeof(reason)));
    assert(opportunity.target == 1);
    assert(opportunity.range == 2);
    assert(combat_apply_fire(&battle, 0, &opportunity, FIRE_RIGGING,
                             message, sizeof(message)));
    assert(strstr(message, "port>") != NULL);
}

int main(void)
{
    const struct BattleView *mock = mock_battle();
    struct ShipView ships[2];
    struct BattleView battle;
    struct FireOpportunity opportunity;
    char reason[128];
    char message[256];
    unsigned random_before_fire;
    unsigned target_hull_before_fire;
    size_t target_before_fire;
    unsigned side;
    int found = 0;
    unsigned x;
    unsigned y;

    assert(combat_range(&mock->ships[0], &mock->ships[2]) <
           combat_range(&mock->ships[0], &mock->ships[1]));
    assert(combat_in_boarding_range(mock, 0, 2));

    initialize_ship(&ships[0], "Resolute", HEADING_E, 48, 50);
    initialize_ship(&ships[1], "Vanguard", HEADING_W, 48, 46);
    assert(combat_range(&ships[0], &ships[1]) == 4);
    {
        struct BattleView range_battle;

        memset(&range_battle, 0, sizeof(range_battle));
        range_battle.ships = ships;
        range_battle.ship_count = 2;
        assert(!combat_in_boarding_range(&range_battle, 0, 1));
        assert(!combat_has_boarding_target(&range_battle, 0));
        assert(!combat_has_boarding_target(&range_battle, 2));
        ships[1].x = ships[0].x;
        ships[1].y = ships[0].y + 1;
        assert(combat_in_boarding_range(&range_battle, 0, 1));
        assert(combat_has_boarding_target(&range_battle, 0));
        ships[1].x = 48;
        ships[1].y = 46;
    }
    assert(strcmp(combat_relative_bearing(&ships[0], &ships[1]),
                  "port beam") == 0);
    ships[0].heading = HEADING_W;
    assert(strcmp(combat_relative_bearing(&ships[0], &ships[1]),
                  "starboard beam") == 0);
    ships[0].heading = HEADING_E;

    combat_update_status(&ships[1]);
    assert(strcmp(ships[1].combat_status,
                  "Hull 12/12; crew 5/4/3") == 0);

    memset(&battle, 0, sizeof(battle));
    battle.ships = ships;
    battle.ship_count = 2;
    battle.wind_speed = 3;
    battle.random_state = 1;

    for (x = 44; x <= 52 && !found; ++x) {
        for (y = 46; y <= 54 && !found; ++y) {
            ships[1].x = x;
            ships[1].y = y;
            for (side = 0; side < 2; ++side) {
                if (combat_find_opportunity(&battle, 0, side, &opportunity,
                                            reason, sizeof(reason))) {
                    found = 1;
                    break;
                }
            }
        }
    }
    assert(found);
    random_before_fire = battle.random_state;
    target_before_fire = opportunity.target;
    target_hull_before_fire = ships[target_before_fire].fire.hull;
    assert(!combat_apply_fire(&battle, 0, &opportunity, FIRE_HOLD,
                              message, sizeof(message)));
    assert(battle.random_state == random_before_fire);
    assert(ships[0].fire.loaded[opportunity.side]);
    assert(ships[target_before_fire].fire.hull == target_hull_before_fire);
    assert(combat_apply_fire(&battle, 0, &opportunity, FIRE_RIGGING,
                             message, sizeof(message)));
    assert(!ships[0].fire.loaded[opportunity.side]);
    assert(battle.random_state != random_before_fire);
    assert(strstr(message, "round shot") != NULL);
    assert(strstr(message, "port>") != NULL);
    assert(strstr(message, "hit ") != NULL);
    assert(strstr(message, "roll ") != NULL);
    assert(strstr(message, "aim r") != NULL);
    assert(strstr(message, "aim r H") != NULL);
    assert(strstr(message, " G") != NULL);
    assert(strstr(message, " C") != NULL);
    assert(strstr(message, " R") != NULL);

    test_raking_fire();
    test_ranger_drake_rake_geometry();
    return 0;
}
