#include "curses_input_internal.h"

#include <ctype.h>
#include <ncurses.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    STATUS_ROW_FROM_BOTTOM = 2
};

int curses_input_prompt_line(const struct BattleView *battle,
                             const char *prompt, char *buffer,
                             size_t capacity)
{
    size_t length = 0;

    if (capacity == 0)
        return 0;
    buffer[0] = '\0';

    for (;;) {
        int rows;
        int columns;
        int y;
        int prompt_width;
        int input_x;
        int key;
        size_t available;
        char turn_status[160];

        getmaxyx(stdscr, rows, columns);
        if (rows < STATUS_ROW_FROM_BOTTOM + 2 || columns < 4)
            return 0;
        y = rows - STATUS_ROW_FROM_BOTTOM;
        prompt_width = (int)strlen(prompt);
        if (prompt_width > columns - 4)
            prompt_width = columns - 4;
        input_x = 2 + prompt_width;
        available = (size_t)(columns - input_x - 2);

        snprintf(turn_status, sizeof(turn_status),
                 "Turn %u - %s to move", battle->turn,
                 battle->active_country);
        move(y - 1, 0);
        clrtoeol();
        mvaddnstr(y - 1, 2, turn_status, columns - 4);
        move(y, 0);
        clrtoeol();
        mvaddnstr(y, 2, prompt, columns - 4);
        mvaddnstr(y, input_x, buffer,
                  (int)(available < length ? available : length));
        move(y, input_x + (int)(length < available ? length : available));
        refresh();

        key = getch();
        if (key == KEY_RESIZE)
            continue;
        if (key == 27)
            return 0;
        if (key == '\n' || key == '\r' || key == KEY_ENTER)
            return 1;
        if (key == KEY_BACKSPACE || key == 127 || key == '\b') {
            if (length > 0)
                buffer[--length] = '\0';
            continue;
        }
        if (key >= ' ' && key <= '~' &&
            length + 1 < capacity && length < available) {
            buffer[length++] = (char)key;
            buffer[length] = '\0';
        }
    }
}

void curses_input_show_error(void)
{
    int rows;
    int columns;

    getmaxyx(stdscr, rows, columns);
    if (rows < STATUS_ROW_FROM_BOTTOM || columns < 4)
        return;
    move(rows - STATUS_ROW_FROM_BOTTOM, 0);
    clrtoeol();
    mvaddnstr(rows - STATUS_ROW_FROM_BOTTOM, 2,
              "Invalid input; please try again.", columns - 4);
    refresh();
    (void)napms(500);
}

int curses_input_prompt_choice(const struct BattleView *battle,
                               const char *prompt, const char *choices,
                               char *choice)
{
    char input[8];

    for (;;) {
        if (!curses_input_prompt_line(battle, prompt, input, sizeof(input)))
            return 0;
        if (input[0] != '\0' && input[1] == '\0') {
            char selected = (char)tolower((unsigned char)input[0]);

            if (strchr(choices, selected) != NULL) {
                *choice = selected;
                return 1;
            }
        }
        curses_input_show_error();
    }
}

int curses_input_prompt_count(const struct BattleView *battle,
                             const char *prompt, unsigned *count)
{
    char input[8];

    for (;;) {
        char *end;
        unsigned long value;
        size_t i;
        int digits_only = 1;

        if (!curses_input_prompt_line(battle, prompt, input, sizeof(input)))
            return 0;
        if (input[0] == '\0')
            continue;
        for (i = 0; input[i] != '\0'; ++i) {
            if (!isdigit((unsigned char)input[i])) {
                digits_only = 0;
                break;
            }
        }
        if (!digits_only)
            continue;
        value = strtoul(input, &end, 10);
        if (*end == '\0' && value <= 3) {
            *count = (unsigned)value;
            return 1;
        }
        curses_input_show_error();
    }
}
