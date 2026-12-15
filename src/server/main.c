#include "game_combat.h"
#include "game_grappling.h"
#include "game_movement.h"
#include "game_session.h"
#include "game_turn.h"
#include "game_unfouling.h"
#include "battle/contacts.h"
#include "netsail/messages.h"
#include "netsail/protocol.h"
#include "scenario.h"

#include <errno.h>
#include <netdb.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

static int open_listener(const char *host, const char *port)
{
    struct addrinfo hints;
    struct addrinfo *addresses = NULL;
    struct addrinfo *address;
    int listener = -1;
    int error;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;

    error = getaddrinfo(host, port, &hints, &addresses);
    if (error != 0) {
        fprintf(stderr, "getaddrinfo: %s\n", gai_strerror(error));
        return -1;
    }

    for (address = addresses; address != NULL; address = address->ai_next) {
        int reuse = 1;

        listener = socket(address->ai_family, address->ai_socktype,
                          address->ai_protocol);
        if (listener < 0)
            continue;
        (void)setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &reuse,
                         sizeof(reuse));
        if (bind(listener, address->ai_addr, address->ai_addrlen) == 0 &&
            listen(listener, SOMAXCONN) == 0)
            break;
        close(listener);
        listener = -1;
    }
    freeaddrinfo(addresses);
    return listener;
}

static int send_message(int connection, int length, const char *payload)
{
    if (length < 0 ||
        netsail_write_frame(connection, payload, (uint32_t)length) < 0) {
        perror("write frame");
        return 0;
    }
    return 1;
}

static int send_error(int connection, const char *reason)
{
    char payload[NETSAIL_MAX_FRAME_SIZE];
    int length = netsail_message_encode_error(payload, sizeof(payload), reason);

    return send_message(connection, length, payload);
}

static int send_order_ack(int connection, uint32_t turn, uint32_t ship_id,
                          int accepted, const char *reason)
{
    char payload[NETSAIL_MAX_FRAME_SIZE];
    int length = netsail_message_encode_order_ack(
        payload, sizeof(payload), turn, ship_id, accepted, reason);

    return send_message(connection, length, payload);
}

struct CombatBroadcast {
    int *connections;
    size_t player_count;
};

struct GrapplingBroadcast {
    int *connections;
    size_t player_count;
};

static int broadcast_grappling_report(uint32_t turn, const char *report,
                                      void *context)
{
    struct GrapplingBroadcast *broadcast = context;
    char payload[NETSAIL_MAX_FRAME_SIZE];
    int length = netsail_message_encode_grappling_event(
        payload, sizeof(payload), turn, report);
    size_t player;

    if (broadcast == NULL || length < 0)
        return 0;
    for (player = 0; player < broadcast->player_count; ++player) {
        if (!send_message(broadcast->connections[player], length, payload))
            return 0;
    }
    return 1;
}

static int broadcast_combat_report(uint32_t turn, const char *report,
                                   void *context)
{
    struct CombatBroadcast *broadcast = context;
    char payload[NETSAIL_MAX_FRAME_SIZE];
    int length = netsail_message_encode_combat_event(
        payload, sizeof(payload), turn, report);
    size_t player;

    if (broadcast == NULL || length < 0)
        return 0;
    for (player = 0; player < broadcast->player_count; ++player) {
        if (!send_message(broadcast->connections[player], length, payload))
            return 0;
    }
    return 1;
}

static int receive_message(int connection, struct NetSailMessage *message)
{
    unsigned char payload[NETSAIL_MAX_FRAME_SIZE];
    uint32_t length;
    int result = netsail_read_frame(connection, payload, sizeof(payload),
                                    &length);

    if (result <= 0)
        return result;
    if (!netsail_message_parse(payload, length, message)) {
        if (send_error(connection, "invalid JSON protocol message"))
            return -1;
        return -1;
    }
    return 1;
}

static int accept_players(int listener, int connections[], size_t player_count)
{
    size_t i;

    for (i = 0; i < player_count; ++i) {
        for (;;) {
            connections[i] = accept(listener, NULL, NULL);
            if (connections[i] >= 0)
                break;
            if (errno != EINTR) {
                perror("accept");
                while (i > 0) {
                    --i;
                    close(connections[i]);
                    connections[i] = -1;
                }
                return 0;
            }
        }
    }
    return 1;
}

static int collect_join(int connection)
{
    struct NetSailMessage message;
    int result = receive_message(connection, &message);

    if (result <= 0)
        return 0;
    if (message.type != NETSAIL_MESSAGE_JOIN) {
        (void)send_error(connection, "expected join message");
        return 0;
    }
    return 1;
}

static int collect_movement_order(
    int connection, uint32_t player_id, uint32_t ship_id,
    const struct GameSession *session, struct GameMovementOrders *orders,
    struct GameTurn *turn)
{
    for (;;) {
        struct NetSailMessage message;
        char error[NETSAIL_MESSAGE_ERROR_LENGTH];
        int result = receive_message(connection, &message);

        if (result <= 0)
            return 0;
        if (message.type != NETSAIL_MESSAGE_MOVEMENT_ORDER) {
            if (!send_order_ack(connection, turn->number, ship_id, 0,
                                "expected movement_order"))
                return 0;
            continue;
        }
        if (message.turn != turn->number || message.ship_id != ship_id) {
            if (!send_order_ack(connection, message.turn, message.ship_id, 0,
                                "order does not match this player or turn"))
                return 0;
            continue;
        }
        if (!game_movement_order_submit(orders, turn, ship_id, session,
                                       player_id,
                                       message.notation, error,
                                       sizeof(error))) {
            if (!send_order_ack(connection, message.turn, message.ship_id, 0,
                                error))
                return 0;
            continue;
        }
        if (!send_order_ack(connection, message.turn, message.ship_id, 1, NULL))
            return 0;
        printf("Turn %u: player %lu submitted %s\n", turn->number,
               (unsigned long)player_id, message.notation);
        return 1;
    }
}

static int collect_unfouling_order(
    int connection, uint32_t player_id, uint32_t ship_id,
    uint32_t target_id, const struct GameSession *session,
    struct GameUnfoulingOrders *orders, struct GameTurn *turn,
    const struct ShipView ships[], size_t ship_count)
{
    for (;;) {
        struct NetSailMessage message;
        int result = receive_message(connection, &message);

        if (result <= 0)
            return 0;
        if (message.type != NETSAIL_MESSAGE_UNFOULING_ORDER) {
            if (!send_order_ack(connection, turn->number, ship_id, 0,
                                "expected unfouling_order"))
                return 0;
            continue;
        }
        if (message.turn != turn->number ||
            message.ship_id != ship_id ||
            message.target_id != target_id) {
            if (!send_order_ack(connection, message.turn,
                                message.ship_id, 0,
                                "order does not match this ship or turn"))
                return 0;
            continue;
        }
        if (!game_unfouling_order_submit(
                orders, turn, ships, ship_count, session, player_id,
                ship_id, target_id, message.attempt)) {
            if (!send_order_ack(connection, message.turn, message.ship_id, 0,
                                "invalid unfouling order"))
                return 0;
            continue;
        }
        if (!send_order_ack(connection, message.turn, message.ship_id, 1, NULL))
            return 0;
        return 1;
    }
}

static int collect_combat_order(
    int connection, uint32_t player_id, uint32_t ship_id, unsigned side,
    const struct GameSession *session, struct GameCombatOrders *orders,
    struct GameTurn *turn, const struct BattleView *battle)
{
    for (;;) {
        struct NetSailMessage message;
        char error[NETSAIL_MESSAGE_ERROR_LENGTH];
        int result = receive_message(connection, &message);

        if (result <= 0)
            return 0;
        if (message.type != NETSAIL_MESSAGE_COMBAT_ORDER &&
            message.type != NETSAIL_MESSAGE_RELOAD_ORDER) {
            if (!send_order_ack(connection, turn->number, ship_id, 0,
                                "expected combat or reload order"))
                return 0;
            continue;
        }
        if (message.turn != turn->number ||
            message.ship_id != ship_id || message.side != side) {
            if (!send_order_ack(connection, message.turn, message.ship_id, 0,
                                "order does not match this ship or turn"))
                return 0;
            continue;
        }
        if ((message.type == NETSAIL_MESSAGE_COMBAT_ORDER &&
             !game_combat_order_submit(
                 orders, turn, battle, session, player_id, ship_id, side,
                 message.fire, message.aim, error, sizeof(error))) ||
            (message.type == NETSAIL_MESSAGE_RELOAD_ORDER &&
             !game_combat_reload_order_submit(
                 orders, turn, battle, session, player_id, ship_id, side,
                 message.ammo, error, sizeof(error)))) {
            if (!send_order_ack(connection, message.turn, message.ship_id, 0,
                                error))
                return 0;
            continue;
        }
        if (!send_order_ack(connection, message.turn, message.ship_id, 1, NULL))
            return 0;
        return 1;
    }
}

static int collect_grappling_order(
    int connection, uint32_t player_id, uint32_t ship_id,
    uint32_t target_id, const struct GameSession *session,
    struct GameGrapplingOrders *orders, struct GameTurn *turn,
    const struct BattleView *battle)
{
    for (;;) {
        struct NetSailMessage message;
        char error[NETSAIL_MESSAGE_ERROR_LENGTH];
        int result = receive_message(connection, &message);

        if (result <= 0)
            return 0;
        if (message.type != NETSAIL_MESSAGE_GRAPPLING_ORDER) {
            if (!send_order_ack(connection, turn->number, ship_id, 0,
                                "expected grappling_order"))
                return 0;
            continue;
        }
        if (message.turn != turn->number ||
            message.ship_id != ship_id || message.target_id != target_id) {
            if (!send_order_ack(connection, message.turn, message.ship_id, 0,
                                "order does not match this ship or turn"))
                return 0;
            continue;
        }
        if (!game_grappling_order_submit(
                orders, turn, battle, session, player_id, ship_id, target_id,
                message.attempt, error, sizeof(error))) {
            if (!send_order_ack(connection, message.turn, message.ship_id, 0,
                                error))
                return 0;
            continue;
        }
        if (!send_order_ack(connection, message.turn, message.ship_id, 1, NULL))
            return 0;
        return 1;
    }
}

static int skip_unimplemented_phases(struct GameTurn *turn,
                                     uint32_t resolved_turn)
{
    while (turn->number == resolved_turn ||
           turn->phase != GAME_PHASE_UNFOULING) {
        if (!game_turn_advance(turn))
            return 0;
    }
    return 1;
}

static int parse_ship_owners(const char *text, size_t ship_count,
                             uint32_t **owners_out, size_t *player_count_out)
{
    uint32_t *owners;
    size_t player_count;
    size_t ship;

    if (ship_count == 0 || ship_count > NETSAIL_MAX_SHIPS)
        return 0;
    owners = calloc(ship_count, sizeof(*owners));
    if (owners == NULL)
        return 0;
    if (text == NULL) {
        player_count = ship_count < 2 ? ship_count : 2;
        for (ship = 0; ship < ship_count; ++ship)
            owners[ship] = (uint32_t)(ship % player_count);
    } else {
        const char *position = text;
        uint32_t max_player = 0;

        for (ship = 0; ship < ship_count; ++ship) {
            char *end;
            unsigned long player;

            if (*position == '\0' || *position == '-' ||
                *position < '0' || *position > '9') {
                free(owners);
                return 0;
            }
            errno = 0;
            player = strtoul(position, &end, 10);
            if (errno != 0 || end == position || player >= ship_count ||
                player > UINT32_MAX ||
                (ship + 1 < ship_count && *end != ',') ||
                (ship + 1 == ship_count && *end != '\0')) {
                free(owners);
                return 0;
            }
            owners[ship] = (uint32_t)player;
            if (owners[ship] > max_player)
                max_player = owners[ship];
            position = ship + 1 < ship_count ? end + 1 : end;
        }
        player_count = (size_t)max_player + 1;
    }
    *owners_out = owners;
    *player_count_out = player_count;
    return 1;
}

static int run_game(int listener, const char *scenario_path,
                    const char *owner_spec)
{
    struct NetSailScenario *scenario = NULL;
    struct GameSession *session = NULL;
    struct GameMovementOrders *orders = NULL;
    struct GameUnfoulingOrders *unfouling_orders = NULL;
    struct GameCombatOrders *combat_orders = NULL;
    struct GameGrapplingOrders *grappling_orders = NULL;
    struct BattleView *battle;
    struct GameTurn turn;
    char error[NETSAIL_MESSAGE_ERROR_LENGTH];
    uint32_t *owners = NULL;
    int *connections = NULL;
    size_t player_count = 0;
    size_t ship;
    size_t player;
    int result = 1;

    scenario = netsail_scenario_load(scenario_path, error, sizeof(error));
    if (scenario == NULL) {
        fprintf(stderr, "could not load scenario: %s\n", error);
        return 0;
    }
    battle = netsail_scenario_battle(scenario);
    battle->random_state = (uint32_t)time(NULL) ^ (uint32_t)getpid();
    if (battle->random_state == 0)
        battle->random_state = 1;
    if (!parse_ship_owners(owner_spec, battle->ship_count, &owners,
                           &player_count)) {
        fprintf(stderr, "invalid ship-owner list for scenario with %lu ships\n",
                (unsigned long)battle->ship_count);
        result = 0;
        goto done;
    }
    session = game_session_create(battle->ship_count, player_count, owners,
                                  error, sizeof(error));
    free(owners);
    owners = NULL;
    if (session == NULL) {
        fprintf(stderr, "invalid session ownership: %s\n", error);
        result = 0;
        goto done;
    }
    connections = malloc(player_count * sizeof(*connections));
    if (connections == NULL) {
        fprintf(stderr, "could not allocate player connections\n");
        result = 0;
        goto done;
    }
    for (player = 0; player < player_count; ++player)
        connections[player] = -1;
    printf("Waiting for %lu player%s; scenario %s.\n",
           (unsigned long)player_count, player_count == 1 ? "" : "s",
           scenario_path);
    if (!accept_players(listener, connections, player_count))
        goto done;

    for (player = 0; player < player_count; ++player) {
        uint32_t owned_ship_ids[NETSAIL_MAX_SHIPS];
        size_t owned_ship_count = 0;

        for (ship = 0; ship < battle->ship_count; ++ship) {
            if (game_session_ship_owner(session, ship) == player)
                owned_ship_ids[owned_ship_count++] = (uint32_t)ship;
        }
        if (!collect_join(connections[player])) {
            fprintf(stderr, "player %lu failed to join\n",
                    (unsigned long)player);
            goto done;
        }
        {
            char payload[NETSAIL_MAX_FRAME_SIZE];
            int length = netsail_message_encode_welcome(
                payload, sizeof(payload), (uint32_t)player, owned_ship_ids,
                owned_ship_count, battle);

            if (!send_message(connections[player], length, payload))
                goto done;
        }
    }
    if (!game_turn_init(&turn, (uint32_t)battle->ship_count)) {
        fprintf(stderr, "could not initialize turn state\n");
        goto done;
    }
    orders = game_movement_orders_create(battle->ship_count);
    unfouling_orders = game_unfouling_orders_create(battle->ship_count);
    combat_orders = game_combat_orders_create(battle->ship_count);
    grappling_orders = game_grappling_orders_create(battle->ship_count);
    if (orders == NULL || unfouling_orders == NULL ||
        combat_orders == NULL || grappling_orders == NULL) {
        fprintf(stderr, "could not create phase order state\n");
        goto done;
    }
    for (;;) {
        char payload[NETSAIL_MAX_FRAME_SIZE];
        struct CombatBroadcast combat_broadcast;
        uint32_t resolved_turn = turn.number;
        int length;

        if (!game_unfouling_orders_begin(unfouling_orders, &turn,
                                         battle->ships,
                                         battle->ship_count)) {
            fprintf(stderr, "could not begin unfouling phase\n");
            break;
        }
        for (player = 0; player < player_count; ++player) {
            for (ship = 0; ship < battle->ship_count; ++ship) {
                size_t target;

                if (game_session_ship_owner(session, ship) != player)
                    continue;
                for (target = 0; target < battle->ship_count; ++target) {
                    if (!game_unfouling_order_required(
                            unfouling_orders, ship, target))
                        continue;
                    if (!collect_unfouling_order(
                            connections[player], (uint32_t)player,
                            (uint32_t)ship, (uint32_t)target, session,
                            unfouling_orders, &turn, battle->ships,
                            battle->ship_count))
                        goto done;
                }
            }
        }
        if (!game_unfouling_orders_resolve(
                unfouling_orders, &turn, battle->ships,
                battle->ship_count, &battle->random_state)) {
            fprintf(stderr, "could not resolve unfouling phase\n");
            break;
        }
        length = netsail_message_encode_unfouling_resolved(
            payload, sizeof(payload), turn.number, battle);
        for (player = 0; player < player_count; ++player) {
            if (!send_message(connections[player], length, payload))
                goto done;
        }

        if (!game_movement_orders_begin(orders, &turn, battle->ships,
                                        battle->ship_count,
                                        battle->wind_from, battle->wind_speed,
                                        &battle->random_state)) {
            fprintf(stderr, "could not begin movement orders\n");
            break;
        }
        for (player = 0; player < player_count; ++player) {
            for (ship = 0; ship < battle->ship_count; ++ship) {
                if (game_session_ship_owner(session, ship) != player)
                    continue;
                if (!game_movement_order_required(orders, ship))
                    continue;
                if (!collect_movement_order(
                        connections[player], (uint32_t)player,
                        (uint32_t)ship, session, orders, &turn))
                    goto done;
            }
        }
        if (!game_turn_advance(&turn) ||
            !game_movement_orders_resolve(orders, &turn)) {
            fprintf(stderr, "could not resolve movement phase\n");
            break;
        }

        while (turn.phase != GAME_PHASE_GRAPPLING) {
            if (!game_turn_advance(&turn)) {
                fprintf(stderr, "could not advance to Grappling phase\n");
                goto done;
            }
        }
        if (!game_grappling_orders_begin(grappling_orders, &turn, battle)) {
            fprintf(stderr, "could not begin Grappling phase\n");
            break;
        }
        length = netsail_message_encode_grappling_started(
            payload, sizeof(payload), resolved_turn, battle);
        for (player = 0; player < player_count; ++player) {
            if (!send_message(connections[player], length, payload))
                goto done;
        }
        for (player = 0; player < player_count; ++player) {
            for (ship = 0; ship < battle->ship_count; ++ship) {
                size_t target;

                if (game_session_ship_owner(session, ship) != player)
                    continue;
                for (target = 0; target < battle->ship_count; ++target) {
                    if (!game_grappling_order_required(
                            grappling_orders, ship, target))
                        continue;
                    if (!collect_grappling_order(
                            connections[player], (uint32_t)player,
                            (uint32_t)ship, (uint32_t)target, session,
                            grappling_orders, &turn, battle))
                        goto done;
                }
            }
        }
        {
            struct GrapplingBroadcast grappling_broadcast;

            grappling_broadcast.connections = connections;
            grappling_broadcast.player_count = player_count;
            if (!game_grappling_orders_resolve(
                    grappling_orders, &turn, battle, session,
                    broadcast_grappling_report, &grappling_broadcast)) {
                fprintf(stderr, "could not resolve Grappling phase\n");
                break;
            }
        }
        length = netsail_message_encode_grappling_resolved(
            payload, sizeof(payload), resolved_turn, battle);
        for (player = 0; player < player_count; ++player) {
            if (!send_message(connections[player], length, payload))
                goto done;
        }
        if (!game_combat_orders_begin(combat_orders, &turn, battle, session)) {
            fprintf(stderr, "could not begin Combat phase\n");
            break;
        }
        length = netsail_message_encode_combat_started(
            payload, sizeof(payload), resolved_turn, battle);
        for (player = 0; player < player_count; ++player) {
            if (!send_message(connections[player], length, payload))
                goto done;
        }
        for (player = 0; player < player_count; ++player) {
            for (ship = 0; ship < battle->ship_count; ++ship) {
                unsigned side;

                if (game_session_ship_owner(session, ship) != player)
                    continue;
                for (side = 0; side < 2; ++side) {
                    if (!game_combat_order_required(combat_orders, ship, side))
                        continue;
                    if (!collect_combat_order(
                            connections[player], (uint32_t)player,
                            (uint32_t)ship, side, session, combat_orders,
                            &turn, battle))
                        goto done;
                }
            }
        }
        combat_broadcast.connections = connections;
        combat_broadcast.player_count = player_count;
        if (!game_combat_orders_resolve(combat_orders, &turn, battle,
                                        session, broadcast_combat_report,
                                        &combat_broadcast) ||
            !skip_unimplemented_phases(&turn, resolved_turn)) {
            fprintf(stderr, "could not resolve Combat phase\n");
            break;
        }
        battle->turn = turn.number;
        length = netsail_message_encode_combat_resolved(
            payload, sizeof(payload), resolved_turn, turn.number, battle);
        for (player = 0; player < player_count; ++player) {
            if (!send_message(connections[player], length, payload))
                goto done;
        }
        printf("Turn %u combat resolved; turn %u begins.\n",
               resolved_turn, turn.number);
    }
done:
    game_movement_orders_destroy(orders);
    game_unfouling_orders_destroy(unfouling_orders);
    game_grappling_orders_destroy(grappling_orders);
    game_combat_orders_destroy(combat_orders);
    if (connections != NULL) {
        for (player = 0; player < player_count; ++player) {
            if (connections[player] >= 0)
                close(connections[player]);
        }
    }
    free(connections);
    free(owners);
    game_session_destroy(session);
    netsail_scenario_destroy(scenario);
    return result;
}

int main(int argc, char **argv)
{
    const char *host = "127.0.0.1";
    const char *port = "4040";
    const char *scenario_path = NETSAIL_DEFAULT_SCENARIO;
    int listener;

    const char *owner_spec = NULL;

    if (argc > 5) {
        fprintf(stderr, "usage: %s [bind-address [port [scenario-file "
                        "[ship-owner-list]]]]\n",
                argv[0]);
        return EXIT_FAILURE;
    }
    if (argc >= 2)
        host = argv[1];
    if (argc >= 3)
        port = argv[2];
    if (argc >= 4)
        scenario_path = argv[3];
    if (argc >= 5)
        owner_spec = argv[4];

    (void)signal(SIGPIPE, SIG_IGN);
    listener = open_listener(host, port);
    if (listener < 0) {
        fprintf(stderr, "could not listen on %s:%s\n", host, port);
        return EXIT_FAILURE;
    }

    printf("NetSail server listening on %s:%s\n", host, port);
    for (;;) {
        if (!run_game(listener, scenario_path, owner_spec)) {
            close(listener);
            return EXIT_FAILURE;
        }
        printf("Game ended; waiting for the next game.\n");
    }
}
