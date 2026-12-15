#ifndef CURSES_DISPLAY_INTERNAL_H
#define CURSES_DISPLAY_INTERNAL_H

#include "curses_display.h"

void curses_display_draw_box(int y, int x, int height, int width);
void curses_display_draw_map(const struct BattleView *battle,
                             int y, int x, int height, int width);
void curses_display_draw_game_status(const struct BattleView *battle,
                                     int y, int x, int width);
void curses_display_draw_fleet_status(const struct BattleView *battle,
                                      const struct CursesDisplay *display,
                                      int y, int x, int height, int width);
void curses_display_draw_log(const struct CursesDisplay *display,
                             int y, int width, int height);

#endif
