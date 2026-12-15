#ifndef CURSES_DISPLAY_H
#define CURSES_DISPLAY_H

#include "battle/view.h"

#include <stddef.h>
#include <stdint.h>

enum {
    CURSES_LOG_CAPACITY = 64,
    CURSES_LOG_MESSAGE_LENGTH = 256
};

struct CursesDisplay {
    char entries[CURSES_LOG_CAPACITY][CURSES_LOG_MESSAGE_LENGTH];
    size_t count;
    size_t next;
    size_t scroll;
    uint32_t owned_ship_ids[NETSAIL_MAX_SHIPS];
    unsigned char owned_ship_flags[NETSAIL_MAX_SHIPS];
    size_t owned_ship_count;
    size_t ship_count;
    size_t fleet_index;
};

void curses_display_log_init(struct CursesDisplay *display,
                             const struct BattleView *battle);
int curses_display_set_owned_ship_ids(struct CursesDisplay *display,
                                      const uint32_t ship_ids[],
                                      size_t owned_ship_count,
                                      size_t ship_count);
int curses_display_ship_is_owned(const struct CursesDisplay *display,
                                 size_t ship_index);
int curses_display_fleet_scroll(struct CursesDisplay *display, int direction);
void curses_display_log_append(struct CursesDisplay *display,
                               const char *message);
void curses_display_log_scroll(struct CursesDisplay *display, int lines);
void curses_display_draw(const struct BattleView *battle,
                         const struct CursesDisplay *display,
                         const char *status);

#endif
