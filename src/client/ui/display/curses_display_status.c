#include "curses_display_internal.h"

#include "battle_helpers.h"
#include "battle/contacts.h"

#include <ncurses.h>
#include <stdio.h>
#include <string.h>

enum {
    GAME_STATUS_HEIGHT = 5
};

static void draw_compass(int y, int x, unsigned directions)
{
    static const char rose[3][3] = {
        {'\\', '^', '/'},
        {'<', '+', '>'},
        {'/', 'v', '\\'}
    };
    static const int heading[3][3] = {
        {HEADING_NW, HEADING_N, HEADING_NE},
        {HEADING_W, -1, HEADING_E},
        {HEADING_SW, HEADING_S, HEADING_SE}
    };
    int row;
    int column;

    for (row = 0; row < 3; ++row) {
        for (column = 0; column < 3; ++column) {
            int direction = heading[row][column];

            if (direction >= 0 &&
                (directions & (1u << (unsigned)direction)) != 0)
                attron(A_BOLD | A_REVERSE);
            mvaddch(y + row, x + column, rose[row][column]);
            if (direction >= 0 &&
                (directions & (1u << (unsigned)direction)) != 0)
                attroff(A_BOLD | A_REVERSE);
        }
    }
}

static unsigned wind_directions(const char *direction)
{
    static const struct {
        const char *name;
        unsigned headings;
    } compass_points[] = {
        {"N",   1u << HEADING_N},
        {"NNE", (1u << HEADING_N) | (1u << HEADING_NE)},
        {"NE",  1u << HEADING_NE},
        {"ENE", (1u << HEADING_NE) | (1u << HEADING_E)},
        {"E",   1u << HEADING_E},
        {"ESE", (1u << HEADING_E) | (1u << HEADING_SE)},
        {"SE",  1u << HEADING_SE},
        {"SSE", (1u << HEADING_SE) | (1u << HEADING_S)},
        {"S",   1u << HEADING_S},
        {"SSW", (1u << HEADING_S) | (1u << HEADING_SW)},
        {"SW",  1u << HEADING_SW},
        {"WSW", (1u << HEADING_SW) | (1u << HEADING_W)},
        {"W",   1u << HEADING_W},
        {"WNW", (1u << HEADING_W) | (1u << HEADING_NW)},
        {"NW",  1u << HEADING_NW},
        {"NNW", (1u << HEADING_NW) | (1u << HEADING_N)}
    };
    size_t i;

    for (i = 0; i < sizeof(compass_points) / sizeof(compass_points[0]); ++i) {
        if (strcmp(direction, compass_points[i].name) == 0)
            return compass_points[i].headings;
    }
    return 0;
}

void curses_display_draw_game_status(const struct BattleView *battle,
                                     int y, int x, int width)
{
    size_t active = battle_active_ship_index(battle);
    char title[64];
    char line[128];
    int details_width = width - 7;

    snprintf(title, sizeof(title), "Turn %u", battle->turn);
    curses_display_draw_box(y, x, GAME_STATUS_HEIGHT, width);
    attron(A_BOLD);
    mvaddnstr(y, x + 2, title, width - 4);
    attroff(A_BOLD);

    snprintf(line, sizeof(line), "%u mph", battle->wind_speed);
    mvaddnstr(y + 2, x + 2, line, details_width);
    draw_compass(y + 1, x + width - 5,
                 wind_directions(battle->wind_direction));
}

static const char *shot_letter(enum ShotType shot)
{
    switch (shot) {
    case SHOT_GRAPE: return "G";
    case SHOT_CHAIN: return "C";
    case SHOT_ROUND: return "R";
    case SHOT_DOUBLE: return "D";
    default: return "-";
    }
}

void curses_display_draw_fleet_status(const struct BattleView *battle,
                                      const struct CursesDisplay *display,
                                      int y, int x, int height, int width)
{
    int row = y + 1;
    int last_row = y + height - 1;
    int text_width = width - 4;
    size_t active = battle_active_ship_index(battle);
    size_t ship_index;
    const struct ShipView *ship;
    char title[32];
    char line[128];

    curses_display_draw_box(y, x, height, width);
    attron(A_BOLD);
    if (display->owned_ship_count == 0) {
        snprintf(title, sizeof(title), "Ships");
    } else {
        snprintf(title, sizeof(title), "Ships %lu/%lu",
                 (unsigned long)(display->fleet_index + 1),
                 (unsigned long)display->owned_ship_count);
    }
    mvaddnstr(y, x + 2, title, width - 4);
    attroff(A_BOLD);

    if (display->owned_ship_count == 0) {
        mvaddnstr(row, x + 2, "No owned ships", text_width);
        return;
    }
    if (display->fleet_index >= display->owned_ship_count)
        return;
    ship_index = display->owned_ship_ids[display->fleet_index];
    if (ship_index >= battle->ship_count) {
        mvaddnstr(row, x + 2, "Invalid ship assignment", text_width);
        return;
    }
    ship = &battle->ships[ship_index];
    if (ship_index == active)
        attron(A_REVERSE | A_BOLD);
    snprintf(line, sizeof(line), "%c%c%s %.*s",
             ship->bow_symbol, ship->stern_symbol,
             battle_ship_is_fouled(ship) ? "!" : "",
             text_width > 4 ? text_width - 4 : 0, ship->name);
    mvaddnstr(row++, x + 2, line, text_width);
    if (ship_index == active)
        attroff(A_REVERSE | A_BOLD);

    snprintf(line, sizeof(line), "HDG %s @%u,%u",
             battle_heading_name(ship->heading), ship->x, ship->y);
    if (strlen(line) > (size_t)text_width)
        snprintf(line, sizeof(line), "H%s@%u,%u",
                 battle_heading_name(ship->heading), ship->x, ship->y);
    if (row < last_row)
        mvaddnstr(row++, x + 2, line, text_width);
    snprintf(line, sizeof(line), "H%u/%u",
             ship->fire.hull, ship->fire.max_hull);
    if (row < last_row)
        mvaddnstr(row++, x + 2, line, text_width);
    snprintf(line, sizeof(line), "C%u/%u/%u",
             ship->fire.crew[0], ship->fire.crew[1], ship->fire.crew[2]);
    if (row < last_row)
        mvaddnstr(row++, x + 2, line, text_width);
    snprintf(line, sizeof(line), "G%u/%u C%u/%u",
             ship->fire.guns[0], ship->fire.guns[1],
             ship->fire.carronades[0], ship->fire.carronades[1]);
    if (strlen(line) > (size_t)text_width)
        snprintf(line, sizeof(line), "G%u/%uC%u/%u",
                 ship->fire.guns[0], ship->fire.guns[1],
                 ship->fire.carronades[0], ship->fire.carronades[1]);
    if (row < last_row)
        mvaddnstr(row++, x + 2, line, text_width);
    snprintf(line, sizeof(line), "R%d/%d/%d/%d",
             ship->fire.rigging[0], ship->fire.rigging[1],
             ship->fire.rigging[2], ship->fire.rigging[3]);
    if (row < last_row)
        mvaddnstr(row++, x + 2, line, text_width);
    snprintf(line, sizeof(line), "L %s/%s",
             shot_letter(ship->fire.loaded[0] ? ship->fire.load[0]
                                              : SHOT_EMPTY),
             shot_letter(ship->fire.loaded[1] ? ship->fire.load[1]
                                              : SHOT_EMPTY));
    if (row < last_row)
        mvaddnstr(row, x + 2, line, text_width);
}
