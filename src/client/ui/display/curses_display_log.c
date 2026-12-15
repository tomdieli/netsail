#include "curses_display_internal.h"

#include <ncurses.h>
#include <stdio.h>
#include <string.h>

void curses_display_log_append(struct CursesDisplay *display,
                               const char *message)
{
    display->scroll = 0;
    snprintf(display->entries[display->next], CURSES_LOG_MESSAGE_LENGTH,
             "%s", message);
    display->next = (display->next + 1) % CURSES_LOG_CAPACITY;
    if (display->count < CURSES_LOG_CAPACITY)
        ++display->count;
}

void curses_display_log_scroll(struct CursesDisplay *display, int lines)
{
    size_t oldest_offset;

    if (display == NULL || lines == 0)
        return;
    oldest_offset = display->count > 0 ? display->count - 1 : 0;
    if (lines > 0) {
        size_t increase = (size_t)lines;

        if (increase > oldest_offset - display->scroll)
            display->scroll = oldest_offset;
        else
            display->scroll += increase;
    } else {
        size_t decrease = (size_t)(-(lines + 1)) + 1;

        display->scroll = decrease > display->scroll
                              ? 0 : display->scroll - decrease;
    }
}

void curses_display_log_init(struct CursesDisplay *display,
                             const struct BattleView *battle)
{
    size_t i;

    memset(display, 0, sizeof(*display));
    for (i = 0; i < battle->message_count; ++i)
        curses_display_log_append(display, battle->messages[i]);
}

int curses_display_set_owned_ship_ids(struct CursesDisplay *display,
                                      const uint32_t ship_ids[],
                                      size_t owned_ship_count,
                                      size_t ship_count)
{
    unsigned char flags[NETSAIL_MAX_SHIPS] = {0};
    size_t i;

    if (display == NULL || ship_count > NETSAIL_MAX_SHIPS ||
        owned_ship_count > ship_count ||
        (owned_ship_count > 0 && ship_ids == NULL))
        return 0;
    for (i = 0; i < owned_ship_count; ++i) {
        if (ship_ids[i] >= ship_count || flags[ship_ids[i]])
            return 0;
        flags[ship_ids[i]] = 1;
    }
    memcpy(display->owned_ship_flags, flags, sizeof(flags));
    if (owned_ship_count > 0)
        memcpy(display->owned_ship_ids, ship_ids,
               owned_ship_count * sizeof(*ship_ids));
    display->owned_ship_count = owned_ship_count;
    display->ship_count = ship_count;
    display->fleet_index = 0;
    return 1;
}

int curses_display_ship_is_owned(const struct CursesDisplay *display,
                                 size_t ship_index)
{
    return display != NULL && ship_index < display->ship_count &&
           display->owned_ship_flags[ship_index] != 0;
}

int curses_display_fleet_scroll(struct CursesDisplay *display, int direction)

{
    if (display == NULL || direction == 0 ||
        display->owned_ship_count == 0)
        return 0;
    if (direction < 0) {
        if (display->fleet_index > 0)
            --display->fleet_index;
        else
            return 0;
    } else if (display->fleet_index + 1 < display->owned_ship_count) {
        ++display->fleet_index;
    } else {
        return 0;
    }
    return 1;
}

void curses_display_draw_log(const struct CursesDisplay *display,
                             int y, int width, int height)
{
    int available_rows = height - 2;
    size_t visible;
    size_t first;
    size_t i;
    size_t max_scroll;
    size_t scroll;

    curses_display_draw_box(y, 1, height, width - 2);
    attron(A_BOLD);
    mvaddnstr(y, 3, "Log", width - 6);
    attroff(A_BOLD);

    visible = display->count;
    if (visible > (size_t)available_rows)
        visible = (size_t)available_rows;
    first = (display->next + CURSES_LOG_CAPACITY - display->count) %
            CURSES_LOG_CAPACITY;
    max_scroll = display->count > visible ? display->count - visible : 0;
    scroll = display->scroll > max_scroll ? max_scroll : display->scroll;
    first = (first + max_scroll - scroll) % CURSES_LOG_CAPACITY;
    if (max_scroll > 0) {
        attron(A_BOLD);
        mvaddnstr(y, 3, "Log (PgUp/PgDn)", width - 6);
        attroff(A_BOLD);
    }
    for (i = 0; i < visible; ++i)
        mvaddnstr(y + 1 + (int)i, 3,
                  display->entries[(first + i) % CURSES_LOG_CAPACITY],
                  width - 6);
}
