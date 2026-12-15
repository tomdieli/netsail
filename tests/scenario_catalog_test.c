#include "scenario.h"

#include <assert.h>
#include <dirent.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    DIR *directory = opendir("data/scenarios");
    struct dirent *entry;
    size_t scenario_count = 0;
    size_t ship_count = 0;
    int found_edge_coordinate = 0;
    int found_negative_rigging = 0;
    char error[128];

    assert(directory != NULL);
    while ((entry = readdir(directory)) != NULL) {
        struct NetSailScenario *scenario;
        struct BattleView *battle;
        char path[256];
        size_t i;
        int written;

        if (entry->d_name[0] == '.' ||
            strlen(entry->d_name) < 6 ||
            strcmp(entry->d_name + strlen(entry->d_name) - 5, ".json") != 0)
            continue;
        written = snprintf(path, sizeof(path), "data/scenarios/%s",
                           entry->d_name);
        assert(written > 0 && (size_t)written < sizeof(path));
        scenario = netsail_scenario_load(path, error, sizeof(error));
        if (scenario == NULL)
            fprintf(stderr, "%s: %s\n", path, error);
        assert(scenario != NULL);
        battle = netsail_scenario_battle(scenario);
        assert(battle->scenario != NULL);
        assert(battle->ship_count > 0);
        assert(battle->wind_speed >= 1 && battle->wind_speed <= 6);
        ship_count += battle->ship_count;
        for (i = 0; i < battle->ship_count; ++i) {
            const struct ShipView *ship = &battle->ships[i];

            if (ship->x == 255 || ship->y == 255)
                found_edge_coordinate = 1;
            if (ship->fire.rigging[3] == -1)
                found_negative_rigging = 1;
        }
        ++scenario_count;
        netsail_scenario_destroy(scenario);
    }
    closedir(directory);

    assert(scenario_count == 31);
    assert(ship_count > scenario_count);
    assert(found_edge_coordinate);
    assert(found_negative_rigging);
    puts("scenario catalog tests passed");
    return 0;
}
