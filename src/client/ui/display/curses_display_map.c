#include "curses_display_internal.h"

#include "battle_helpers.h"

#include <ncurses.h>

enum {
    MAP_MAX = 100
};

static unsigned map_view_origin(unsigned center, int visible)
{
    int last_origin;
    int origin;

    if (visible >= MAP_MAX + 1)
        return 0;

    last_origin = MAP_MAX - visible + 1;
    origin = (int)center - (visible - 1) / 2;
    if (origin < 0)
        origin = 0;
    if (origin > last_origin)
        origin = last_origin;
    return (unsigned)origin;
}

static int map_contains(int y, int x, int top, int left, int height, int width)
{
    return y > top && y < top + height - 1 &&
           x > left && x < left + width - 1;
}

static int stern_offset(enum Heading heading, int *dx, int *dy)
{
    switch (heading) {
    case HEADING_N:  *dx =  0; *dy =  1; break;
    case HEADING_NE: *dx = -1; *dy =  1; break;
    case HEADING_E:  *dx = -1; *dy =  0; break;
    case HEADING_SE: *dx = -1; *dy = -1; break;
    case HEADING_S:  *dx =  0; *dy = -1; break;
    case HEADING_SW: *dx =  1; *dy = -1; break;
    case HEADING_W:  *dx =  1; *dy =  0; break;
    case HEADING_NW: *dx =  1; *dy =  1; break;
    default: return 0;
    }
    return 1;
}

void curses_display_draw_map(const struct BattleView *battle,
                             int y, int x, int height, int width)
{
    int inner_height = height - 2;
    int inner_width = width - 2;
    size_t active = battle_active_ship_index(battle);
    unsigned center_x = MAP_MAX / 2;
    unsigned center_y = MAP_MAX / 2;
    unsigned view_x;
    unsigned view_y;
    size_t i;

    if (active < battle->ship_count) {
        center_x = battle->ships[active].x;
        center_y = battle->ships[active].y;
    }
    view_x = map_view_origin(center_x, inner_width);
    view_y = map_view_origin(center_y, inner_height);

    curses_display_draw_box(y, x, height, width);
    attron(A_BOLD);
    mvaddnstr(y, x + 2, " SEA ", width - 4);
    attroff(A_BOLD);

    for (i = 0; i < battle->ship_count; ++i) {
        const struct ShipView *ship = &battle->ships[i];
        int ship_y;
        int ship_x;
        int stern_y;
        int stern_x;
        int stern_dx;
        int stern_dy;

        if (ship->x > MAP_MAX || ship->y > MAP_MAX ||
            !stern_offset(ship->heading, &stern_dx, &stern_dy))
            continue;
        ship_y = y + 1 + (int)ship->y - (int)view_y;
        ship_x = x + 1 + (int)ship->x - (int)view_x;
        stern_y = ship_y + stern_dy;
        stern_x = ship_x + stern_dx;

        attron(A_BOLD);
        if (map_contains(ship_y, ship_x, y, x, height, width))
            mvaddch(ship_y, ship_x,
                    ship->fire.struck ? '!' : ship->bow_symbol);
        if (map_contains(stern_y, stern_x, y, x, height, width))
            mvaddch(stern_y, stern_x, ship->stern_symbol);
        attroff(A_BOLD);
    }
}
