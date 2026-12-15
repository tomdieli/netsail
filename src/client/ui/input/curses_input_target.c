#include "curses_input_internal.h"

#include "battle_helpers.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>

static int prompt_target(const struct BattleView *battle,
                         enum CommandAction action, uint32_t *target)
{
    char prompt[128];
    char input[8];
    size_t i;
    size_t used;
    size_t observer;
    size_t available = 0;
    char *end;
    unsigned long choice;

    observer = battle_active_ship_index(battle);
    if (observer == battle->ship_count)
        return 0;
    used = (size_t)snprintf(prompt, sizeof(prompt), "Target");
    for (i = 0; i < battle->ship_count && used < sizeof(prompt); ++i) {
        int written;

        if (i == observer ||
            (action == ACTION_BOARD &&
             !combat_in_boarding_range(battle, observer, i)))
            continue;
        written = snprintf(prompt + used, sizeof(prompt) - used,
                           " %lu=%s", (unsigned long)i,
                           battle->ships[i].name);
        if (written < 0)
            return 0;
        if ((size_t)written >= sizeof(prompt) - used) {
            used = sizeof(prompt);
            break;
        }
        used += (size_t)written;
        ++available;
    }
    if (available == 0)
        return 0;
    if (used < sizeof(prompt))
        snprintf(prompt + used, sizeof(prompt) - used,
                 " (enter ship number)");

    for (;;) {
        size_t j;
        int digits_only = 1;

        if (!curses_input_prompt_line(battle, prompt, input, sizeof(input)) ||
            input[0] == '\0')
            return 0;
        for (j = 0; input[j] != '\0'; ++j) {
            if (!isdigit((unsigned char)input[j])) {
                digits_only = 0;
                break;
            }
        }
        if (!digits_only) {
            curses_input_show_error();
            continue;
        }
        choice = strtoul(input, &end, 10);
        if (*end == '\0' && choice < battle->ship_count &&
            choice != observer &&
            (action != ACTION_BOARD ||
             combat_in_boarding_range(battle, observer, (size_t)choice))) {
            *target = (uint32_t)choice;
            return 1;
        }
        curses_input_show_error();
    }
}

int curses_input_collect_target(const struct BattleView *battle,
                                struct Command *command)
{
    uint32_t target;

    if (!prompt_target(battle, command->action, &target))
        return 0;
    return command_set_target(command, target);
}
