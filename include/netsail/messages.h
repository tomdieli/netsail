#ifndef NETSAIL_MESSAGES_H
#define NETSAIL_MESSAGES_H

#include "battle/view.h"

#include <stddef.h>
#include <stdint.h>

enum {
    NETSAIL_MESSAGE_TEXT_LENGTH = 64,
    NETSAIL_MESSAGE_REPORT_LENGTH = 160,
    NETSAIL_MESSAGE_ERROR_LENGTH = 128,
    NETSAIL_MESSAGE_SCENARIO_LENGTH = 64
};

enum NetSailMessageType {
    NETSAIL_MESSAGE_INVALID,
    NETSAIL_MESSAGE_JOIN,
    NETSAIL_MESSAGE_MOVEMENT_ORDER,
    NETSAIL_MESSAGE_UNFOULING_ORDER,
    NETSAIL_MESSAGE_UNFOULING_RESOLVED,
    NETSAIL_MESSAGE_GRAPPLING_ORDER,
    NETSAIL_MESSAGE_GRAPPLING_STARTED,
    NETSAIL_MESSAGE_GRAPPLING_EVENT,
    NETSAIL_MESSAGE_GRAPPLING_RESOLVED,
    NETSAIL_MESSAGE_COMBAT_ORDER,
    NETSAIL_MESSAGE_RELOAD_ORDER,
    NETSAIL_MESSAGE_COMBAT_STARTED,
    NETSAIL_MESSAGE_COMBAT_EVENT,
    NETSAIL_MESSAGE_COMBAT_RESOLVED,
    NETSAIL_MESSAGE_WELCOME,
    NETSAIL_MESSAGE_ORDER_ACK,
    NETSAIL_MESSAGE_MOVEMENT_RESOLVED,
    NETSAIL_MESSAGE_ERROR
};

struct NetSailShipPosition {
    uint32_t id;
    unsigned x;
    unsigned y;
    enum Heading heading;
    uint64_t fouled_with[NETSAIL_CONTACT_WORDS];
    uint64_t grappled_with[NETSAIL_CONTACT_WORDS];
};

struct NetSailShipCombat {
    uint32_t id;
    char bow_symbol;
    unsigned hull;
    unsigned crew[3];
    unsigned guns[2];
    unsigned carronades[2];
    enum ShotType load[2];
    int initial_load[2];
    int loaded[2];
    int rigging[4];
    unsigned prize_crew;
    int captured;
    int struck;
};

struct NetSailMessage {
    enum NetSailMessageType type;
    uint32_t version;
    uint32_t turn;
    uint32_t next_turn;
    uint32_t ship_id;
    uint32_t target_id;
    unsigned side;
    uint32_t player_id;
    int accepted;
    int attempt;
    int fire;
    char aim;
    enum ShotType ammo;
    unsigned wind_speed;
    enum Heading wind_from;
    char notation[NETSAIL_MESSAGE_TEXT_LENGTH];
    char scenario[NETSAIL_MESSAGE_SCENARIO_LENGTH];
    char reason[NETSAIL_MESSAGE_ERROR_LENGTH];
    char report[NETSAIL_MESSAGE_REPORT_LENGTH];
    size_t owned_ship_count;
    uint32_t owned_ship_ids[NETSAIL_MAX_SHIPS];
    size_t ship_count;
    struct NetSailShipPosition ships[NETSAIL_MAX_SHIPS];
    struct NetSailShipCombat combat_ships[NETSAIL_MAX_SHIPS];
};

int netsail_message_parse(const void *payload, size_t length,
                          struct NetSailMessage *message);
int netsail_message_encode_join(char *buffer, size_t capacity);
int netsail_message_encode_movement_order(char *buffer, size_t capacity,
                                          uint32_t turn, uint32_t ship_id,
                                          const char *notation);
int netsail_message_encode_unfouling_order(char *buffer, size_t capacity,
                                           uint32_t turn, uint32_t ship_id,
                                           uint32_t target_id, int attempt);
int netsail_message_encode_unfouling_resolved(
    char *buffer, size_t capacity, uint32_t turn,
    const struct BattleView *battle);
int netsail_message_encode_grappling_order(
    char *buffer, size_t capacity, uint32_t turn, uint32_t ship_id,
    uint32_t target_id, int attempt);
int netsail_message_encode_grappling_started(
    char *buffer, size_t capacity, uint32_t turn,
    const struct BattleView *battle);
int netsail_message_encode_grappling_event(
    char *buffer, size_t capacity, uint32_t turn, const char *report);
int netsail_message_encode_grappling_resolved(
    char *buffer, size_t capacity, uint32_t turn,
    const struct BattleView *battle);
int netsail_message_encode_combat_order(
    char *buffer, size_t capacity, uint32_t turn, uint32_t ship_id,
    unsigned side, int fire, char aim);
int netsail_message_encode_reload_order(
    char *buffer, size_t capacity, uint32_t turn, uint32_t ship_id,
    unsigned side, enum ShotType ammo);
int netsail_message_encode_combat_started(
    char *buffer, size_t capacity, uint32_t turn,
    const struct BattleView *battle);
int netsail_message_encode_combat_event(char *buffer, size_t capacity,
                                        uint32_t turn, const char *report);
int netsail_message_encode_combat_resolved(
    char *buffer, size_t capacity, uint32_t turn, uint32_t next_turn,
    const struct BattleView *battle);
int netsail_message_encode_welcome(char *buffer, size_t capacity,
                                   uint32_t player_id,
                                   const uint32_t owned_ship_ids[],
                                   size_t owned_ship_count,
                                   const struct BattleView *battle);
int netsail_message_encode_order_ack(char *buffer, size_t capacity,
                                     uint32_t turn, uint32_t ship_id,
                                     int accepted, const char *reason);
int netsail_message_encode_movement_resolved(
    char *buffer, size_t capacity, uint32_t resolved_turn,
    uint32_t next_turn, const struct BattleView *battle);
int netsail_message_encode_error(char *buffer, size_t capacity,
                                 const char *reason);

#endif
