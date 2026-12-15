#include "random.h"

#include <stddef.h>

unsigned battle_roll_d6(uint32_t *random_state)
{
    if (random_state == NULL)
        return 0;
    *random_state = *random_state * UINT32_C(1664525) + UINT32_C(1013904223);
    return (*random_state >> 16) % 6U + 1U;
}
