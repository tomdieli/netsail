#ifndef MOVEMENT_H
#define MOVEMENT_H

#include "battle/view.h"

#include <stddef.h>

enum {
    MOVEMENT_MAX_ORDER_LENGTH = 64
};

int movement_is_valid(const char *text);
int movement_order_required(const struct ShipView *ship,
                            enum Heading wind_from, unsigned wind_speed);
int movement_allowances(const struct ShipView *ship, enum Heading wind_from,
                        unsigned wind_speed, unsigned *moves,
                        unsigned *turns);
int movement_apply(struct ShipView *ship, enum Heading wind_from,
                   unsigned wind_speed, const char *text,
                   char *error, size_t error_capacity);
int movement_apply_trace(struct ShipView *ship, enum Heading wind_from,
                         unsigned wind_speed, const char *text,
                         struct ShipView trace[], size_t trace_capacity,
                         size_t *trace_count,
                         char *error, size_t error_capacity);

#endif
