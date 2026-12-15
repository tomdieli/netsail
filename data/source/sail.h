/* Copyright (c) 1983 The Regents of the University of California.
 * BSD-licensed scenario type definitions mirrored for the importer.
 */
#ifndef NETSAIL_LEGACY_SCENARIO_TYPES_H
#define NETSAIL_LEGACY_SCENARIO_TYPES_H

#include <stdint.h>

enum { NSCENE = 31 };
enum { NSHIP = 10 };

enum {
    N_American,
    N_British,
    N_Spanish,
    N_French,
    N_Japanese,
    NNATION
};

enum {
    dir_None,
    dir_N,
    dir_NE,
    dir_E,
    dir_SE,
    dir_S,
    dir_SW,
    dir_W,
    dir_NW
};

enum {
    ship_Driftwood,
    ship_Line,
    ship_Line2,
    ship_Frigate,
    ship_Corvette,
    ship_Brig
};

enum {
    qual_Dead,
    qual_Mutinous,
    qual_Green,
    qual_Mundane,
    qual_Crack,
    qual_Elite
};

struct Sides {
    uint8_t l;
    uint8_t r;
};

struct ShipSpecs {
    uint8_t sclass;
    uint8_t qual;
    uint8_t hull;
    uint8_t bs;
    uint8_t fs;
    uint8_t ta;
    uint8_t guns;
    struct Sides gun;
    struct Sides car;
    uint8_t crew[3];
    int8_t rig[4];
};

struct ScenarioShip {
    const char shipname[16];
    uint8_t nationality;
    uint8_t shiprow;
    uint8_t shipcol;
    uint8_t shipdir;
    struct ShipSpecs specs;
};

struct Scenario {
    const char *name;
    uint8_t winddir;
    uint8_t windspeed;
    uint8_t windchange;
    uint8_t vessels;
    const struct ScenarioShip *ship;
};

extern struct Scenario _scenarios[NSCENE];

#endif
