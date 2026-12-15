#include "curses_ship_reports.h"

#include "battle_helpers.h"
#include "rules/combat/combat.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

static const char *shot_name(enum ShotType shot)
{
    switch (shot) {
    case SHOT_GRAPE: return "grape";
    case SHOT_CHAIN: return "chain";
    case SHOT_ROUND: return "round";
    case SHOT_DOUBLE: return "double";
    default: return "empty";
    }
}

static int rigging_damaged(const struct ShipView *ship)
{
    size_t i;

    for (i = 0; i < 4; ++i) {
        if (ship->fire.max_rigging[i] >= 0 &&
            ship->fire.rigging[i] < ship->fire.max_rigging[i])
            return 1;
    }
    return 0;
}

static void format_base_hit(const struct ShipView *observer,
                            const struct ShipView *target,
                            char *buffer, size_t capacity)
{
    int modifier;

    if (combat_base_hit_modifier(observer, target, &modifier))
        snprintf(buffer, capacity, "Base hit %+d", modifier);
    else
        snprintf(buffer, capacity, "Base hit n/a");
}

static void report_contact(const struct ShipView *observer,
                           const struct ShipView *target,
                           struct CursesDisplay *display, int detailed)
{
    char line[CURSES_LOG_MESSAGE_LENGTH];
    char base_hit[32];
    int range = combat_range(observer, target);

    format_base_hit(observer, target, base_hit, sizeof(base_hit));
    snprintf(line, sizeof(line),
             "%c%c %s (%s) Heading %s | Range %d %s | %s",
             target->bow_symbol, target->stern_symbol, target->name,
             target->country, battle_heading_name(target->heading), range,
             combat_relative_bearing(observer, target), base_hit);
    curses_display_log_append(display, line);
    if (detailed) {
        snprintf(line, sizeof(line), "H%u/%u C%u/%u/%u R%d/%d/%d/%d G%u/%u",
                 target->fire.hull, target->fire.max_hull,
                 target->fire.crew[0], target->fire.crew[1],
                 target->fire.crew[2], target->fire.rigging[0],
                 target->fire.rigging[1], target->fire.rigging[2],
                 target->fire.rigging[3], target->fire.guns[0],
                 target->fire.guns[1]);
        curses_display_log_append(display, line);
        snprintf(line, sizeof(line), "Ammo %s/%s | %s%s%s",
                 target->fire.loaded[0]
                     ? shot_name(target->fire.load[0]) : "empty",
                 target->fire.loaded[1]
                     ? shot_name(target->fire.load[1]) : "empty",
                 target->fire.struck ? "struck; " : "",
                 target->fire.captured ? "captured; " : "",
                 rigging_damaged(target) ? "rigging damaged" :
                     target->condition);
        curses_display_log_append(display, line);
    } else {
        snprintf(line, sizeof(line), "H%u/%u C%u/%u/%u R%s G%u/%u A%s/%s%s",
                 target->fire.hull, target->fire.max_hull,
                 target->fire.crew[0], target->fire.crew[1],
                 target->fire.crew[2],
                 rigging_damaged(target) ? "!" : "-",
                 target->fire.guns[0], target->fire.guns[1],
                 target->fire.loaded[0]
                     ? shot_name(target->fire.load[0]) : "-",
                 target->fire.loaded[1]
                     ? shot_name(target->fire.load[1]) : "-",
                 target->fire.struck ? " struck" :
                     target->fire.captured ? " captured" : "");
        curses_display_log_append(display, line);
    }
}

void curses_ship_report_inspect(const struct BattleView *battle,
                               struct CursesDisplay *display,
                               size_t observer_index, int all_ships)
{
    const struct ShipView *observer;
    size_t ordered[NETSAIL_MAX_SHIPS];
    int ranges[NETSAIL_MAX_SHIPS];
    size_t i;
    int nearest_range = -1;

    if (battle == NULL || display == NULL || battle->ships == NULL ||
        observer_index >= battle->ship_count ||
        battle->ship_count > NETSAIL_MAX_SHIPS)
        return;
    observer = &battle->ships[observer_index];
    if (all_ships) {
        size_t count = 0;

        for (i = 0; i < battle->ship_count; ++i) {
            size_t position;
            int range;

            if (curses_display_ship_is_owned(display, i))
                continue;
            range = combat_range(observer, &battle->ships[i]);
            position = count;
            while (position > 0) {
                size_t previous = ordered[position - 1];

                if (ranges[position - 1] >= 0 &&
                    (range < 0 || ranges[position - 1] <= range))
                    break;
                ordered[position] = previous;
                ranges[position] = ranges[position - 1];
                --position;
            }
            ordered[position] = i;
            ranges[position] = range;
            ++count;
        }
        if (count == 0) {
            curses_display_log_append(display,
                                      "No ships owned by other players.");
            return;
        }
        curses_display_log_append(display,
                                  "Other-player ships, nearest first:");
        for (i = 0; i < count; ++i)
            report_contact(observer, &battle->ships[ordered[i]],
                           display, 0);
        return;
    }

    for (i = 0; i < battle->ship_count; ++i) {
        int range;

        if (curses_display_ship_is_owned(display, i) ||
            battle->ships[i].fire.struck)
            continue;
        range = combat_range(observer, &battle->ships[i]);
        if (range >= 0 && (nearest_range < 0 || range < nearest_range))
            nearest_range = range;
    }
    if (nearest_range < 0) {
        curses_display_log_append(display,
                                  "No active other-player ships in range.");
        return;
    }
    for (i = 0; i < battle->ship_count; ++i) {
        int range;

        if (curses_display_ship_is_owned(display, i) ||
            battle->ships[i].fire.struck)
            continue;
        range = combat_range(observer, &battle->ships[i]);
        if (range == nearest_range)
            report_contact(observer, &battle->ships[i], display, 1);
    }
}

size_t curses_ship_report_find(const struct BattleView *battle,
                               struct CursesDisplay *display,
                               const char *filter,
                               char *status, size_t capacity)
{
    size_t matches = 0;
    size_t i;
    int wildcard;
    int observer;

    if (battle == NULL || display == NULL || battle->ships == NULL ||
        filter == NULL || strlen(filter) != 2 ||
        !isalpha((unsigned char)filter[0]) ||
        (filter[1] != '?' && !isdigit((unsigned char)filter[1]))) {
        if (status != NULL && capacity > 0)
            snprintf(status, capacity, "Invalid ship filter.");
        return 0;
    }
    wildcard = filter[1] == '?';
    observer = battle_active_ship_index(battle) < battle->ship_count
                   ? (int)battle_active_ship_index(battle) : -1;
    for (i = 0; i < battle->ship_count; ++i) {
        const struct ShipView *ship = &battle->ships[i];

        if (curses_display_ship_is_owned(display, i) ||
            tolower((unsigned char)ship->bow_symbol) !=
                tolower((unsigned char)filter[0]) ||
            (!wildcard && ship->stern_symbol != filter[1]))
            continue;
        ++matches;
    }
    if (matches == 0) {
        if (status != NULL && capacity > 0) {
            snprintf(status, capacity,
                     "No other-player ships match %c%c.",
                     filter[0], filter[1]);
            curses_display_log_append(display, status);
        } else {
            curses_display_log_append(display,
                                      "No other-player ships match filter.");
        }
        return 0;
    }
    if (wildcard) {
        char line[CURSES_LOG_MESSAGE_LENGTH];

        snprintf(line, sizeof(line), "%lu match%s for %c?.",
                 (unsigned long)matches, matches == 1 ? "" : "es",
                 filter[0]);
        if (status != NULL && capacity > 0)
            snprintf(status, capacity, "%s", line);
        curses_display_log_append(display, line);
        for (i = 0; i < battle->ship_count; ++i) {
            const struct ShipView *ship = &battle->ships[i];
            char base_hit[32];
            int range = observer >= 0
                ? combat_range(&battle->ships[observer], ship) : -1;

            if (curses_display_ship_is_owned(display, i) ||
                tolower((unsigned char)ship->bow_symbol) !=
                tolower((unsigned char)filter[0]))
                continue;
            if (observer >= 0)
                format_base_hit(&battle->ships[observer], ship,
                                base_hit, sizeof(base_hit));
            else
                snprintf(base_hit, sizeof(base_hit), "Base hit n/a");
            if (range >= 0) {
                snprintf(line, sizeof(line),
                         "%c%c %-18.18s Heading %s | %s",
                         ship->bow_symbol, ship->stern_symbol, ship->name,
                         battle_heading_name(ship->heading), base_hit);
                curses_display_log_append(display, line);
                snprintf(line, sizeof(line),
                         "Range %d %s H%u/%u C%u/%u/%u",
                         range, combat_relative_bearing(
                             &battle->ships[observer], ship), ship->fire.hull,
                         ship->fire.max_hull, ship->fire.crew[0],
                         ship->fire.crew[1], ship->fire.crew[2]);
            } else {
                snprintf(line, sizeof(line),
                         "%c%c %-18.18s Heading %s | %s",
                         ship->bow_symbol, ship->stern_symbol, ship->name,
                         battle_heading_name(ship->heading), base_hit);
                curses_display_log_append(display, line);
                snprintf(line, sizeof(line),
                         "No range H%u/%u C%u/%u/%u",
                         ship->fire.hull, ship->fire.max_hull,
                         ship->fire.crew[0], ship->fire.crew[1],
                         ship->fire.crew[2]);
            }
            curses_display_log_append(display, line);
        }
        return matches;
    }

    for (i = 0; i < battle->ship_count; ++i) {
        const struct ShipView *ship = &battle->ships[i];
        char line[CURSES_LOG_MESSAGE_LENGTH];

        if (curses_display_ship_is_owned(display, i) ||
            tolower((unsigned char)ship->bow_symbol) !=
                tolower((unsigned char)filter[0]) ||
            ship->stern_symbol != filter[1])
            continue;
        if (status != NULL && capacity > 0)
            snprintf(status, capacity, "Found %c%c %s.",
                     ship->bow_symbol, ship->stern_symbol, ship->name);
        snprintf(line, sizeof(line), "%c%c %s (%s) - %s",
                 ship->bow_symbol, ship->stern_symbol, ship->name,
                 ship->country, ship->condition);
        curses_display_log_append(display, line);
        {
            int range = observer >= 0
                ? combat_range(&battle->ships[observer], ship) : -1;
            char base_hit[32];

            if (observer >= 0)
                format_base_hit(&battle->ships[observer], ship,
                                base_hit, sizeof(base_hit));
            else
                snprintf(base_hit, sizeof(base_hit), "Base hit n/a");
            if (observer >= 0) {
                snprintf(line, sizeof(line),
                         "Range %d %s | Heading %s | %s | @%u,%u "
                         "| Cl%u Sp%u/%u T%u D%u RG%u",
                         range,
                         combat_relative_bearing(&battle->ships[observer],
                                                ship),
                         battle_heading_name(ship->heading), base_hit,
                         ship->x, ship->y,
                         ship->movement.ship_class,
                         ship->movement.battle_speed,
                         ship->movement.full_speed,
                         ship->movement.turning_ability, ship->movement.drift,
                         ship->movement.rigging_gone);
            } else {
                snprintf(line, sizeof(line),
                         "Heading %s | %s | @%u,%u | Cl%u "
                         "Sp%u/%u T%u D%u RG%u",
                         battle_heading_name(ship->heading), base_hit,
                         ship->x, ship->y,
                         ship->movement.ship_class,
                         ship->movement.battle_speed,
                         ship->movement.full_speed,
                         ship->movement.turning_ability, ship->movement.drift,
                         ship->movement.rigging_gone);
            }
        }
        curses_display_log_append(display, line);
        snprintf(line, sizeof(line), "H%u/%u C%u/%u/%u R%d/%d/%d/%d "
                 "G%u/%u C%u/%u L%s/%s%s",
                 ship->fire.hull, ship->fire.max_hull,
                 ship->fire.crew[0], ship->fire.crew[1], ship->fire.crew[2],
                 ship->fire.rigging[0], ship->fire.rigging[1],
                 ship->fire.rigging[2], ship->fire.rigging[3],
                 ship->fire.guns[0], ship->fire.guns[1],
                 ship->fire.carronades[0], ship->fire.carronades[1],
                 ship->fire.loaded[0]
                     ? shot_name(ship->fire.load[0]) : "empty",
                 ship->fire.loaded[1]
                     ? shot_name(ship->fire.load[1]) : "empty",
                 ship->fire.struck ? " struck" :
                     ship->fire.captured ? " captured" : "");
        curses_display_log_append(display, line);
        break;
    }
    return matches;
}
