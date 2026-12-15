#ifndef BATTLE_VIEW_H
#define BATTLE_VIEW_H

#include <stddef.h>
#include <stdint.h>

enum {
    NETSAIL_MAX_SHIPS = 256,
    NETSAIL_CONTACT_WORDS = NETSAIL_MAX_SHIPS / 64
};

enum Heading {
    HEADING_N,
    HEADING_NE,
    HEADING_E,
    HEADING_SE,
    HEADING_S,
    HEADING_SW,
    HEADING_W,
    HEADING_NW
};

struct MovementProfile {
    unsigned ship_class;
    unsigned battle_speed;
    unsigned full_speed;
    unsigned turning_ability;
    unsigned rigging_gone;
    unsigned drift;
    int full_sails;
    int crew_can_move;
    int snagged;
};

enum ShotType {
    SHOT_EMPTY,
    SHOT_GRAPE,
    SHOT_CHAIN,
    SHOT_ROUND,
    SHOT_DOUBLE
};

struct FireProfile {
    unsigned quality;
    unsigned hull;
    unsigned max_hull;
    unsigned crew[3];
    unsigned guns[2];
    unsigned carronades[2];
    enum ShotType load[2];
    int initial_load[2];
    int loaded[2];
    int rigging[4];
    int max_rigging[4];
    int full_sails;
    int captured;
    unsigned prize_crew;
    int struck;
};

struct ShipView {
    char bow_symbol;
    char stern_symbol;
    enum Heading heading;
    const char *country;
    const char *name;
    const char *condition;
    unsigned x;
    unsigned y;
    struct MovementProfile movement;
    struct FireProfile fire;
    char combat_status[96];
    uint64_t fouled_with[NETSAIL_CONTACT_WORDS];
    uint64_t grappled_with[NETSAIL_CONTACT_WORDS];
};

struct BattleView {
    const char *scenario;
    const char *active_country;
    size_t active_ship_index;
    int has_active_ship;
    const char *wind_direction;
    enum Heading wind_from;
    unsigned turn;
    unsigned wind_speed;
    unsigned random_state;
    struct ShipView *ships;
    size_t ship_count;
    const char *const *messages;
    size_t message_count;
};

#endif
