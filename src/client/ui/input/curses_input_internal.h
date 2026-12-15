#ifndef CURSES_INPUT_INTERNAL_H
#define CURSES_INPUT_INTERNAL_H

#include "curses_input.h"

int curses_input_prompt_line(const struct BattleView *battle,
                             const char *prompt, char *buffer,
                             size_t capacity);
void curses_input_show_error(void);
int curses_input_prompt_choice(const struct BattleView *battle,
                               const char *prompt, const char *choices,
                               char *choice);
int curses_input_prompt_count(const struct BattleView *battle,
                             const char *prompt, unsigned *count);
int curses_input_collect_text(const struct BattleView *battle,
                              struct Command *command);
int curses_input_collect_target(const struct BattleView *battle,
                                struct Command *command);

#endif
