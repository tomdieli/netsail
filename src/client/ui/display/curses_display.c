#include "curses_display_internal.h"

#include <ncurses.h>

enum {
    MIN_SCREEN_WIDTH = 70,
    MIN_SCREEN_HEIGHT = 23,
    MIN_MAP_WIDTH = 28,
    MIN_STATUS_WIDTH = 15,
    MAX_STATUS_WIDTH = 21,
    MIN_LOG_HEIGHT = 5,
    MAX_LOG_HEIGHT = 10,
    STATUS_ROW_FROM_BOTTOM = 2,
    GAME_STATUS_HEIGHT = 5
};

void curses_display_draw_box(int y, int x, int height, int width)
{
    int right = x + width - 1;
    int bottom = y + height - 1;

    mvaddch(y, x, ACS_ULCORNER);
    mvhline(y, x + 1, ACS_HLINE, width - 2);
    mvaddch(y, right, ACS_URCORNER);
    mvvline(y + 1, x, ACS_VLINE, height - 2);
    mvvline(y + 1, right, ACS_VLINE, height - 2);
    mvaddch(bottom, x, ACS_LLCORNER);
    mvhline(bottom, x + 1, ACS_HLINE, width - 2);
    mvaddch(bottom, right, ACS_LRCORNER);
}

static int log_height_for_rows(int rows)
{
    int height = rows / 5;

    if (height < MIN_LOG_HEIGHT) {
        if (rows == MIN_SCREEN_HEIGHT)
            return MIN_LOG_HEIGHT - 1;
        return MIN_LOG_HEIGHT;
    }
    if (height > MAX_LOG_HEIGHT)
        return MAX_LOG_HEIGHT;
    return height;
}

static int status_width_for_columns(int columns)
{
    int width = columns / 8;

    if (width < MIN_STATUS_WIDTH)
        return MIN_STATUS_WIDTH;
    if (width > MAX_STATUS_WIDTH)
        return MAX_STATUS_WIDTH;
    return width;
}

static void draw_small_screen(int rows, int columns)
{
    erase();
    mvaddstr(1, 2, "NetSail needs a larger terminal for this layout.");
    mvprintw(3, 2, "Minimum size: %d columns by %d rows.",
             MIN_SCREEN_WIDTH, MIN_SCREEN_HEIGHT);
    mvprintw(5, 2, "Current size: %d columns by %d rows.", columns, rows);
    mvaddstr(7, 2, "Resize the terminal, or press q to quit.");
    refresh();
}

void curses_display_draw(const struct BattleView *battle,
                         const struct CursesDisplay *display,
                         const char *status)
{
    int rows;
    int columns;
    int log_height;
    int log_y;
    int panel_y = 2;
    int panel_height;
    int map_x = 1;
    int map_width;
    int status_x;
    int status_width;
    int fleet_status_y;
    int fleet_status_height;

    getmaxyx(stdscr, rows, columns);
    erase();

    if (columns < MIN_SCREEN_WIDTH || rows < MIN_SCREEN_HEIGHT) {
        draw_small_screen(rows, columns);
        return;
    }

    log_height = log_height_for_rows(rows);
    log_y = rows - log_height - 3;
    panel_height = log_y - panel_y;
    status_width = status_width_for_columns(columns);
    map_width = columns - status_width - 4;
    if (map_width < MIN_MAP_WIDTH) {
        map_width = MIN_MAP_WIDTH;
        status_width = columns - map_width - 4;
    }
    status_x = map_x + map_width + 2;
    status_width = columns - status_x - 1;

    attron(A_BOLD);
    mvaddnstr(0, 2, "NETSAIL", columns - 4);
    attroff(A_BOLD);
    mvaddnstr(1, 2, battle->scenario, columns - 4);

    fleet_status_y = panel_y + GAME_STATUS_HEIGHT;
    fleet_status_height = panel_height - GAME_STATUS_HEIGHT;
    curses_display_draw_map(battle, panel_y, map_x, panel_height, map_width);
    curses_display_draw_game_status(battle, panel_y, status_x, status_width);
    curses_display_draw_fleet_status(battle, display, fleet_status_y, status_x,
                                     fleet_status_height, status_width);
    curses_display_draw_log(display, log_y, columns, log_height);

    mvaddnstr(rows - STATUS_ROW_FROM_BOTTOM, 2, status, columns - 4);
    attron(A_REVERSE);
    mvaddnstr(rows - 1, 2,
              "m Move  f Fire  l Load  b Board  r Repair  ? Help  q Quit  Up/Dn Fleet",
              columns - 4);
    attroff(A_REVERSE);
    refresh();
}
