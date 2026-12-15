#include "curses_input_internal.h"

#include "battle_helpers.h"
#include "movement.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

static int valid_find_filter(const char *filter)
{
    return strlen(filter) == 2 &&
           isalpha((unsigned char)filter[0]) &&
           (filter[1] == '?' || isdigit((unsigned char)filter[1]));
}

int curses_input_collect_text(const struct BattleView *battle,
                              struct Command *command)
{
    char input[64];
    int accepted;

    if (command->action == ACTION_MOVE) {
        char prompt[128];
        size_t index = battle_active_ship_index(battle);
        unsigned moves;
        unsigned turns;

        if (index == battle->ship_count ||
            !movement_allowances(&battle->ships[index], battle->wind_from,
                                 battle->wind_speed, &moves, &turns))
            return 0;
        snprintf(prompt, sizeof(prompt), "Move (%u, %s%u; e.g. l1r1): ",
                 moves,
                 battle->ships[index].movement.drift > 1 ? "'" : "",
                 turns);
        do {
            accepted = curses_input_prompt_line(battle, prompt, input,
                                                sizeof(input));
            if (!accepted)
                return 0;
            if (!movement_is_valid(input))
                curses_input_show_error();
        } while (!movement_is_valid(input));
    } else if (command->action == ACTION_SIGNAL) {
        accepted = curses_input_prompt_line(
            battle, "Signal (Enter sends; Esc cancels): ",
            input, sizeof(input));
    } else if (command->action == ACTION_FIND) {
        do {
            accepted = curses_input_prompt_line(
                battle, "Find ship (e.g. a?; Esc cancels): ",
                input, sizeof(input));
            if (!accepted)
                return 0;
            if (!valid_find_filter(input))
                curses_input_show_error();
        } while (!valid_find_filter(input));
    } else {
        return 0;
    }
    return accepted && command_set_text(command, input);
}
