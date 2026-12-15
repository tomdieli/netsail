#include "curses_actions.h"
#include "curses_ship_reports.h"
#include "mock_battle.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static const char *log_entry(const struct CursesDisplay *display,
                             size_t chronological_index)
{
    size_t first = (display->next + CURSES_LOG_CAPACITY - display->count) %
                   CURSES_LOG_CAPACITY;

    assert(chronological_index < display->count);
    return display->entries[(first + chronological_index) %
                            CURSES_LOG_CAPACITY];
}

static void set_active_ship_owned(struct CursesDisplay *display,
                                  const struct BattleView *battle)
{
    uint32_t owned_ship_ids[] = {0};

    assert(curses_display_set_owned_ship_ids(display, owned_ship_ids, 1,
                                             battle->ship_count));
}

int main(void)
{
    struct CursesDisplay display;
    const struct BattleView *battle = mock_battle();
    struct BattleView load_battle;
    struct ShipView load_ships[3];
    struct LocalBattlePreview *preview;
    const struct BattleView *preview_state;
    char status[128];
    char error[128];
    size_t count;

    memset(&display, 0, sizeof(display));
    set_active_ship_owned(&display, battle);
    curses_ship_report_inspect(battle, &display, 0, 0);
    assert(display.count == 3);
    assert(strstr(log_entry(&display, 0),
                  "Mistral (France) Heading W | Range 1") != NULL);
    assert(strstr(log_entry(&display, 0), "Base hit +2") != NULL);
    assert(strstr(log_entry(&display, 1), "H10/10") != NULL);
    assert(strstr(log_entry(&display, 2), "Ammo round/round") != NULL);

    memset(&display, 0, sizeof(display));
    set_active_ship_owned(&display, battle);
    curses_ship_report_inspect(battle, &display, 0, 1);
    assert(display.count == 5);
    assert(strstr(log_entry(&display, 0), "Other-player ships") != NULL);
    assert(strstr(log_entry(&display, 1), "Mistral") != NULL);
    assert(strstr(log_entry(&display, 1), "Heading W") != NULL);
    assert(strstr(log_entry(&display, 1), "Base hit +2") != NULL);
    assert(strstr(log_entry(&display, 1), "| Range 1") != NULL);
    assert(strstr(log_entry(&display, 3), "Vanguard") != NULL);

    memset(&display, 0, sizeof(display));
    set_active_ship_owned(&display, battle);
    count = curses_ship_report_find(battle, &display, "b0",
                                    status, sizeof(status));
    assert(count == 1);
    assert(strstr(status, "Vanguard") != NULL);
    assert(display.count == 3);
    assert(strstr(log_entry(&display, 0),
                  "Vanguard (Britain) - Rigging damaged") != NULL);
    assert(strncmp(log_entry(&display, 1), "Range ", 6) == 0);
    assert(strstr(log_entry(&display, 1), "Heading W") != NULL);
    assert(strstr(log_entry(&display, 1), "Base hit -1") != NULL);
    assert(strstr(log_entry(&display, 1), "@48,46") != NULL);
    assert(strstr(log_entry(&display, 1), "Cl3") != NULL);
    assert(strstr(log_entry(&display, 2), "H12/12") != NULL);
    assert(strstr(log_entry(&display, 2), "G5/5 C2/2") != NULL);
    assert(strstr(log_entry(&display, 2), "Lround/round") != NULL);

    memset(&display, 0, sizeof(display));
    set_active_ship_owned(&display, battle);
    count = curses_ship_report_find(battle, &display, "f?",
                                    status, sizeof(status));
    assert(count == 1);
    assert(strstr(status, "1 match for f?") != NULL);
    assert(strstr(log_entry(&display, 1), "Mistral") != NULL);
    assert(strstr(log_entry(&display, 1), "Heading") != NULL);
    assert(strstr(log_entry(&display, 1), "Base hit +2") != NULL);
    assert(strstr(log_entry(&display, 2), "Range 1") != NULL);

    memset(&display, 0, sizeof(display));
    set_active_ship_owned(&display, battle);
    assert(curses_ship_report_find(battle, &display, "a0",
                                   status, sizeof(status)) == 0);
    assert(strstr(status, "No other-player ships match") != NULL);

    memset(&display, 0, sizeof(display));
    set_active_ship_owned(&display, battle);
    assert(curses_ship_report_find(battle, &display, "z?",
                                   status, sizeof(status)) == 0);
    assert(strstr(status, "No other-player ships match z?") != NULL);

    assert(curses_ship_report_find(battle, &display, "aX",
                                   status, sizeof(status)) == 0);
    assert(strcmp(status, "Invalid ship filter.") == 0);

    memset(&display, 0, sizeof(display));
    for (count = 0; count < 10; ++count)
        curses_display_log_append(&display, "entry");
    curses_display_log_scroll(&display, 3);
    assert(display.scroll == 3);
    curses_display_log_scroll(&display, -3);
    assert(display.scroll == 0);

    {
        uint32_t owned_ship_ids[] = {0, 2};
        uint32_t duplicate_ship_ids[] = {1, 1};

        assert(curses_display_set_owned_ship_ids(&display, owned_ship_ids,
                                                 2, battle->ship_count));
        assert(curses_display_ship_is_owned(&display, 0));
        assert(!curses_display_ship_is_owned(&display, 1));
        assert(curses_display_fleet_scroll(&display, 1));
        assert(display.fleet_index == 1);
        assert(!curses_display_fleet_scroll(&display, 1));
        assert(curses_display_fleet_scroll(&display, -1));
        assert(display.fleet_index == 0);
        assert(!curses_display_set_owned_ship_ids(&display,
                                                  duplicate_ship_ids, 2,
                                                  battle->ship_count));
    }

        load_battle = *battle;
        memcpy(load_ships, battle->ships, sizeof(load_ships));
        load_ships[0].fire.loaded[0] = 0;
        load_ships[0].fire.load[0] = SHOT_EMPTY;
        load_battle.ships = load_ships;
        preview = local_battle_preview_create(&load_battle, error, sizeof(error));
        assert(preview != NULL);
        preview_state = local_battle_preview_view(preview);
        for (count = 0; count < 4; ++count)
            assert(local_battle_preview_advance_phase(
                preview, error, sizeof(error)));
        memset(&display, 0, sizeof(display));
        set_active_ship_owned(&display, battle);
        curses_action_load(preview, &display, SIDE_LEFT, AMMO_DOUBLE,
                           status, sizeof(status));
        assert(strstr(status, "Resolute: Port broadside loaded with double shot.") !=
               NULL);
        assert(preview_state->ships[0].fire.loaded[0]);
        assert(preview_state->ships[0].fire.load[0] == SHOT_DOUBLE);
        assert(display.count == 1);
        assert(strstr(log_entry(&display, 0), "double shot") != NULL);

        curses_action_load(preview, &display, SIDE_LEFT, AMMO_ROUND,
                           status, sizeof(status));
        assert(strstr(status, "Loading rejected: broadside is already loaded.") !=
               NULL);
        assert(preview_state->ships[0].fire.load[0] == SHOT_DOUBLE);
        local_battle_preview_destroy(preview);

    puts("curses action tests passed");
    return 0;
}
