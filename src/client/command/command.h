#ifndef COMMAND_H
#define COMMAND_H

#include <stdint.h>

enum CommandAction {
    ACTION_NONE,
    ACTION_MOVE,
    ACTION_SIGNAL,
    ACTION_GRAPPLE,
    ACTION_UNFOUL,
    ACTION_BOARD,
    ACTION_FIRE,
    ACTION_LOAD,
    ACTION_CHANGE_SAILS,
    ACTION_REPAIR,
    ACTION_INSPECT,
    ACTION_UNLOAD,
    ACTION_RECALL,
    ACTION_FIND,
    ACTION_VERSION,
    ACTION_QUIT
};

enum CommandPhase {
    PHASE_IDLE,
    PHASE_WAIT_FOR_TEXT,
    PHASE_WAIT_FOR_TARGET,
    PHASE_WAIT_FOR_ACTION,
    PHASE_WAIT_FOR_AIM,
    PHASE_WAIT_FOR_CONFIRM,
    PHASE_WAIT_FOR_SIDE,
    PHASE_WAIT_FOR_AMMO,
    PHASE_WAIT_FOR_CREW,
    PHASE_WAIT_FOR_DEFENSE_CREW,
    PHASE_WAIT_FOR_REPAIR,
    PHASE_COMPLETE,
    PHASE_CANCELLED
};

enum Side {
    SIDE_LEFT,
    SIDE_RIGHT
};

enum Ammo {
    AMMO_GRAPE,
    AMMO_CHAIN,
    AMMO_ROUND,
    AMMO_DOUBLE
};

enum RepairType {
    REPAIR_HULL,
    REPAIR_GUNS,
    REPAIR_RIGGING
};

struct Command {
    enum CommandAction action;
    enum CommandPhase phase;
    uint32_t target_id;
    enum Side side;
    enum Ammo ammo;
    enum RepairType repair;
    char choice;
    char aim;
    unsigned crew;
    unsigned defense_crew;
    char text[64];
};

void command_cancel(struct Command *command);
int command_begin(struct Command *command, char key);
int command_set_text(struct Command *command, const char *text);
int command_set_target(struct Command *command, uint32_t target_id);
int command_set_choice(struct Command *command, char choice);
int command_set_aim(struct Command *command, char aim);
int command_set_side(struct Command *command, enum Side side);
int command_set_ammo(struct Command *command, enum Ammo ammo);
int command_set_crew(struct Command *command, unsigned crew);
int command_set_defense_crew(struct Command *command, unsigned crew);
int command_set_repair(struct Command *command, enum RepairType repair);

#endif
