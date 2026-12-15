#include "command.h"

#include <assert.h>
#include <stdint.h>

int main(void)
{
    struct Command command;

    assert(command_begin(&command, 'm'));
    assert(command.action == ACTION_MOVE);
    assert(command.phase == PHASE_WAIT_FOR_TEXT);
    assert(command_set_text(&command, "r2"));
    assert(command.phase == PHASE_COMPLETE);

    assert(command_begin(&command, 's'));
    assert(command.phase == PHASE_WAIT_FOR_TEXT);
    assert(command_set_text(&command, "Stand by"));
    assert(command.phase == PHASE_COMPLETE);

    assert(command_begin(&command, 'f'));
    assert(command.phase == PHASE_COMPLETE);

    assert(command_begin(&command, 'l'));
    assert(command_set_side(&command, SIDE_LEFT));
    assert(command_set_ammo(&command, AMMO_ROUND));
    assert(command.side == SIDE_LEFT);
    assert(command.ammo == AMMO_ROUND);
    assert(command.phase == PHASE_COMPLETE);

    assert(command_begin(&command, 'g'));
    assert(command_set_target(&command, 2));
    assert(command.phase == PHASE_WAIT_FOR_ACTION);
    assert(!command_set_choice(&command, 'x'));
    assert(command_set_choice(&command, 'g'));
    assert(command.target_id == 2);
    assert(command.choice == 'g');

    assert(command_begin(&command, 'u'));
    assert(command_set_target(&command, 1));
    assert(command.phase == PHASE_WAIT_FOR_CONFIRM);
    assert(command_set_choice(&command, 'y'));
    assert(command.target_id == 1);
    assert(command.choice == 'y');

    assert(command_begin(&command, 'b'));
    assert(command_set_target(&command, 2));
    assert(!command_set_crew(&command, 4));
    assert(command_set_crew(&command, 0));
    assert(command.phase == PHASE_WAIT_FOR_DEFENSE_CREW);
    assert(command_set_defense_crew(&command, 3));

    assert(command_begin(&command, 'b'));
    assert(command_set_target(&command, 2));
    assert(command_set_crew(&command, 2));
    assert(command.phase == PHASE_WAIT_FOR_DEFENSE_CREW);
    assert(command_set_defense_crew(&command, 1));
    assert(command.target_id == 2);
    assert(command.crew == 2);
    assert(command.defense_crew == 1);

    assert(command_begin(&command, 'c'));
    assert(command_set_choice(&command, 'n'));
    assert(command.action == ACTION_CHANGE_SAILS);

    assert(command_begin(&command, 'r'));
    assert(command_set_repair(&command, REPAIR_GUNS));
    assert(command.repair == REPAIR_GUNS);

    assert(command_begin(&command, 'F'));
    assert(command_set_text(&command, "a?"));
    assert(command.action == ACTION_FIND);

    assert(command_begin(&command, 'L'));
    assert(command.action == ACTION_UNLOAD);
    assert(command.phase == PHASE_COMPLETE);

    assert(command_begin(&command, 'B'));
    assert(command.action == ACTION_RECALL);
    assert(command.phase == PHASE_COMPLETE);

    assert(command_begin(&command, 'I'));
    assert(command.action == ACTION_INSPECT);
    assert(command.target_id == UINT32_MAX);
    assert(command.choice == 'I');
    assert(command.phase == PHASE_COMPLETE);

    assert(command_begin(&command, 'i'));
    assert(command.action == ACTION_INSPECT);
    assert(command.target_id == UINT32_MAX);
    assert(command.choice == 'i');
    assert(command.phase == PHASE_COMPLETE);

    command_cancel(&command);
    assert(command.phase == PHASE_CANCELLED);

    assert(command_begin(&command, 'q'));
    assert(command.action == ACTION_QUIT);
    assert(command.phase == PHASE_COMPLETE);
    return 0;
}
