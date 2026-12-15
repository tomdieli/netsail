#ifndef NETSAIL_SCENARIO_H
#define NETSAIL_SCENARIO_H

#include "battle/view.h"

#include <stddef.h>

#define NETSAIL_DEFAULT_SCENARIO "data/scenarios/00-ranger-vs-drake.json"

struct NetSailScenario;

struct NetSailScenario *netsail_scenario_load(const char *path,
                                               char *error,
                                               size_t error_capacity);
void netsail_scenario_destroy(struct NetSailScenario *scenario);
struct BattleView *netsail_scenario_battle(struct NetSailScenario *scenario);

#endif
