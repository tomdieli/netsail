#ifndef CURSES_SHIP_REPORTS_H
#define CURSES_SHIP_REPORTS_H

#include "battle/view.h"
#include "curses_display.h"

#include <stddef.h>

void curses_ship_report_inspect(const struct BattleView *battle,
                               struct CursesDisplay *display,
                               size_t observer_index, int all_ships);
size_t curses_ship_report_find(const struct BattleView *battle,
                               struct CursesDisplay *display,
                               const char *filter,
                               char *status, size_t capacity);

#endif
