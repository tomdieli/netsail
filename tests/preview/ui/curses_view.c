#include "curses_view.h"

#include "curses_display.h"
#include "curses_input.h"
#include "command.h"
#include "rules/combat/combat.h"
#include "movement.h"
#include "battle_helpers.h"
#include "curses_actions.h"
#include "curses_ship_reports.h"
#include "local_battle_preview.h"

#include <ncurses.h>
#include <stdio.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

static int action_phase(const struct LocalBattlePreview *preview,
                        enum CommandAction action,
                        enum LocalBattlePreviewPhase *required)
{
    switch (action) {
    case ACTION_UNFOUL:
        *required = PREVIEW_PHASE_UNFOULING;
        break;
    case ACTION_MOVE:
        *required = PREVIEW_PHASE_MOVEMENT;
        break;
    case ACTION_GRAPPLE:
        *required = PREVIEW_PHASE_GRAPPLING;
        break;
    case ACTION_FIRE:
    case ACTION_LOAD:
        *required = PREVIEW_PHASE_COMBAT;
        break;
    case ACTION_BOARD:
    case ACTION_RECALL:
        *required = PREVIEW_PHASE_MELEE;
        break;
    default:
        return 1;
    }
    return local_battle_preview_phase(preview) == *required;
}

static int has_boardable_target(const struct LocalBattlePreview *preview)
{
    const struct BattleView *battle = local_battle_preview_view(preview);
    size_t i;

    for (i = 0; i < battle->ship_count; ++i) {
        if (local_battle_preview_can_board(preview, i))
            return 1;
    }
    return 0;
}

int run_curses_view(const struct BattleView *battle)
{
    struct LocalBattlePreview *preview;
    const struct BattleView *local_battle;
    struct CursesDisplay display;
    char status[256];
    char error[128];
    uint32_t owned_ship_ids[NETSAIL_MAX_SHIPS];
    size_t owned_ship_count = 0;
    size_t i;
    int key;

    preview = local_battle_preview_create(battle, error, sizeof(error));
    if (preview == NULL)
        return EXIT_FAILURE;
    local_battle = local_battle_preview_view(preview);
    if (local_battle->ship_count > NETSAIL_MAX_SHIPS) {
        fprintf(stderr, "preview has too many ships for the ownership view\n");
        local_battle_preview_destroy(preview);
        return EXIT_FAILURE;
    }
    snprintf(status, sizeof(status), "Turn %u begins: %s to move.",
             local_battle->turn, local_battle->active_country);
    for (i = 0; i < local_battle->ship_count; ++i) {
        if (strcmp(local_battle->ships[i].country,
                   local_battle->active_country) == 0)
            owned_ship_ids[owned_ship_count++] = (uint32_t)i;
    }
    curses_display_log_init(&display, local_battle);
    if (!curses_display_set_owned_ship_ids(&display, owned_ship_ids,
                                           owned_ship_count,
                                           local_battle->ship_count)) {
        fprintf(stderr, "could not initialize preview ship ownership\n");
        local_battle_preview_destroy(preview);
        return EXIT_FAILURE;
    }
    if (initscr() == NULL) {
        local_battle_preview_destroy(preview);
        return EXIT_FAILURE;
    }

    curses_display_log_append(&display, status);
    cbreak();
    noecho();
    keypad(stdscr, TRUE);

    for (;;) {
        struct Command command;
        char display_status[sizeof(status)];

        snprintf(display_status, sizeof(display_status), "%s | %.240s",
                 local_battle_preview_phase_name(
                     local_battle_preview_phase(preview)), status);
        curses_display_draw(local_battle, &display, display_status);
        key = getch();
        if (key == KEY_RESIZE)
            continue;
        if (key == KEY_UP || key == KEY_DOWN) {
            int direction = key == KEY_UP ? -1 : 1;

            if (curses_display_fleet_scroll(&display, direction))
                snprintf(status, sizeof(status), "Owned ship card changed.");
            else
                snprintf(status, sizeof(status),
                         "No more owned ships in that direction.");
            continue;
        }
        if (key == KEY_PPAGE) {
            curses_display_log_scroll(&display, 3);
            snprintf(status, sizeof(status),
                     "Older log entries; press Page Down for newer entries.");
            continue;
        }
        if (key == KEY_NPAGE) {
            curses_display_log_scroll(&display, -3);
            snprintf(status, sizeof(status), "Log view moved toward newer entries.");
            continue;
        }
        if (key == 'q' || key == 'Q')
            break;
        if (key == ']') {
            (void)local_battle_preview_advance_phase(
                preview, status, sizeof(status));
            curses_display_log_append(&display, status);
            continue;
        }
        if (key == '?') {
            curses_input_show_help();
            continue;
        }
        if (curses_action_handle_view_key(key, status, sizeof(status)))
            continue;
        if (!command_begin(&command, (char)key)) {
            snprintf(status, sizeof(status), "Unknown command: %c", key);
            continue;
        }
        if (command.action == ACTION_QUIT)
            break;
        {
            enum LocalBattlePreviewPhase required = PREVIEW_PHASE_UNFOULING;

            if (!action_phase(preview, command.action, &required)) {
                snprintf(status, sizeof(status),
                         "%s is only available in the %s phase.",
                         command.action == ACTION_UNFOUL ? "Unfoul" :
                         command.action == ACTION_MOVE ? "Movement" :
                         command.action == ACTION_GRAPPLE ? "Grapple" :
                         command.action == ACTION_FIRE ? "Fire" :
                         command.action == ACTION_LOAD ? "Load" :
                         command.action == ACTION_BOARD ? "Board" :
                         "Recall",
                         local_battle_preview_phase_name(required));
                curses_display_log_append(&display, status);
                continue;
            }
        }
        if (command.action == ACTION_FIRE) {
            size_t shooter = battle_active_ship_index(local_battle);

            if (shooter == local_battle->ship_count) {
                snprintf(status, sizeof(status),
                         "No ship available for %s to fire.",
                         local_battle->active_country);
                curses_display_log_append(&display, status);
            } else {
                curses_action_fire(preview, &display,
                                status, sizeof(status));
            }
            continue;
        }
        if (command.action == ACTION_INSPECT) {
            size_t observer = battle_active_ship_index(local_battle);

            if (observer == local_battle->ship_count) {
                snprintf(status, sizeof(status),
                         "No ship available for %s to inspect from.",
                         local_battle->active_country);
                curses_display_log_append(&display, status);
            } else {
                curses_ship_report_inspect(local_battle, &display, observer,
                                           command.choice == 'I');
                snprintf(status, sizeof(status),
                         command.choice == 'i'
                             ? "Nearest other-player contact added to log."
                             : "Other-player ship report added to log.");
            }
            continue;
        }
        if (command.action == ACTION_FIND) {
            if (curses_input_collect(local_battle, &command)) {
                (void)curses_ship_report_find(local_battle, &display,
                                              command.text, status,
                                              sizeof(status));
            } else {
                snprintf(status, sizeof(status),
                         "Find cancelled; battle unchanged.");
            }
            continue;
        }
        if (command.action == ACTION_BOARD) {
            if (!has_boardable_target(preview)) {
                snprintf(status, sizeof(status),
                         "Boarding unavailable: no fouled or grappled target "
                         "within range 1.");
                curses_display_log_append(&display, status);
                continue;
            }
        }
        if (curses_input_collect(local_battle, &command)) {
            if (command.action == ACTION_MOVE) {
                if (local_battle_preview_move(preview, command.text,
                                              error, sizeof(error))) {
                    size_t index = battle_active_ship_index(local_battle);
                    const struct ShipView *ship = &local_battle->ships[index];
                    snprintf(status, sizeof(status),
                             "Local movement preview: %s now heading %s "
                             "at (%u, %u).",
                             ship->name, battle_heading_name(ship->heading),
                             ship->x, ship->y);
                } else {
                    snprintf(status, sizeof(status), "Movement rejected: %s.",
                             error);
                }
            } else if (command.action == ACTION_LOAD) {
                curses_action_load(preview, &display, command.side,
                                   command.ammo, status, sizeof(status));
            } else if (command.action == ACTION_GRAPPLE) {
                (void)local_battle_preview_grapple(
                    preview, command.target_id, command.choice == 'g',
                    status, sizeof(status));
            } else if (command.action == ACTION_UNFOUL) {
                if (command.choice == 'y') {
                    (void)local_battle_preview_unfoul(
                        preview, command.target_id, status, sizeof(status));
                } else {
                    snprintf(status, sizeof(status),
                             "Unfouling with %s cancelled.",
                             battle_ship_name(local_battle,
                                             command.target_id));
                }
            } else if (command.action == ACTION_BOARD) {
                (void)local_battle_preview_board(
                    preview, command.target_id, command.crew,
                    command.defense_crew, status, sizeof(status));
            } else if (command.action == ACTION_RECALL) {
                (void)local_battle_preview_recall(preview, status,
                                                  sizeof(status));
            } else {
                curses_action_describe(local_battle, &command,
                                 status, sizeof(status));
            }
            curses_display_log_append(&display, status);
        } else {
            snprintf(status, sizeof(status), "Command cancelled; battle unchanged.");
        }
    }

    endwin();
    local_battle_preview_destroy(preview);
    return EXIT_SUCCESS;
}
