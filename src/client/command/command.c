#include "command.h"

#include <string.h>

static void reset(struct Command *command)
{
    memset(command, 0, sizeof(*command));
    command->action = ACTION_NONE;
    command->phase = PHASE_IDLE;
}

void command_cancel(struct Command *command)
{
    if (command == NULL)
        return;
    reset(command);
    command->phase = PHASE_CANCELLED;
}

int command_begin(struct Command *command, char key)
{
    if (command == NULL)
        return 0;

    reset(command);
    switch (key) {
    case 'm':
        command->action = ACTION_MOVE;
        command->phase = PHASE_WAIT_FOR_TEXT;
        break;
    case 's':
        command->action = ACTION_SIGNAL;
        command->phase = PHASE_WAIT_FOR_TEXT;
        break;
    case 'g':
        command->action = ACTION_GRAPPLE;
        command->phase = PHASE_WAIT_FOR_TARGET;
        break;
    case 'u':
        command->action = ACTION_UNFOUL;
        command->phase = PHASE_WAIT_FOR_TARGET;
        break;
    case 'b':
        command->action = ACTION_BOARD;
        command->phase = PHASE_WAIT_FOR_TARGET;
        break;
    case 'f':
        command->action = ACTION_FIRE;
        command->phase = PHASE_COMPLETE;
        break;
    case 'l':
        command->action = ACTION_LOAD;
        command->phase = PHASE_WAIT_FOR_SIDE;
        break;
    case 'c':
        command->action = ACTION_CHANGE_SAILS;
        command->phase = PHASE_WAIT_FOR_CONFIRM;
        break;
    case 'r':
        command->action = ACTION_REPAIR;
        command->phase = PHASE_WAIT_FOR_REPAIR;
        break;
    case 'i':
    case 'I':
        command->action = ACTION_INSPECT;
        command->phase = PHASE_COMPLETE;
        command->target_id = UINT32_MAX;
        command->choice = key;
        break;
    case 'L':
        command->action = ACTION_UNLOAD;
        command->phase = PHASE_COMPLETE;
        break;
    case 'B':
        command->action = ACTION_RECALL;
        command->phase = PHASE_COMPLETE;
        break;
    case 'F':
        command->action = ACTION_FIND;
        command->phase = PHASE_WAIT_FOR_TEXT;
        break;
    case 'v':
        command->action = ACTION_VERSION;
        command->phase = PHASE_COMPLETE;
        break;
    case 'q':
    case 'Q':
        command->action = ACTION_QUIT;
        command->phase = PHASE_COMPLETE;
        break;
    default:
        return 0;
    }
    return 1;
}

int command_set_text(struct Command *command, const char *text)
{
    if (command == NULL || text == NULL ||
        command->phase != PHASE_WAIT_FOR_TEXT ||
        strlen(text) >= sizeof(command->text))
        return 0;
    memcpy(command->text, text, strlen(text) + 1);

    command->phase = PHASE_COMPLETE;
    return 1;
}

int command_set_target(struct Command *command, uint32_t target_id)
{
    if (command == NULL ||
        command->phase != PHASE_WAIT_FOR_TARGET)
        return 0;

    command->target_id = target_id;
    switch (command->action) {
    case ACTION_GRAPPLE:
        command->phase = PHASE_WAIT_FOR_ACTION;
        break;
    case ACTION_UNFOUL:
        command->phase = PHASE_WAIT_FOR_CONFIRM;
        break;
    case ACTION_BOARD:
        command->phase = PHASE_WAIT_FOR_CREW;
        break;
    default:
        command->phase = PHASE_COMPLETE;
        break;
    }
    return 1;
}

int command_set_choice(struct Command *command, char choice)
{
    if (command == NULL ||
        (command->phase != PHASE_WAIT_FOR_ACTION &&
         command->phase != PHASE_WAIT_FOR_CONFIRM))
        return 0;

    if (command->action == ACTION_GRAPPLE) {
        if (choice != 'g' && choice != 'u')
            return 0;
    } else if (command->action == ACTION_UNFOUL ||
               command->action == ACTION_CHANGE_SAILS) {
        if (choice != 'y' && choice != 'n')
            return 0;
    } else {
        return 0;
    }

    command->choice = choice;
    command->phase = PHASE_COMPLETE;
    return 1;
}

int command_set_aim(struct Command *command, char aim)
{
    if (command == NULL || command->phase != PHASE_WAIT_FOR_AIM)
        return 0;
    if (aim != 'h' && aim != 'r' && aim != 'y' && aim != 'n')
        return 0;
    command->aim = aim;
    command->phase = PHASE_COMPLETE;
    return 1;
}

int command_set_side(struct Command *command, enum Side side)
{
    if (command == NULL ||
        command->phase != PHASE_WAIT_FOR_SIDE ||
        (side != SIDE_LEFT && side != SIDE_RIGHT))
        return 0;

    command->side = side;
    command->phase = command->action == ACTION_LOAD
        ? PHASE_WAIT_FOR_AMMO
        : PHASE_WAIT_FOR_TARGET;
    return 1;
}

int command_set_ammo(struct Command *command, enum Ammo ammo)
{
    if (command == NULL ||
        command->phase != PHASE_WAIT_FOR_AMMO ||
        ammo < AMMO_GRAPE || ammo > AMMO_DOUBLE)
        return 0;

    command->ammo = ammo;
    command->phase = PHASE_COMPLETE;
    return 1;
}

int command_set_crew(struct Command *command, unsigned crew)
{
    if (command == NULL || crew > 3 ||
        command->phase != PHASE_WAIT_FOR_CREW)
        return 0;

    command->crew = crew;
    command->phase = command->action == ACTION_BOARD
        ? PHASE_WAIT_FOR_DEFENSE_CREW
        : PHASE_COMPLETE;
    return 1;
}

int command_set_defense_crew(struct Command *command,
                                     unsigned crew)
{
    if (command == NULL || crew > 3 ||
        command->phase != PHASE_WAIT_FOR_DEFENSE_CREW)
        return 0;

    command->defense_crew = crew;
    command->phase = PHASE_COMPLETE;
    return 1;
}

int command_set_repair(struct Command *command,
                               enum RepairType repair)
{
    if (command == NULL ||
        command->phase != PHASE_WAIT_FOR_REPAIR)
        return 0;
    if (repair != REPAIR_HULL &&
        repair != REPAIR_GUNS &&
        repair != REPAIR_RIGGING)
        return 0;

    command->repair = repair;
    command->phase = PHASE_COMPLETE;
    return 1;
}
