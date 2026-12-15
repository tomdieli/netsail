#include "curses_input.h"

#include "curses_input_internal.h"
#include "battle/contacts.h"

int curses_input_collect(const struct BattleView *battle,
                         struct Command *command)
{
    while (command->phase != PHASE_COMPLETE) {
        char choice;
        unsigned count;

        switch (command->phase) {
        case PHASE_WAIT_FOR_TEXT:
            return curses_input_collect_text(battle, command);

        case PHASE_WAIT_FOR_TARGET:
            if (!curses_input_collect_target(battle, command))
                return 0;
            break;

        case PHASE_WAIT_FOR_ACTION:
            if (battle != NULL && command->target_id < battle->ship_count &&
                battle->has_active_ship &&
                battle_ships_are_grappled(
                    battle->ships, battle->ship_count,
                    battle->active_ship_index, command->target_id)) {
                if (!curses_input_prompt_choice(
                        battle,
                        "Attempt to ungrapple? (u=yes, g=skip; Esc cancels): ",
                        "gu", &choice))
                    return 0;
            } else if (!curses_input_prompt_choice(
                           battle,
                           "Attempt to grapple? (g=yes, u=skip; Esc cancels): ",
                           "gu", &choice)) {
                return 0;
            }
            return command_set_choice(command, choice);

        case PHASE_WAIT_FOR_AIM:
            if (!curses_input_prompt_choice(
                    battle, "Aim hull/rigging, fire, or hold? "
                    "(h/r/y/n; Esc cancels): ", "hryn", &choice))
                return 0;
            return command_set_aim(command, choice);

        case PHASE_WAIT_FOR_CONFIRM:
            if (command->action == ACTION_CHANGE_SAILS) {
                if (!curses_input_prompt_choice(
                        battle, "Change sail setting? (y/n; Esc cancels): ",
                        "yn", &choice))
                    return 0;
            } else if (command->action == ACTION_UNFOUL) {
                if (!curses_input_prompt_choice(
                        battle, "Attempt to unfoul? (y/n; Esc cancels): ",
                        "yn", &choice))
                    return 0;
            } else {
                return 0;
            }
            return command_set_choice(command, choice);

        case PHASE_WAIT_FOR_SIDE:
            if (!curses_input_prompt_choice(
                    battle, "Broadside (left/right, l/r; Esc cancels): ",
                    "lr", &choice))
                return 0;
            if (!command_set_side(command,
                    choice == 'l' ? SIDE_LEFT : SIDE_RIGHT))
                return 0;
            break;

        case PHASE_WAIT_FOR_AMMO:
            if (!curses_input_prompt_choice(
                    battle, "Ammunition (round/double/chain/grape, "
                    "r/d/c/g; Esc cancels): ", "rdcg", &choice))
                return 0;
            switch (choice) {
            case 'r': return command_set_ammo(command, AMMO_ROUND);
            case 'd': return command_set_ammo(command, AMMO_DOUBLE);
            case 'c': return command_set_ammo(command, AMMO_CHAIN);
            default: return command_set_ammo(command, AMMO_GRAPE);
            }

        case PHASE_WAIT_FOR_CREW:
            if (!curses_input_prompt_count(
                    battle, "Crew sections to board (0-3; Esc cancels): ",
                    &count))
                return 0;
            if (!command_set_crew(command, count))
                return 0;
            break;

        case PHASE_WAIT_FOR_DEFENSE_CREW:
            if (!curses_input_prompt_count(
                    battle, "Sections to defend (0-3; Esc cancels): ",
                    &count))
                return 0;
            return command_set_defense_crew(command, count);

        case PHASE_WAIT_FOR_REPAIR:
            if (!curses_input_prompt_choice(
                    battle, "Repair hull, guns, or rigging? "
                    "(h/g/r; Esc cancels): ", "hgr", &choice))
                return 0;
            switch (choice) {
            case 'h': return command_set_repair(command, REPAIR_HULL);
            case 'g': return command_set_repair(command, REPAIR_GUNS);
            default: return command_set_repair(command, REPAIR_RIGGING);
            }

        default:
            return 0;
        }
    }
    return 1;
}
