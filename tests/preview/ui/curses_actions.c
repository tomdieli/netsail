#include "curses_actions.h"

#include "battle_helpers.h"
#include "rules/combat/combat.h"
#include "curses_input.h"

#include <stdio.h>
#include <string.h>

void curses_action_fire(struct LocalBattlePreview *preview,
                        struct CursesDisplay *display,
                        char *status, size_t capacity)
{
    const struct BattleView *battle = local_battle_preview_view(preview);
    struct FireOpportunity opportunities[2];
    char reasons[2][128];
    int available[2] = {0, 0};
    int has_opportunity = 0;
    unsigned side;

    for (side = 0; side < 2; ++side) {
        available[side] = local_battle_preview_fire_opportunity(
            preview, side, &opportunities[side], reasons[side],
            sizeof(reasons[side]));
        if (available[side])
            has_opportunity = 1;
    }
    if (!has_opportunity) {
        for (side = 0; side < 2; ++side) {
            snprintf(status, capacity, "%s broadside: %s.",
                     side == 0 ? "Left" : "Right", reasons[side]);
            curses_display_log_append(display, status);
        }
        return;
    }

    for (side = 0; side < 2; ++side) {
        enum FireAim aim;

        if (!available[side])
            continue;
        if (combat_is_raking(&battle->ships[
                                 battle_active_ship_index(battle)],
                             &battle->ships[opportunities[side].target])) {
            snprintf(status, capacity,
                     "%s broadside has a rake on %s; improved rake hit table.",
                     side == 0 ? "Left" : "Right",
                     battle->ships[opportunities[side].target].name);
            curses_display_log_append(display, status);
            curses_display_draw(battle, display, status);
        }
        if (!curses_input_fire_aim(battle, &opportunities[side], &aim)) {
            snprintf(status, capacity, "Firing sequence cancelled.");
            return;
        }
        if (aim == FIRE_HOLD) {
            snprintf(status, capacity, "%s broadside holds fire.",
                     side == 0 ? "Left" : "Right");
            curses_display_log_append(display, status);
            continue;
        }
        if (!local_battle_preview_fire(preview, &opportunities[side], aim,
                                       status, capacity)) {
            snprintf(status, capacity,
                     "%s broadside could not resolve the shot.",
                     side == 0 ? "Left" : "Right");
        }
        curses_display_log_append(display, status);
    }
}

void curses_action_load(struct LocalBattlePreview *preview,
                        struct CursesDisplay *display,
                        enum Side side, enum Ammo ammo,
                        char *status, size_t capacity)
{
    static const enum ShotType shots[] = {
        SHOT_GRAPE, SHOT_CHAIN, SHOT_ROUND, SHOT_DOUBLE
    };
    const struct BattleView *battle = local_battle_preview_view(preview);
    char result[128];

    if (battle == NULL || side < SIDE_LEFT || side > SIDE_RIGHT ||
        ammo < AMMO_GRAPE || ammo > AMMO_DOUBLE) {
        snprintf(status, capacity, "Invalid loading request.");
        curses_display_log_append(display, status);
        return;
    }
    if (!local_battle_preview_load(preview, (unsigned)side, shots[ammo],
                                   result, sizeof(result))) {
        snprintf(status, capacity, "Loading rejected: %s.", result);
    } else {
        size_t ship_index = battle_active_ship_index(battle);

        snprintf(status, capacity, "%s: %s.",
                 battle->ships[ship_index].name, result);
    }
    curses_display_log_append(display, status);
}

void curses_action_describe(const struct BattleView *battle,
                            const struct Command *command,
                            char *status, size_t capacity)
{
    const char *target = battle_ship_name(battle, command->target_id);

    switch (command->action) {
    case ACTION_MOVE:
        snprintf(status, capacity, "Preview only: move command \"%s\"; state unchanged.",
                 command->text);
        break;
    case ACTION_SIGNAL:
        snprintf(status, capacity, "Preview only: signal \"%s\"; not sent.", command->text);
        break;
    case ACTION_GRAPPLE:
        snprintf(status, capacity, "Preview only: %s %s; state unchanged.",
                 command->choice == 'g' ? "grapple" : "ungrapple", target);
        break;
    case ACTION_UNFOUL:
        snprintf(status, capacity,
                 command->choice == 'y'
                     ? "Preview only: attempt to unfoul %s; state unchanged."
                     : "Unfouling with %s cancelled.",
                 target);
        break;
    case ACTION_BOARD:
        snprintf(status, capacity,
                 "Preview only: board %s with %u; defend with %u; state unchanged.",
                 target, command->crew, command->defense_crew);
        break;
    case ACTION_FIRE:
        if (command->aim == 'h' || command->aim == 'r')
            snprintf(status, capacity, "Preview only: aim at the %s; no shot fired.",
                     command->aim == 'h' ? "hull" : "rigging");
        else if (command->aim == 'y')
            snprintf(status, capacity, "Fire confirmed in preview; no shot fired.");
        else
            snprintf(status, capacity, "Firing cancelled.");
        break;
    case ACTION_LOAD:
        {
            static const char *const ammo_names[] = {
                "grape", "chain", "round", "double"
            };
            snprintf(status, capacity, "Preview only: load %s broadside with %s.",
                     command->side == SIDE_LEFT ? "left" : "right",
                     ammo_names[command->ammo]);
        }
        break;
    case ACTION_CHANGE_SAILS:
        snprintf(status, capacity, "Sail change %s in preview; state unchanged.",
                 command->choice == 'y' ? "accepted" : "declined");
        break;
    case ACTION_REPAIR:
        snprintf(status, capacity, "Preview only: repair choice '%c'; state unchanged.",
                 command->repair == REPAIR_HULL ? 'h' :
                 command->repair == REPAIR_GUNS ? 'g' : 'r');
        break;
    case ACTION_INSPECT:
        snprintf(status, capacity, "Sighting report added to the message log.");
        break;
    case ACTION_UNLOAD:
        snprintf(status, capacity, "Preview only: unload broadsides; state unchanged.");
        break;
    case ACTION_RECALL:
        snprintf(status, capacity, "Preview only: recall boarding parties; state unchanged.");
        break;
    case ACTION_FIND:
        snprintf(status, capacity, "Find results for \"%s\" are in the log.",
                 command->text);
        break;
    case ACTION_VERSION:
        snprintf(status, capacity, "NetSail input-preview prototype.");
        break;
    default:
        snprintf(status, capacity, "Command preview complete; game state is unchanged.");
        break;
    }
}

int curses_action_handle_view_key(int key, char *status, size_t capacity)
{
    const char *message = NULL;

    switch (key) {
    case 'C': message = "Center view requested (mock view does not scroll)."; break;
    case 'U': message = "Move view up requested (mock view does not scroll)."; break;
    case 'D':
    case 'N': message = "Move view down requested (mock view does not scroll)."; break;
    case 'H': message = "Move view left requested (mock view does not scroll)."; break;
    case 'J': message = "Move view right requested (mock view does not scroll)."; break;
    case 'S': message = "Follow-ship toggle requested (preview only)."; break;
    case '\f': message = "Screen redrawn."; break;
    default: return 0;
    }
    snprintf(status, capacity, "%s", message);
    return 1;
}
