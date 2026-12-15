#ifndef CURSES_ACTIONS_H
#define CURSES_ACTIONS_H

#include "battle/view.h"
#include "command.h"
#include "curses_display.h"
#include "local_battle_preview.h"

#include <stddef.h>

void curses_action_fire(struct LocalBattlePreview *preview,
                        struct CursesDisplay *display,
                        char *status, size_t capacity);
void curses_action_load(struct LocalBattlePreview *preview,
                        struct CursesDisplay *display,
                        enum Side side, enum Ammo ammo,
                        char *status, size_t capacity);
void curses_action_describe(const struct BattleView *battle,
                            const struct Command *command,
                            char *status, size_t capacity);
int curses_action_handle_view_key(int key, char *status, size_t capacity);

#endif
