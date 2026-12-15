#include "netsail/messages.h"
#include "netsail/protocol.h"
#include "scenario.h"

#include "battle/contacts.h"
#include "battle_helpers.h"
#include "command.h"
#include "rules/combat/combat.h"
#include "curses_display.h"
#include "curses_input.h"
#include "curses_ship_reports.h"
#include "movement.h"

#include <ctype.h>
#include <errno.h>
#include <netdb.h>
#include <ncurses.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static int connect_server(const char *host, const char *port)
{
    struct addrinfo hints;
    struct addrinfo *addresses = NULL;
    struct addrinfo *address;
    int connection = -1;
    int error;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    error = getaddrinfo(host, port, &hints, &addresses);
    if (error != 0) {
        fprintf(stderr, "getaddrinfo: %s\n", gai_strerror(error));
        return -1;
    }

    for (address = addresses; address != NULL; address = address->ai_next) {
        connection = socket(address->ai_family, address->ai_socktype,
                            address->ai_protocol);
        if (connection < 0)
            continue;
        if (connect(connection, address->ai_addr, address->ai_addrlen) == 0)
            break;
        close(connection);
        connection = -1;
    }
    freeaddrinfo(addresses);
    return connection;
}

static int send_payload(int connection, int length, const char *payload)
{
    if (length < 0 ||
        netsail_write_frame(connection, payload, (uint32_t)length) < 0) {
        perror("write frame");
        return 0;
    }
    return 1;
}

static int send_join(int connection)
{
    char payload[NETSAIL_MAX_FRAME_SIZE];
    int length = netsail_message_encode_join(payload, sizeof(payload));

    return send_payload(connection, length, payload);
}

static int send_movement_order(int connection, uint32_t turn,
                               uint32_t ship_id, const char *notation)
{
    char payload[NETSAIL_MAX_FRAME_SIZE];
    int length = netsail_message_encode_movement_order(
        payload, sizeof(payload), turn, ship_id, notation);

    return send_payload(connection, length, payload);
}

static int send_unfouling_order(int connection, uint32_t turn,
                               uint32_t ship_id, uint32_t target_id,
                               int attempt)
{
    char payload[NETSAIL_MAX_FRAME_SIZE];
    int length = netsail_message_encode_unfouling_order(
        payload, sizeof(payload), turn, ship_id, target_id, attempt);

    return send_payload(connection, length, payload);
}

static int send_combat_order(int connection, uint32_t turn,
                             uint32_t ship_id, unsigned side,
                             int fire, char aim)
{
    char payload[NETSAIL_MAX_FRAME_SIZE];
    int length = netsail_message_encode_combat_order(
        payload, sizeof(payload), turn, ship_id, side, fire, aim);

    return send_payload(connection, length, payload);
}

static int send_reload_order(int connection, uint32_t turn,
                             uint32_t ship_id, unsigned side,
                             enum ShotType ammo)
{
    char payload[NETSAIL_MAX_FRAME_SIZE];
    int length = netsail_message_encode_reload_order(
        payload, sizeof(payload), turn, ship_id, side, ammo);

    return send_payload(connection, length, payload);
}

static enum ShotType command_ammo_shot(enum Ammo ammo)
{
    switch (ammo) {
    case AMMO_GRAPE: return SHOT_GRAPE;
    case AMMO_CHAIN: return SHOT_CHAIN;
    case AMMO_ROUND: return SHOT_ROUND;
    case AMMO_DOUBLE: return SHOT_DOUBLE;
    }
    return SHOT_EMPTY;
}

static int receive_message(int connection, struct NetSailMessage *message)
{
    unsigned char payload[NETSAIL_MAX_FRAME_SIZE];
    uint32_t length;
    int result = netsail_read_frame(connection, payload, sizeof(payload),
                                    &length);

    if (result <= 0) {
        if (result < 0)
            perror("read frame");
        else
            fprintf(stderr, "server closed the connection\n");
        return 0;
    }
    if (!netsail_message_parse(payload, length, message)) {
        fprintf(stderr, "server sent an invalid JSON protocol message\n");
        return 0;
    }
    return 1;
}

static int apply_unfouling_update(struct BattleView *battle,
                                  const struct NetSailMessage *message)
{
    unsigned char updated[NETSAIL_MAX_SHIPS] = {0};
    size_t i;

    if (message->type != NETSAIL_MESSAGE_UNFOULING_RESOLVED ||
        message->turn != battle->turn ||
        message->ship_count != battle->ship_count)
        return 0;
    for (i = 0; i < message->ship_count; ++i) {
        const struct NetSailShipPosition *position = &message->ships[i];

        if (position->id >= battle->ship_count || updated[position->id])
            return 0;
        updated[position->id] = 1;
    }
    for (i = 0; i < battle->ship_count; ++i) {
        if (!updated[i])
            return 0;
    }
    for (i = 0; i < battle->ship_count; ++i) {
        memcpy(battle->ships[i].fouled_with,
               message->ships[i].fouled_with,
               sizeof(battle->ships[i].fouled_with));
        memcpy(battle->ships[i].grappled_with,
               message->ships[i].grappled_with,
               sizeof(battle->ships[i].grappled_with));
    }
    return 1;
}

static int apply_grappling_update(struct BattleView *battle,
                                  const struct NetSailMessage *message,
                                  enum NetSailMessageType expected_type)
{
    unsigned char updated[NETSAIL_MAX_SHIPS] = {0};
    struct NetSailShipPosition positions[NETSAIL_MAX_SHIPS];
    size_t i;

    if (message->type != expected_type || message->turn != battle->turn ||
        message->ship_count != battle->ship_count)
        return 0;
    for (i = 0; i < message->ship_count; ++i) {
        const struct NetSailShipPosition *position = &message->ships[i];

        if (position->id >= battle->ship_count || updated[position->id])
            return 0;
        updated[position->id] = 1;
        positions[position->id] = *position;
    }
    for (i = 0; i < battle->ship_count; ++i) {
        if (!updated[i])
            return 0;
    }
    for (i = 0; i < battle->ship_count; ++i) {
        battle->ships[i].x = positions[i].x;
        battle->ships[i].y = positions[i].y;
        battle->ships[i].heading = positions[i].heading;
        memcpy(battle->ships[i].fouled_with,
               positions[i].fouled_with,
               sizeof(battle->ships[i].fouled_with));
        memcpy(battle->ships[i].grappled_with,
               positions[i].grappled_with,
               sizeof(battle->ships[i].grappled_with));
    }
    return 1;
}

static int apply_combat_start(struct BattleView *battle,
                              const struct NetSailMessage *message)
{
    unsigned char updated[NETSAIL_MAX_SHIPS] = {0};
    struct NetSailShipPosition positions[NETSAIL_MAX_SHIPS];
    size_t i;

    if (message->type != NETSAIL_MESSAGE_COMBAT_STARTED ||
        message->turn != battle->turn ||
        message->ship_count != battle->ship_count)
        return 0;
    for (i = 0; i < message->ship_count; ++i) {
        const struct NetSailShipPosition *position = &message->ships[i];

        if (position->id >= battle->ship_count || updated[position->id])
            return 0;
        updated[position->id] = 1;
        positions[position->id] = *position;
    }
    for (i = 0; i < battle->ship_count; ++i) {
        if (!updated[i])
            return 0;
    }
    for (i = 0; i < battle->ship_count; ++i) {
        battle->ships[i].x = positions[i].x;
        battle->ships[i].y = positions[i].y;
        battle->ships[i].heading = positions[i].heading;
        memcpy(battle->ships[i].fouled_with,
               positions[i].fouled_with,
               sizeof(battle->ships[i].fouled_with));
        memcpy(battle->ships[i].grappled_with,
               positions[i].grappled_with,
               sizeof(battle->ships[i].grappled_with));
    }
    return 1;
}

static int apply_combat_update(struct BattleView *battle,
                               const struct NetSailMessage *message)
{
    unsigned char updated[NETSAIL_MAX_SHIPS] = {0};
    size_t i;

    if (message->type != NETSAIL_MESSAGE_COMBAT_RESOLVED ||
        message->turn != battle->turn ||
        message->next_turn != battle->turn + 1 ||
        message->ship_count != battle->ship_count)
        return 0;
    for (i = 0; i < message->ship_count; ++i) {
        const struct NetSailShipCombat *state =
            &message->combat_ships[i];

        if (state->id >= battle->ship_count || updated[state->id])
            return 0;
        updated[state->id] = 1;
    }
    for (i = 0; i < battle->ship_count; ++i) {
        const struct NetSailShipCombat *state =
            &message->combat_ships[i];
        struct FireProfile *fire;
        size_t side;

        if (!updated[i] || state->id != i)
            return 0;
        fire = &battle->ships[i].fire;
        battle->ships[i].bow_symbol = state->bow_symbol;
        fire->hull = state->hull;
        memcpy(fire->crew, state->crew, sizeof(fire->crew));
        memcpy(fire->guns, state->guns, sizeof(fire->guns));
        memcpy(fire->carronades, state->carronades,
               sizeof(fire->carronades));
        memcpy(fire->load, state->load, sizeof(fire->load));
        memcpy(fire->initial_load, state->initial_load,
               sizeof(fire->initial_load));
        memcpy(fire->loaded, state->loaded, sizeof(fire->loaded));
        memcpy(fire->rigging, state->rigging, sizeof(fire->rigging));
        fire->prize_crew = state->prize_crew;
        fire->captured = state->captured;
        fire->struck = state->struck;
        for (side = 0; side < 2; ++side) {
            if ((unsigned)fire->load[side] > SHOT_DOUBLE)
                return 0;
        }
        combat_update_status(&battle->ships[i]);
    }
    battle->turn = message->next_turn;
    return 1;
}

static int submit_combat_orders(
    int connection, struct BattleView *battle, struct CursesDisplay *display,
    uint32_t player_id, const uint32_t owned_ship_ids[],
    size_t owned_ship_count, char *status, size_t status_capacity)
{
    uint32_t owners[NETSAIL_MAX_SHIPS];
    size_t legal_orders = 0;
    size_t owned;
    struct NetSailMessage update;

    for (owned = 0; owned < battle->ship_count; ++owned)
        owners[owned] = UINT32_MAX;
    for (owned = 0; owned < owned_ship_count; ++owned)
        owners[owned_ship_ids[owned]] = player_id;

    for (owned = 0; owned < owned_ship_count; ++owned) {
        unsigned side;
        size_t ship_id = owned_ship_ids[owned];

        for (side = 0; side < 2; ++side) {
            struct FireOpportunity opportunity;

            if (combat_find_opportunity_for_player(
                    battle, ship_id, side, owners, player_id, &opportunity,
                    NULL, 0) ||
                combat_can_reload(&battle->ships[ship_id], side))
                ++legal_orders;
        }
    }
    if (legal_orders == 0) {
        snprintf(status, status_capacity,
                 "No legal shots or reloads; Combat skipped.");
        curses_display_log_append(display, status);
        curses_display_draw(battle, display, status);
    } else {
        for (owned = 0; owned < owned_ship_count; ++owned) {
            uint32_t ship_id = owned_ship_ids[owned];
            unsigned side;

            battle->active_ship_index = ship_id;
            battle->has_active_ship = 1;
            battle->active_country = battle->ships[ship_id].country;
            for (side = 0; side < 2; ++side) {
                struct FireOpportunity opportunity;
                int fire = 0;
                char aim = 'n';
                int key;

                if (!combat_find_opportunity_for_player(
                        battle, ship_id, side, owners, player_id,
                        &opportunity, NULL, 0)) {
                    if (!combat_can_reload(&battle->ships[ship_id], side))
                        continue;
                    for (;;) {
                        snprintf(status, status_capacity,
                                 "Combat: %s %s broadside is empty; "
                                 "r reload, n skip, q quit.",
                                 battle->ships[ship_id].name,
                                 side == 0 ? "port" : "starboard");
                        curses_display_draw(battle, display, status);
                        key = getch();
                        if (key == KEY_RESIZE)
                            continue;
                        if (key == 'q' || key == 'Q')
                            return -1;
                        if (key == 'r' || key == 'R')
                            break;
                        if (key == 27 || key == 'n' || key == 'N')
                            break;
                    }
                    if (key == 'r' || key == 'R') {
                        struct Command command;

                        if (!command_begin(&command, 'l') ||
                            !command_set_side(&command,
                                side == 0 ? SIDE_LEFT : SIDE_RIGHT))
                            return 0;
                        snprintf(status, status_capacity,
                                 "Reload %s broadside of %s; choose ammunition.",
                                 side == 0 ? "port" : "starboard",
                                 battle->ships[ship_id].name);
                        curses_display_draw(battle, display, status);
                        if (curses_input_collect(battle, &command)) {
                            if (!send_reload_order(
                                    connection, battle->turn,
                                    (uint32_t)ship_id, side,
                                    command_ammo_shot(command.ammo)))
                                return 0;
                            if (!receive_message(connection, &update))
                                return 0;
                            if (update.type != NETSAIL_MESSAGE_ORDER_ACK ||
                                update.turn != battle->turn ||
                                update.ship_id != ship_id) {
                                snprintf(status, status_capacity,
                                         "Unexpected reload response.");
                                curses_display_log_append(display, status);
                                return 0;
                            }
                            if (!update.accepted) {
                                snprintf(status, status_capacity,
                                         "Reload order rejected: %s",
                                         update.reason);
                                curses_display_log_append(display, status);
                                return 0;
                            }
                            continue;
                        }
                    }
                    if (!send_combat_order(connection, battle->turn,
                                           (uint32_t)ship_id, side, 0, 'n'))
                        return 0;
                    if (!receive_message(connection, &update))
                        return 0;
                    if (update.type != NETSAIL_MESSAGE_ORDER_ACK ||
                        update.turn != battle->turn ||
                        update.ship_id != ship_id) {
                        snprintf(status, status_capacity,
                                 "Unexpected combat response.");
                        curses_display_log_append(display, status);
                        return 0;
                    }
                    if (!update.accepted) {
                        snprintf(status, status_capacity, "Combat order rejected: %s",
                                 update.reason);
                        curses_display_log_append(display, status);
                        return 0;
                    }
                    continue;
                }
                for (;;) {
                    snprintf(status, status_capacity,
                             "Combat: %s vs %s (%s); %s.",
                             battle->ships[ship_id].name,
                             battle->ships[opportunity.target].name,
                             side == 0 ? "port" : "starboard",
                             opportunity.choose_aim
                                 ? "h/r aim, n holds, q quits"
                                 : "y fires, n holds, q quits");
                    curses_display_draw(battle, display, status);
                    key = getch();
                    if (key == KEY_RESIZE)
                        continue;
                    if (key == 'q' || key == 'Q')
                        return -1;
                    if (key == 27 || key == 'n' || key == 'N')
                        break;
                    if (opportunity.choose_aim &&
                        (key == 'h' || key == 'H' ||
                         key == 'r' || key == 'R')) {
                        fire = 1;
                        aim = (char)tolower((unsigned char)key);
                        break;
                    }
                    if (!opportunity.choose_aim &&
                        (key == 'y' || key == 'Y')) {
                        fire = 1;
                        aim = 'r';
                        break;
                    }
                }
                if (!send_combat_order(connection, battle->turn, ship_id,
                                       side, fire, aim))
                    return 0;
                if (!receive_message(connection, &update))
                    return 0;
                if (update.type != NETSAIL_MESSAGE_ORDER_ACK ||
                    update.turn != battle->turn ||
                    update.ship_id != ship_id) {
                    snprintf(status, status_capacity,
                             "Unexpected combat response.");
                    curses_display_log_append(display, status);
                    return 0;
                }
                if (!update.accepted) {
                    snprintf(status, status_capacity, "Combat order rejected: %s",
                             update.reason);
                    curses_display_log_append(display, status);
                    return 0;
                }
            }
        }
        snprintf(status, status_capacity,
                 "Combat orders submitted; waiting for resolution.");
        curses_display_log_append(display, status);
        curses_display_draw(battle, display, status);
    }
    for (;;) {
        if (!receive_message(connection, &update))
            return 0;
        if (update.type == NETSAIL_MESSAGE_COMBAT_EVENT &&
            update.turn == battle->turn) {
            curses_display_log_append(display, update.report);
            continue;
        }
        if (!apply_combat_update(battle, &update)) {
            snprintf(status, status_capacity,
                     "Server sent an invalid combat update.");
            curses_display_log_append(display, status);
            return 0;
        }
        break;
    }
    snprintf(status, status_capacity,
             "Combat resolved; Turn %u begins.", battle->turn);
    curses_display_log_append(display, status);
    return 1;
}

static int submit_unfouling_orders(
    int connection, struct BattleView *battle, struct CursesDisplay *display,
    const uint32_t owned_ship_ids[], size_t owned_ship_count,
    char *status, size_t status_capacity)
{
    size_t owned;

    for (owned = 0; owned < owned_ship_count; ++owned) {
        uint32_t ship_id = owned_ship_ids[owned];
        size_t target;

        battle->active_ship_index = ship_id;
        battle->has_active_ship = 1;
        battle->active_country = battle->ships[ship_id].country;
        for (target = 0; target < battle->ship_count; ++target) {
            int accepted = 0;

            if (!battle_ships_are_fouled(battle->ships, battle->ship_count,
                                         ship_id, target))
                continue;
            while (!accepted) {
                struct Command command;

                snprintf(status, status_capacity,
                         "Unfouling: %s with %s; choose whether to attempt.",
                         battle->ships[ship_id].name,
                         battle->ships[target].name);
                curses_display_draw(battle, display, status);
                if (!command_begin(&command, 'u') ||
                    !command_set_target(&command, (uint32_t)target))
                    return 0;
                if (!curses_input_collect(battle, &command))
                    continue;
                if (!send_unfouling_order(connection, battle->turn, ship_id,
                                          (uint32_t)target,
                                          command.choice == 'y'))
                    return 0;
                {
                    struct NetSailMessage reply;

                    if (!receive_message(connection, &reply))
                        return 0;
                    if (reply.type != NETSAIL_MESSAGE_ORDER_ACK ||
                        reply.turn != battle->turn ||
                        reply.ship_id != ship_id) {
                        snprintf(status, status_capacity,
                                 "Unexpected unfouling response.");
                        curses_display_log_append(display, status);
                        return 0;
                    }
                    if (!reply.accepted) {
                        snprintf(status, status_capacity,
                                 "Unfouling order rejected: %s",
                                 reply.reason);
                        curses_display_log_append(display, status);
                        continue;
                    }
                }
                accepted = 1;
            }
        }
    }
    snprintf(status, status_capacity,
             "Unfouling orders submitted; waiting for the server.");
    curses_display_draw(battle, display, status);
    {
        struct NetSailMessage update;

        if (!receive_message(connection, &update))
            return 0;
        if (!apply_unfouling_update(battle, &update)) {
            snprintf(status, status_capacity,
                     "Server sent an invalid unfouling update.");
            curses_display_log_append(display, status);
            return 0;
        }
    }
    return 1;
}

static int send_grappling_order(int connection, uint32_t turn,
                                uint32_t ship_id, uint32_t target_id,
                                int attempt)
{
    char payload[NETSAIL_MAX_FRAME_SIZE];
    int length = netsail_message_encode_grappling_order(
        payload, sizeof(payload), turn, ship_id, target_id, attempt);

    return send_payload(connection, length, payload);
}

static int submit_grappling_orders(
    int connection, struct BattleView *battle, struct CursesDisplay *display,
    const uint32_t owned_ship_ids[], size_t owned_ship_count,
    char *status, size_t status_capacity)
{
    size_t owned;
    struct NetSailMessage update;

    for (owned = 0; owned < owned_ship_count; ++owned) {
        uint32_t ship_id = owned_ship_ids[owned];
        size_t target;

        battle->active_ship_index = ship_id;
        battle->has_active_ship = 1;
        battle->active_country = battle->ships[ship_id].country;
        for (target = 0; target < battle->ship_count; ++target) {
            int grappled;
            int range;
            int accepted = 0;

            if (ship_id == target)
                continue;
            grappled = battle_ships_are_grappled(
                battle->ships, battle->ship_count, ship_id, target);
            range = combat_range(&battle->ships[ship_id],
                                 &battle->ships[target]);
            if (!grappled && (range < 0 || range > 1))
                continue;
            while (!accepted) {
                struct Command command;

                snprintf(status, status_capacity,
                         "Grappling: %s with %s; choose whether to attempt.",
                         battle->ships[ship_id].name,
                         battle->ships[target].name);
                curses_display_draw(battle, display, status);
                if (!command_begin(&command, 'g') ||
                    !command_set_target(&command, (uint32_t)target))
                    return 0;
                if (!curses_input_collect(battle, &command))
                    continue;
                if (!send_grappling_order(
                        connection, battle->turn, ship_id,
                        (uint32_t)target,
                        command.choice == (grappled ? 'u' : 'g')))
                    return 0;
                if (!receive_message(connection, &update))
                    return 0;
                if (update.type != NETSAIL_MESSAGE_ORDER_ACK ||
                    update.turn != battle->turn ||
                    update.ship_id != ship_id) {
                    snprintf(status, status_capacity,
                             "Unexpected grappling response.");
                    curses_display_log_append(display, status);
                    return 0;
                }
                if (!update.accepted) {
                    snprintf(status, status_capacity,
                             "Grappling order rejected: %s", update.reason);
                    curses_display_log_append(display, status);
                    return 0;
                }
                accepted = 1;
            }
        }
    }
    snprintf(status, status_capacity,
             "Grappling orders submitted; waiting for resolution.");
    curses_display_log_append(display, status);
    curses_display_draw(battle, display, status);
    for (;;) {
        if (!receive_message(connection, &update))
            return 0;
        if (update.type == NETSAIL_MESSAGE_GRAPPLING_EVENT &&
            update.turn == battle->turn) {
            curses_display_log_append(display, update.report);
            continue;
        }
        if (!apply_grappling_update(
                battle, &update, NETSAIL_MESSAGE_GRAPPLING_RESOLVED)) {
            snprintf(status, status_capacity,
                     "Server sent an invalid Grappling update.");
            curses_display_log_append(display, status);
            return 0;
        }
        break;
    }
    return 1;
}

static int run_client(int connection, const char *scenario_path)
{
    struct NetSailScenario *scenario;
    struct BattleView *battle;
    struct NetSailMessage message;
    struct CursesDisplay display;
    char status[256];
    char active_label[128];
    char error[NETSAIL_MESSAGE_ERROR_LENGTH];
    uint32_t owned_ship_ids[NETSAIL_MAX_SHIPS];
    size_t owned_ship_count;
    uint32_t player_id;
    size_t owned_ship;
    int key;
    int result = EXIT_FAILURE;

    scenario = netsail_scenario_load(scenario_path, error, sizeof(error));
    if (scenario == NULL) {
        fprintf(stderr, "could not load scenario: %s\n", error);
        return EXIT_FAILURE;
    }
    battle = netsail_scenario_battle(scenario);
    if (battle->ship_count == 0 ||
        battle->ship_count > NETSAIL_MAX_SHIPS) {
        fprintf(stderr, "scenario has too many ships for the network protocol\n");
        netsail_scenario_destroy(scenario);
        return EXIT_FAILURE;
    }
    if (!send_join(connection) || !receive_message(connection, &message)) {
        netsail_scenario_destroy(scenario);
        return EXIT_FAILURE;
    }
    if (message.type == NETSAIL_MESSAGE_ERROR) {
        fprintf(stderr, "server error: %s\n", message.reason);
        netsail_scenario_destroy(scenario);
        return EXIT_FAILURE;
    }
    if (message.type != NETSAIL_MESSAGE_WELCOME ||
        strcmp(message.scenario, battle->scenario) != 0 ||
        message.player_id >= battle->ship_count ||
        message.owned_ship_count == 0) {
        fprintf(stderr, "server sent an incompatible welcome message\n");
        netsail_scenario_destroy(scenario);
        return EXIT_FAILURE;
    }
    for (owned_ship = 0; owned_ship < message.owned_ship_count; ++owned_ship) {
        size_t previous;
        uint32_t ship_id = message.owned_ship_ids[owned_ship];

        if (ship_id >= battle->ship_count) {
            fprintf(stderr, "server assigned a ship outside this scenario\n");
            netsail_scenario_destroy(scenario);
            return EXIT_FAILURE;
        }
        for (previous = 0; previous < owned_ship; ++previous) {
            if (message.owned_ship_ids[previous] == ship_id) {
                fprintf(stderr, "server assigned a ship more than once\n");
                netsail_scenario_destroy(scenario);
                return EXIT_FAILURE;
            }
        }
    }
    owned_ship_count = message.owned_ship_count;
    memcpy(owned_ship_ids, message.owned_ship_ids,
           owned_ship_count * sizeof(*owned_ship_ids));
    player_id = message.player_id;
    battle->turn = message.turn;
    battle->wind_from = message.wind_from;
    battle->wind_speed = message.wind_speed;

    if (initscr() == NULL) {
        fprintf(stderr, "could not initialize curses\n");
        netsail_scenario_destroy(scenario);
        return EXIT_FAILURE;
    }
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    curses_display_log_init(&display, battle);
    if (!curses_display_set_owned_ship_ids(&display, owned_ship_ids,
                                           owned_ship_count,
                                           battle->ship_count)) {
        endwin();
        fprintf(stderr, "server assigned an invalid ship ownership list\n");
        netsail_scenario_destroy(scenario);
        return EXIT_FAILURE;
    }
    snprintf(status, sizeof(status),
             "Connected as player %u; movement is server-authoritative.",
             player_id);
    curses_display_log_append(&display, status);

    for (;;) {
        if (!submit_unfouling_orders(connection, battle, &display,
                                     owned_ship_ids, owned_ship_count,
                                     status, sizeof(status)))
            break;
        for (owned_ship = 0; owned_ship < owned_ship_count; ++owned_ship) {
            uint32_t ship_id = owned_ship_ids[owned_ship];
            int order_accepted = 0;

            if (!movement_order_required(&battle->ships[ship_id],
                                         battle->wind_from,
                                         battle->wind_speed))
                continue;
            battle->active_ship_index = ship_id;
            battle->has_active_ship = 1;
            snprintf(active_label, sizeof(active_label), "Player %u / %s",
                     player_id, battle->ships[ship_id].country);
            battle->active_country = active_label;
            snprintf(status, sizeof(status),
                     "Movement: %s; press m to enter an order, q to quit.",
                     battle->ships[ship_id].name);
            while (!order_accepted) {
                struct Command command;

                curses_display_draw(battle, &display, status);
                key = getch();
                if (key == KEY_RESIZE)
                    continue;
                if (key == KEY_UP || key == KEY_DOWN) {
                    int direction = key == KEY_UP ? -1 : 1;

                    snprintf(status, sizeof(status),
                             curses_display_fleet_scroll(&display, direction)
                                 ? "Owned ship card changed."
                                 : "No more owned ships in that direction.");
                    continue;
                }
                if (key == 'q' || key == 'Q') {
                    result = EXIT_SUCCESS;
                    goto finished;
                }
                if (key == '?') {
                    snprintf(status, sizeof(status),
                             "i nearest, I all ships, F find; Up/Down browse; "
                             "m moves; q quits.");
                    continue;
                }
                if (key == 'i' || key == 'I') {
                    curses_ship_report_inspect(
                        battle, &display, ship_id, key == 'I');
                    snprintf(status, sizeof(status),
                             key == 'i'
                                 ? "Nearest other-player ships added to log."
                                 : "Other-player ship list added to log.");
                    continue;
                }
                if (key == 'F') {
                    if (!command_begin(&command, (char)key)) {
                        snprintf(status, sizeof(status),
                                 "Could not start ship search.");
                        continue;
                    }
                    snprintf(status, sizeof(status),
                             "Find ship by code (e.g. a? or a0); Esc cancels.");
                    curses_display_draw(battle, &display, status);
                    if (!curses_input_collect(battle, &command)) {
                        snprintf(status, sizeof(status),
                                 "Find cancelled; battle unchanged.");
                        continue;
                    }
                    (void)curses_ship_report_find(
                        battle, &display, command.text, status,
                        sizeof(status));
                    continue;
                }
                if (key != 'm' || !command_begin(&command, (char)key)) {
                    snprintf(status, sizeof(status),
                             "Ship %u: press m to enter movement, q to quit.",
                             ship_id);
                    continue;
                }
                if (!curses_input_collect(battle, &command)) {
                    snprintf(status, sizeof(status),
                             "Movement order cancelled.");
                    continue;
                }
                if (!send_movement_order(connection, battle->turn, ship_id,
                                         command.text))
                    goto finished;
                snprintf(status, sizeof(status),
                         "Order submitted for ship %u; awaiting confirmation.",
                         ship_id);
                curses_display_log_append(&display, status);
                curses_display_draw(battle, &display, status);

                if (!receive_message(connection, &message))
                    goto finished;
                if (message.type == NETSAIL_MESSAGE_ERROR) {
                    snprintf(status, sizeof(status), "Server error: %s",
                             message.reason);
                    curses_display_log_append(&display, status);
                    goto finished;
                }
                if (message.type != NETSAIL_MESSAGE_ORDER_ACK ||
                    message.turn != battle->turn ||
                    message.ship_id != ship_id) {
                    snprintf(status, sizeof(status),
                             "Unexpected server response.");
                    curses_display_log_append(&display, status);
                    goto finished;
                }
                if (!message.accepted) {
                    snprintf(status, sizeof(status),
                             "Movement rejected: %s", message.reason);
                    curses_display_log_append(&display, status);
                    continue;
                }
                order_accepted = 1;
            }
        }

        snprintf(status, sizeof(status),
                 "Movement orders submitted; entering Grappling.");
        curses_display_log_append(&display, status);
        curses_display_draw(battle, &display, status);
        if (!receive_message(connection, &message))
            break;
        if (!apply_grappling_update(
                battle, &message, NETSAIL_MESSAGE_GRAPPLING_STARTED)) {
            snprintf(status, sizeof(status),
                     "Server sent an invalid Grappling phase update.");
            curses_display_log_append(&display, status);
            break;
        }
        if (!submit_grappling_orders(
                connection, battle, &display, owned_ship_ids,
                owned_ship_count, status, sizeof(status)))
            break;
        if (!receive_message(connection, &message))
            break;
        if (!apply_combat_start(battle, &message)) {
            snprintf(status, sizeof(status),
                     "Server sent an invalid Combat phase update.");
            curses_display_log_append(&display, status);
            break;
        }
        {
            int combat_result = submit_combat_orders(
                connection, battle, &display, player_id, owned_ship_ids,
                owned_ship_count, status, sizeof(status));

            if (combat_result <= 0) {
                if (combat_result < 0)
                    result = EXIT_SUCCESS;
                break;
            }
        }
    }

finished:
    endwin();
    netsail_scenario_destroy(scenario);
    return result;
}

int main(int argc, char **argv)
{
    const char *host = "127.0.0.1";
    const char *port = "4040";
    const char *scenario_path = NETSAIL_DEFAULT_SCENARIO;
    int connection;
    int result;

    if (argc > 4) {
        fprintf(stderr,
                "usage: %s [server-address [port [scenario-file]]]\n",
                argv[0]);
        return EXIT_FAILURE;
    }
    if (argc >= 2)
        host = argv[1];
    if (argc >= 3)
        port = argv[2];
    if (argc >= 4)
        scenario_path = argv[3];

    (void)signal(SIGPIPE, SIG_IGN);
    connection = connect_server(host, port);
    if (connection < 0) {
        fprintf(stderr, "could not connect to %s:%s\n", host, port);
        return EXIT_FAILURE;
    }
    result = run_client(connection, scenario_path);
    close(connection);
    return result;
}
