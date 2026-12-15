#include "geometry.h"

static const int stern_dx[8] = {0, -1, -1, -1, 0, 1, 1, 1};
static const int stern_dy[8] = {1, 1, 0, -1, -1, -1, 0, 1};
static unsigned distance_cells(int dx, int dy)
{
    unsigned ax = (unsigned)(dx < 0 ? -dx : dx);
    unsigned ay = (unsigned)(dy < 0 ? -dy : dy);

    return ax >= ay ? ax + ay / 2U : ay + ax / 2U;
}

int battle_range_between(const struct ShipView *from,
                         const struct ShipView *to)
{
    int bx;
    int by;
    unsigned result;

    if (from == NULL || to == NULL ||
        (unsigned)from->heading > HEADING_NW ||
        (unsigned)to->heading > HEADING_NW)
        return -1;
    bx = (int)to->x - (int)from->x;
    by = (int)to->y - (int)from->y;
    result = distance_cells(bx, by);
    if (result < 5) {
        int from_stern_x = (int)from->x +
            stern_dx[from->heading];
        int from_stern_y = (int)from->y +
            stern_dy[from->heading];
        int to_stern_x = (int)to->x +
            stern_dx[to->heading];
        int to_stern_y = (int)to->y +
            stern_dy[to->heading];
        unsigned candidate = distance_cells((int)to->x - from_stern_x,
                                            (int)to->y - from_stern_y);
        unsigned current = distance_cells((int)from->x - to_stern_x,
                                          (int)from->y - to_stern_y);

        if (candidate < result)
            result = candidate;
        if (current < result)
            result = current;
        candidate = distance_cells(to_stern_x - from_stern_x,
                                   to_stern_y - from_stern_y);
        if (candidate < result)
            result = candidate;
    }
    return (int)result;
}
