#include "curses_view.h"
#include "netsail/messages.h"
#include "scenario.h"

#include <dirent.h>
#include <ncurses.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    SCENARIO_OPTION_MAX = 256,
    SCENARIO_PATH_LENGTH = 512,
    SCENARIO_NAME_LENGTH = 128
};

struct ScenarioOption {
    char filename[SCENARIO_PATH_LENGTH];
    char name[SCENARIO_NAME_LENGTH];
};

static int option_compare(const void *left, const void *right)
{
    const struct ScenarioOption *a = left;
    const struct ScenarioOption *b = right;

    return strcmp(a->filename, b->filename);
}

static int has_json_suffix(const char *filename)
{
    size_t length = strlen(filename);

    return length > 5 && strcmp(filename + length - 5, ".json") == 0;
}

static int load_scenario_options(const char *directory,
                                 struct ScenarioOption *options,
                                 size_t *option_count)
{
    DIR *handle = opendir(directory);
    struct dirent *entry;
    char error[NETSAIL_MESSAGE_ERROR_LENGTH];
    size_t count = 0;

    if (handle == NULL) {
        perror(directory);
        return 0;
    }
    while ((entry = readdir(handle)) != NULL) {
        struct NetSailScenario *scenario;
        struct BattleView *battle;
        int written;

        if (!has_json_suffix(entry->d_name))
            continue;
        if (count == SCENARIO_OPTION_MAX) {
            fprintf(stderr, "too many scenario files in %s\n", directory);
            closedir(handle);
            return 0;
        }
        written = snprintf(options[count].filename,
                           sizeof(options[count].filename), "%s/%s",
                           directory, entry->d_name);
        if (written < 0 ||
            (size_t)written >= sizeof(options[count].filename)) {
            fprintf(stderr, "scenario path is too long: %s\n", entry->d_name);
            closedir(handle);
            return 0;
        }
        scenario = netsail_scenario_load(options[count].filename,
                                         error, sizeof(error));
        if (scenario == NULL) {
            fprintf(stderr, "%s: %s\n", options[count].filename, error);
            closedir(handle);
            return 0;
        }
        battle = netsail_scenario_battle(scenario);
        written = snprintf(options[count].name,
                           sizeof(options[count].name), "%s",
                           battle->scenario);
        netsail_scenario_destroy(scenario);
        if (written < 0 || (size_t)written >= sizeof(options[count].name)) {
            fprintf(stderr, "scenario name is too long: %s\n",
                    options[count].filename);
            closedir(handle);
            return 0;
        }
        ++count;
    }
    closedir(handle);
    if (count == 0) {
        fprintf(stderr, "no JSON scenarios found in %s\n", directory);
        return 0;
    }
    qsort(options, count, sizeof(*options), option_compare);
    *option_count = count;
    return 1;
}

static int choose_scenario(const struct ScenarioOption *options,
                           size_t option_count, size_t *selected)
{
    size_t current = 0;
    int key;

    if (initscr() == NULL) {
        fprintf(stderr, "could not initialize curses\n");
        return -1;
    }
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    (void)curs_set(0);

    for (;;) {
        int rows;
        int columns;
        int visible;
        size_t first;
        size_t i;

        getmaxyx(stdscr, rows, columns);
        visible = rows - 5;
        if (visible < 1)
            visible = 1;
        first = current >= (size_t)visible
            ? current - (size_t)visible + 1 : 0;

        erase();
        if (rows > 0 && columns > 0)
            mvaddnstr(0, 2, "Select a Sail scenario", columns - 4);
        if (rows > 1 && columns > 0)
            mvaddnstr(1, 2, "Up/Down: choose   Enter: preview   q: quit",
                      columns - 4);
        for (i = first; i < option_count && i < first + (size_t)visible; ++i) {
            int row = 3 + (int)(i - first);

            if (i == current)
                attron(A_REVERSE | A_BOLD);
            mvaddnstr(row, 2, options[i].name, columns - 4);
            if (i == current)
                attroff(A_REVERSE | A_BOLD);
        }
        if (rows > 0 && columns > 0) {
            char footer[96];
            int length = snprintf(footer, sizeof(footer),
                                  "%lu of %lu",
                                  (unsigned long)(current + 1),
                                  (unsigned long)option_count);

            if (length > 0 && rows > 1)
                mvaddnstr(rows - 1, 2, footer, columns - 4);
        }
        refresh();

        key = getch();
        if (key == 'q' || key == 'Q' || key == 27) {
            endwin();
            return 0;
        }
        if (key == KEY_UP || key == 'k') {
            if (current > 0)
                --current;
        } else if (key == KEY_DOWN || key == 'j') {
            if (current + 1 < option_count)
                ++current;
        } else if (key == KEY_NPAGE) {
            size_t step = (size_t)visible;

            current = current + step < option_count
                ? current + step : option_count - 1;
        } else if (key == KEY_PPAGE) {
            size_t step = (size_t)visible;

            current = current > step ? current - step : 0;
        } else if (key == '\n' || key == '\r' || key == KEY_ENTER) {
            *selected = current;
            endwin();
            return 1;
        }
    }
}

int main(int argc, char **argv)
{
    const char *directory = argc == 2 ? argv[1] : "data/scenarios";
    struct ScenarioOption options[SCENARIO_OPTION_MAX];
    struct NetSailScenario *scenario;
    struct BattleView *battle;
    char error[NETSAIL_MESSAGE_ERROR_LENGTH];
    size_t option_count;
    size_t selected;
    int selection_result;
    int result;

    if (argc > 2) {
        fprintf(stderr, "usage: %s [scenario-directory]\n", argv[0]);
        return EXIT_FAILURE;
    }
    if (!load_scenario_options(directory, options, &option_count))
        return EXIT_FAILURE;
    selection_result = choose_scenario(options, option_count, &selected);
    if (selection_result <= 0)
        return selection_result == 0 ? EXIT_SUCCESS : EXIT_FAILURE;

    scenario = netsail_scenario_load(options[selected].filename,
                                     error, sizeof(error));
    if (scenario == NULL) {
        fprintf(stderr, "%s: %s\n", options[selected].filename, error);
        return EXIT_FAILURE;
    }
    battle = netsail_scenario_battle(scenario);
    result = run_curses_view(battle);
    netsail_scenario_destroy(scenario);
    return result;
}
