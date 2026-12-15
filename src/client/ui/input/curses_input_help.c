#include "curses_input.h"

#include "curses_input_internal.h"

#include <ncurses.h>

void curses_input_show_help(void)
{
    static const char *const lines[] = {
        "NetSail - legacy Sail key bindings",
        "Local preview is not server-authoritative; changes stay on this client.",
        "Local preview: ] advances Unfouling, Movement, Fouling,",
        "Grappling, Combat, Melee, then Wind change.",
        "m move   f fire   l load   L unload   b board   B recall",
        "c sails  r repair g grapple u unfoul   s signal",
        "i nearest others  I list others  F find others  v version",
        "Ship reports include range, relative bearing, heading, and base hit.",
        "C center  U/D/N/H/J move view  S follow toggle  Ctrl-L redraw",
        "Movement: l/r turn, 1-7 forward, b back, d/0 alone; Enter submits.",
        "Fire: h hull, r rigging, y fire, n hold.",
        "Fire reports flag rakes and show the hit modifier.",
        "Damage: H hull, G guns, C crew sections, R rigging.",
        "Load: l/r broadside, then r/d/c/g for ammunition.",
        "Board: melee phase only; target must be fouled or grappled.",
        "Board: choose target, then 0-3 boarding and defense sections.",
        "Repair: h hull, g guns, r rigging. Esc cancels a prompt.",
        "Up/Down browse full-detail cards for your ships.",
        "Page Up/Down scrolls the message log.",
        "Press any key to return."
    };
    size_t i;
    int rows;
    int columns;

    getmaxyx(stdscr, rows, columns);
    erase();
    for (i = 0; i < sizeof(lines) / sizeof(lines[0]) && (int)i < rows - 1; ++i)
        mvaddnstr((int)i, 2, lines[i], columns - 4);
    refresh();
    (void)getch();
}

int curses_input_fire_aim(const struct BattleView *battle,
                          const struct FireOpportunity *opportunity,
                          enum FireAim *aim)
{
    char choice;

    if (battle == NULL || opportunity == NULL || aim == NULL)
        return 0;
    if (opportunity->choose_aim) {
        if (!curses_input_prompt_choice(
                battle, "Aim for hull/rigging, or hold? "
                "(h/r/n; Esc cancels): ", "hrn", &choice))
            return 0;
        if (choice == 'h')
            *aim = FIRE_HULL;
        else if (choice == 'r')
            *aim = FIRE_RIGGING;
        else
            *aim = FIRE_HOLD;
        return 1;
    }

    if (!curses_input_prompt_choice(
            battle, "Fire this broadside? (y/n; Esc cancels): ",
            "yn", &choice))
        return 0;
    *aim = choice == 'y' ? FIRE_RIGGING : FIRE_HOLD;
    return 1;
}
