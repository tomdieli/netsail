#ifndef CURSES_INPUT_H
#define CURSES_INPUT_H

#include "battle/view.h"
#include "command.h"
#include "rules/combat/combat.h"

int curses_input_collect(const struct BattleView *battle,
                         struct Command *command);
void curses_input_show_help(void);
int curses_input_fire_aim(const struct BattleView *battle,
                          const struct FireOpportunity *opportunity,
                          enum FireAim *aim);

#endif
