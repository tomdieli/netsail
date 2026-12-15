#include "netsail/messages.h"
#include "netsail/protocol.h"
#include "battle/contacts.h"
#include "movement.h"
#include "scenario.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void parse_encoded(int length, char *buffer,
                          struct NetSailMessage *message)
{
    assert(length > 0);
    assert(netsail_message_parse(buffer, (size_t)length, message));
}

int main(void)
{
    static const uint32_t owned_ship_ids[] = {0, 1};
    struct NetSailScenario *scenario;
    struct BattleView *battle;
    struct NetSailMessage message;
    char buffer[NETSAIL_MAX_FRAME_SIZE];
    char error[NETSAIL_MESSAGE_ERROR_LENGTH];
    int length;

    length = netsail_message_encode_join(buffer, sizeof(buffer));
    parse_encoded(length, buffer, &message);
    assert(message.type == NETSAIL_MESSAGE_JOIN);
    assert(message.version == NETSAIL_PROTOCOL_VERSION);

    length = netsail_message_encode_movement_order(
        buffer, sizeof(buffer), 1, 0, "l1r1");
    parse_encoded(length, buffer, &message);
    assert(message.type == NETSAIL_MESSAGE_MOVEMENT_ORDER);
    assert(message.turn == 1);
    assert(message.ship_id == 0);
    assert(strcmp(message.notation, "l1r1") == 0);

    scenario = netsail_scenario_load(NETSAIL_DEFAULT_SCENARIO,
                                     error, sizeof(error));
    assert(scenario != NULL);
    battle = netsail_scenario_battle(scenario);
    assert(battle->ship_count > 0);
    assert(battle->ship_count <= NETSAIL_MAX_SHIPS);
    assert(battle->ships[0].movement.ship_class == 5);
    assert(battle->ships[1].movement.battle_speed == 4);
    assert(battle->ships[1].movement.full_speed == 7);
    assert(battle->ships[1].movement.turning_ability == 3);
    assert(battle->ships[0].fire.guns[0] == 2);
    assert(battle->ships[1].fire.carronades[1] == 4);
    {
        unsigned moves;
        unsigned turns;

        battle->ships[0].heading = HEADING_SW;
        assert(movement_allowances(&battle->ships[0],
                                   HEADING_W, 3, &moves, &turns));
        assert(moves == 4);
        battle->ships[0].heading = HEADING_W;
        assert(movement_allowances(&battle->ships[0],
                                   HEADING_W, 3, &moves, &turns));
        assert(moves == 3);
        battle->ships[0].heading = HEADING_SE;
    }
    length = netsail_message_encode_welcome(
        buffer, sizeof(buffer), 0, owned_ship_ids,
        sizeof(owned_ship_ids) / sizeof(owned_ship_ids[0]), battle);
    parse_encoded(length, buffer, &message);
    assert(message.type == NETSAIL_MESSAGE_WELCOME);
    assert(message.player_id == 0);
    assert(message.owned_ship_count == 2);
    assert(message.owned_ship_ids[0] == 0);
    assert(message.owned_ship_ids[1] == 1);
    assert(message.turn == 1);
    assert(message.wind_from == HEADING_S);
    assert(message.wind_speed == 3);
    assert(strcmp(message.scenario, "Ranger vs. Drake") == 0);
    {
        static const uint32_t invalid_owned_ids[] = {0, 2};

        assert(netsail_message_encode_welcome(
                   buffer, sizeof(buffer), 0, invalid_owned_ids,
                   sizeof(invalid_owned_ids) /
                       sizeof(invalid_owned_ids[0]), battle) < 0);
    }

    {
        struct BattleView multi_ship_battle = *battle;
        struct ShipView ships[3];
        static const uint32_t multi_owned_ids[] = {0, 2};

        memcpy(ships, battle->ships, 2 * sizeof(*ships));
        ships[2] = battle->ships[1];
        ships[2].x = 30;
        multi_ship_battle.ships = ships;
        multi_ship_battle.ship_count = 3;

        length = netsail_message_encode_welcome(
            buffer, sizeof(buffer), 1, multi_owned_ids,
            sizeof(multi_owned_ids) / sizeof(multi_owned_ids[0]),
            &multi_ship_battle);
        parse_encoded(length, buffer, &message);
        assert(message.player_id == 1);
        assert(message.owned_ship_count == 2);
        assert(message.owned_ship_ids[1] == 2);

        length = netsail_message_encode_movement_resolved(
            buffer, sizeof(buffer), 1, 2, &multi_ship_battle);
        parse_encoded(length, buffer, &message);
        assert(message.ship_count == 3);
        assert(message.ships[2].id == 2);
        assert(message.ships[2].x == 30);
    }

    length = netsail_message_encode_order_ack(buffer, sizeof(buffer), 1, 0,
                                              0, "invalid movement order");
    parse_encoded(length, buffer, &message);
    assert(message.type == NETSAIL_MESSAGE_ORDER_ACK);
    assert(!message.accepted);
    assert(strcmp(message.reason, "invalid movement order") == 0);

    battle->ships[0].x = 21;
    battle->ships[0].y = 7;
    battle->ships[0].heading = HEADING_E;
    length = netsail_message_encode_movement_resolved(
        buffer, sizeof(buffer), 1, 2, battle);
    parse_encoded(length, buffer, &message);
    assert(message.type == NETSAIL_MESSAGE_MOVEMENT_RESOLVED);
    assert(message.turn == 1);
    assert(message.next_turn == 2);
    assert(message.ship_count == battle->ship_count);
    assert(message.ships[0].x == 21);
    assert(message.ships[0].heading == HEADING_E);

    assert(battle_foul_ships(battle->ships, battle->ship_count, 0, 1));
    length = netsail_message_encode_unfouling_order(
        buffer, sizeof(buffer), 2, 0, 1, 1);
    parse_encoded(length, buffer, &message);
    assert(message.type == NETSAIL_MESSAGE_UNFOULING_ORDER);
    assert(message.turn == 2);
    assert(message.ship_id == 0 && message.target_id == 1);
    assert(message.attempt);

    length = netsail_message_encode_unfouling_resolved(
        buffer, sizeof(buffer), 2, battle);
    parse_encoded(length, buffer, &message);
    assert(message.type == NETSAIL_MESSAGE_UNFOULING_RESOLVED);
    assert(message.turn == 2);
    assert((message.ships[0].fouled_with[0] & (UINT64_C(1) << 1)) != 0);
    assert((message.ships[1].fouled_with[0] & UINT64_C(1)) != 0);

    length = netsail_message_encode_grappling_order(
        buffer, sizeof(buffer), 2, 0, 1, 1);
    parse_encoded(length, buffer, &message);
    assert(message.type == NETSAIL_MESSAGE_GRAPPLING_ORDER);
    assert(message.turn == 2 && message.ship_id == 0);
    assert(message.target_id == 1 && message.attempt);

    assert(battle_grapple_ships(battle->ships, battle->ship_count, 0, 1));
    length = netsail_message_encode_grappling_started(
        buffer, sizeof(buffer), 2, battle);
    parse_encoded(length, buffer, &message);
    assert(message.type == NETSAIL_MESSAGE_GRAPPLING_STARTED);
    assert((message.ships[0].grappled_with[0] & (UINT64_C(1) << 1)) != 0);
    assert((message.ships[1].grappled_with[0] & UINT64_C(1)) != 0);

    length = netsail_message_encode_grappling_event(
        buffer, sizeof(buffer), 2, "Ranger grapples Drake.");
    parse_encoded(length, buffer, &message);
    assert(message.type == NETSAIL_MESSAGE_GRAPPLING_EVENT);
    assert(strcmp(message.report, "Ranger grapples Drake.") == 0);

    length = netsail_message_encode_grappling_resolved(
        buffer, sizeof(buffer), 2, battle);
    parse_encoded(length, buffer, &message);
    assert(message.type == NETSAIL_MESSAGE_GRAPPLING_RESOLVED);
    assert((message.ships[0].grappled_with[0] & (UINT64_C(1) << 1)) != 0);
    assert(battle_ungrapple_ships(battle->ships, battle->ship_count, 0, 1));

    length = netsail_message_encode_combat_order(
        buffer, sizeof(buffer), 2, 0, 1, 1, 'h');
    parse_encoded(length, buffer, &message);
    assert(message.type == NETSAIL_MESSAGE_COMBAT_ORDER);
    assert(message.turn == 2 && message.ship_id == 0);
    assert(message.side == 1 && message.fire && message.aim == 'h');

    length = netsail_message_encode_reload_order(
        buffer, sizeof(buffer), 2, 0, 1, SHOT_CHAIN);
    parse_encoded(length, buffer, &message);
    assert(message.type == NETSAIL_MESSAGE_RELOAD_ORDER);
    assert(message.turn == 2 && message.ship_id == 0);
    assert(message.side == 1 && message.ammo == SHOT_CHAIN);

    length = netsail_message_encode_combat_started(
        buffer, sizeof(buffer), 2, battle);
    parse_encoded(length, buffer, &message);
    assert(message.type == NETSAIL_MESSAGE_COMBAT_STARTED);
    assert(message.turn == 2);
    assert(message.ships[0].x == battle->ships[0].x);

    length = netsail_message_encode_combat_event(
        buffer, sizeof(buffer), 2, "Ranger fires on Drake.");
    parse_encoded(length, buffer, &message);
    assert(message.type == NETSAIL_MESSAGE_COMBAT_EVENT);
    assert(message.turn == 2);
    assert(strcmp(message.report, "Ranger fires on Drake.") == 0);

    length = netsail_message_encode_combat_resolved(
        buffer, sizeof(buffer), 2, 3, battle);
    parse_encoded(length, buffer, &message);
    assert(message.type == NETSAIL_MESSAGE_COMBAT_RESOLVED);
    assert(message.turn == 2 && message.next_turn == 3);
    assert(message.combat_ships[0].id == 0);
    assert(message.combat_ships[0].hull == battle->ships[0].fire.hull);
    assert(message.combat_ships[0].load[0] == battle->ships[0].fire.load[0]);

    length = netsail_message_encode_error(buffer, sizeof(buffer),
                                          "invalid message");
    parse_encoded(length, buffer, &message);
    assert(message.type == NETSAIL_MESSAGE_ERROR);
    assert(strcmp(message.reason, "invalid message") == 0);

    assert(!netsail_message_parse("{\"v\":2,\"type\":\"join\"}",
                                 strlen("{\"v\":2,\"type\":\"join\"}"),
                                 &message));
    {
        static const char duplicate_ship_ids[] =
            "{\"v\":2,\"type\":\"welcome\",\"scenario\":\"x\","
            "\"player_id\":0,\"turn\":1,\"wind_speed\":3,"
            "\"wind_from\":\"N\",\"owned_ship_ids\":[0,0]}";

        assert(!netsail_message_parse(duplicate_ship_ids,
                                     sizeof(duplicate_ship_ids) - 1,
                                     &message));
    }
    assert(!netsail_message_parse("{\"v\":1,\"type\":\"join\"} trailing",
                                 strlen("{\"v\":1,\"type\":\"join\"} trailing"),
                                 &message));
    {
        struct BattleView large_battle = *battle;
        struct ShipView *large_ships =
            calloc(NETSAIL_MAX_SHIPS, sizeof(*large_ships));
        size_t ship;

        assert(large_ships != NULL);
        for (ship = 0; ship < NETSAIL_MAX_SHIPS; ++ship) {
            large_ships[ship].bow_symbol = 'a';
            large_ships[ship].fire.load[0] = SHOT_EMPTY;
            large_ships[ship].fire.load[1] = SHOT_EMPTY;
        }
        large_battle.ships = large_ships;
        large_battle.ship_count = NETSAIL_MAX_SHIPS;
        length = netsail_message_encode_combat_resolved(
            buffer, sizeof(buffer), 2, 3, &large_battle);
        parse_encoded(length, buffer, &message);
        assert(message.ship_count == NETSAIL_MAX_SHIPS);
        free(large_ships);
    }
    {
        struct NetSailScenario *invalid =
            netsail_scenario_load("tests/fixtures/invalid_scenario.json",
                                  error, sizeof(error));

        assert(invalid == NULL);
        assert(error[0] != '\0');
    }

    puts("message tests passed");
    netsail_scenario_destroy(scenario);
    return 0;
}
