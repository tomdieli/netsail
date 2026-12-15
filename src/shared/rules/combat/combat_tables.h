#ifndef COMBAT_TABLES_H
#define COMBAT_TABLES_H

enum {
    COMBAT_HIT_INDEX_COUNT = 9,
    COMBAT_RANGE_INDEX_COUNT = 10,
    COMBAT_QUALITY_COUNT = 5,
    COMBAT_AMMO_COUNT = 4,
    COMBAT_DAMAGE_ROW_COUNT = 11,
    COMBAT_DAMAGE_ROLL_COUNT = 6,
    COMBAT_DIRECTION_COUNT = 9,
    COMBAT_BEARING_COUNT = 8,
    COMBAT_MAX_SHOT_RANGE = 10
};

struct CombatDamageCell {
    unsigned hull;
    unsigned guns;
    unsigned crew;
    unsigned rigging;
};

extern const int combat_hit_table[COMBAT_HIT_INDEX_COUNT]
                                 [COMBAT_RANGE_INDEX_COUNT];
extern const int combat_rake_hit_table[COMBAT_HIT_INDEX_COUNT]
                                      [COMBAT_RANGE_INDEX_COUNT];
extern const int combat_quality_hit[COMBAT_HIT_INDEX_COUNT]
                                   [COMBAT_QUALITY_COUNT];
extern const int combat_ammo_hit[COMBAT_HIT_INDEX_COUNT][COMBAT_AMMO_COUNT];
extern const struct CombatDamageCell
    combat_rigging_damage[COMBAT_DAMAGE_ROW_COUNT][COMBAT_DAMAGE_ROLL_COUNT];
extern const struct CombatDamageCell
    combat_hull_damage[COMBAT_DAMAGE_ROW_COUNT][COMBAT_DAMAGE_ROLL_COUNT];
extern const int combat_shot_range[5];
extern const int combat_direction_dc[COMBAT_DIRECTION_COUNT];
extern const int combat_direction_dr[COMBAT_DIRECTION_COUNT];
extern const char *const combat_bearings[COMBAT_BEARING_COUNT];

#endif
