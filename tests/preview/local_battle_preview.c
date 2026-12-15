#include "local_battle_preview.h"

#include "battle_helpers.h"
#include "battle/contacts.h"
#include "rules/combat/combat.h"
#include "movement.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct PreviewContact {
    unsigned char fouled;
    unsigned char grappled;
    unsigned char boarders;
};

struct LocalBattlePreview {
    struct BattleView battle;
    struct ShipView *ships;
    struct PreviewContact *contacts;
    enum LocalBattlePreviewPhase phase;
    unsigned char defensive_boarders;
    int movement_submitted;
};

static size_t active_ship_index(const struct LocalBattlePreview *preview)
{
    return battle_active_ship_index(&preview->battle);
}

static struct PreviewContact *contact_at(struct LocalBattlePreview *preview,
                                         size_t from, size_t to)
{
    return &preview->contacts[from * preview->battle.ship_count + to];
}

static const struct PreviewContact *read_contact_at(
    const struct LocalBattlePreview *preview, size_t from, size_t to)
{
    return &preview->contacts[from * preview->battle.ship_count + to];
}

static void set_error(char *error, size_t capacity, const char *message)
{
    if (error != NULL && capacity > 0)
        snprintf(error, capacity, "%s", message);
}

static unsigned preview_roll(struct LocalBattlePreview *preview)
{
    preview->battle.random_state =
        preview->battle.random_state * 1664525U + 1013904223U;
    return (preview->battle.random_state >> 16) % 6U + 1U;
}

static int same_country(const struct ShipView *a, const struct ShipView *b)
{
    return strcmp(a->country, b->country) == 0;
}

static int valid_battle(const struct BattleView *battle)
{
    size_t i;

    if (battle == NULL || battle->active_country == NULL ||
        battle->ships == NULL || battle->ship_count == 0 ||
        battle->ship_count > (size_t)-1 / battle->ship_count ||
        battle->ship_count * battle->ship_count >
            (size_t)-1 / sizeof(struct PreviewContact) ||
        (battle->message_count > 0 && battle->messages == NULL))
        return 0;
    for (i = 0; i < battle->ship_count; ++i) {
        if (battle->ships[i].country == NULL ||
            battle->ships[i].name == NULL ||
            battle->ships[i].condition == NULL)
            return 0;
    }
    return battle->ship_count <= (size_t)-1 / sizeof(struct ShipView);
}

struct LocalBattlePreview *local_battle_preview_create(
    const struct BattleView *initial, char *error, size_t error_capacity)
{
    struct LocalBattlePreview *preview;
    size_t contact_count;
    size_t i;

    if (!valid_battle(initial)) {
        set_error(error, error_capacity, "invalid initial battle state");
        return NULL;
    }
    preview = calloc(1, sizeof(*preview));
    if (preview == NULL) {
        set_error(error, error_capacity, "unable to allocate battle preview");
        return NULL;
    }
    preview->ships = malloc(initial->ship_count * sizeof(*preview->ships));
    if (preview->ships == NULL) {
        free(preview);
        set_error(error, error_capacity, "unable to allocate ship state");
        return NULL;
    }
    contact_count = initial->ship_count * initial->ship_count;
    preview->contacts = calloc(contact_count, sizeof(*preview->contacts));
    if (preview->contacts == NULL) {
        free(preview->ships);
        free(preview);
        set_error(error, error_capacity, "unable to allocate contact state");
        return NULL;
    }
    memcpy(preview->ships, initial->ships,
           initial->ship_count * sizeof(*preview->ships));
    preview->battle = *initial;
    preview->battle.ships = preview->ships;
    preview->phase = PREVIEW_PHASE_UNFOULING;
    for (i = 0; i < preview->battle.ship_count; ++i)
        combat_update_status(&preview->ships[i]);
    if (error != NULL && error_capacity > 0)
        error[0] = '\0';
    return preview;
}

void local_battle_preview_destroy(struct LocalBattlePreview *preview)
{
    if (preview == NULL)
        return;
    free(preview->contacts);
    free(preview->ships);
    free(preview);
}

const struct BattleView *local_battle_preview_view(
    const struct LocalBattlePreview *preview)
{
    return preview == NULL ? NULL : &preview->battle;
}

enum LocalBattlePreviewPhase local_battle_preview_phase(
    const struct LocalBattlePreview *preview)
{
    return preview == NULL ? PREVIEW_PHASE_UNFOULING : preview->phase;
}

const char *local_battle_preview_phase_name(
    enum LocalBattlePreviewPhase phase)
{
    static const char *const names[] = {
        "Unfouling", "Movement", "Fouling", "Grappling",
        "Combat", "Melee", "Wind change"
    };

    if ((unsigned)phase >= sizeof(names) / sizeof(names[0]))
        return "Unknown";
    return names[phase];
}

static int has_contact_between(const struct LocalBattlePreview *preview,
                               size_t from, size_t to)
{
    const struct PreviewContact *contact = read_contact_at(preview, from, to);

    return contact->fouled || contact->grappled;
}

int local_battle_preview_has_contact(const struct LocalBattlePreview *preview,
                                     size_t target)
{
    size_t active;

    if (preview == NULL || target >= preview->battle.ship_count)
        return 0;
    active = active_ship_index(preview);
    return active < preview->battle.ship_count && active != target &&
           has_contact_between(preview, active, target);
}

int local_battle_preview_can_board(const struct LocalBattlePreview *preview,
                                   size_t target)
{
    size_t active;
    int range;

    if (preview == NULL ||
        preview->phase != PREVIEW_PHASE_MELEE ||
        target >= preview->battle.ship_count)
        return 0;
    active = active_ship_index(preview);
    if (active >= preview->battle.ship_count || active == target ||
        same_country(&preview->ships[active], &preview->ships[target]) ||
        !has_contact_between(preview, active, target))
        return 0;
    range = combat_range(&preview->ships[active], &preview->ships[target]);
    return range >= 0 && range <= 1;
}

static void resolve_fouling(struct LocalBattlePreview *preview,
                            char *message, size_t capacity)
{
    size_t active = active_ship_index(preview);
    size_t collisions = 0;
    size_t fouled = 0;
    size_t first_collision = preview->battle.ship_count;
    size_t i;

    if (active >= preview->battle.ship_count) {
        snprintf(message, capacity, "No active ship to resolve collisions.");
        return;
    }
    for (i = 0; i < preview->battle.ship_count; ++i) {
        if (i == active ||
            combat_range(&preview->ships[active], &preview->ships[i]) != 0)
            continue;
        ++collisions;
        if (first_collision == preview->battle.ship_count)
            first_collision = i;
        if (read_contact_at(preview, active, i)->fouled)
            continue;
        if (preview_roll(preview) < 4) {
            contact_at(preview, active, i)->fouled = 1;
            contact_at(preview, i, active)->fouled = 1;
            (void)battle_foul_ships(preview->ships,
                                    preview->battle.ship_count, active, i);
            if (fouled == 0)
                snprintf(message, capacity,
                         "Collision with %s; ships fouled.",
                         preview->ships[i].name);
            ++fouled;
        }
    }
    if (fouled > 1)
        snprintf(message, capacity,
                 "Movement resolved; %lu collisions caused fouling.",
                 (unsigned long)fouled);
    else if (collisions > 0 && fouled == 0) {
        if (read_contact_at(preview, active, first_collision)->fouled)
            snprintf(message, capacity,
                     "Collision with %s; ships remain fouled.",
                     preview->ships[first_collision].name);
        else
            snprintf(message, capacity,
                     "Collision with %s; fouling did not occur.",
                     preview->ships[first_collision].name);
    }
    else if (collisions == 0)
        snprintf(message, capacity, "Movement resolved; no collision.");
}

int local_battle_preview_advance_phase(struct LocalBattlePreview *preview,
                                      char *message, size_t capacity)
{
    if (preview == NULL || message == NULL || capacity == 0) {
        set_error(message, capacity, "battle preview is unavailable");
        return 0;
    }
    switch (preview->phase) {
    case PREVIEW_PHASE_UNFOULING:
        preview->phase = PREVIEW_PHASE_MOVEMENT;
        break;
    case PREVIEW_PHASE_MOVEMENT:
        preview->phase = PREVIEW_PHASE_FOULING;
        resolve_fouling(preview, message, capacity);
        return 1;
    case PREVIEW_PHASE_FOULING:
        preview->phase = PREVIEW_PHASE_GRAPPLING;
        break;
    case PREVIEW_PHASE_GRAPPLING:
        preview->phase = PREVIEW_PHASE_COMBAT;
        break;
    case PREVIEW_PHASE_COMBAT:
        preview->phase = PREVIEW_PHASE_MELEE;
        break;
    case PREVIEW_PHASE_MELEE:
        preview->phase = PREVIEW_PHASE_WIND_CHANGE;
        break;
    case PREVIEW_PHASE_WIND_CHANGE:
        if (preview->battle.turn == (unsigned)-1) {
            set_error(message, capacity, "preview turn counter is exhausted");
            return 0;
        }
        ++preview->battle.turn;
        preview->movement_submitted = 0;
        preview->phase = PREVIEW_PHASE_UNFOULING;
        break;
    default:
        set_error(message, capacity, "invalid preview phase");
        return 0;
    }
    snprintf(message, capacity, "Phase: %s.",
             local_battle_preview_phase_name(preview->phase));
    return 1;
}

int local_battle_preview_move(struct LocalBattlePreview *preview,
                              const char *notation, char *error,
                              size_t error_capacity)
{
    size_t ship;

    if (preview == NULL) {
        set_error(error, error_capacity, "battle preview is unavailable");
        return 0;
    }
    if (preview->phase != PREVIEW_PHASE_MOVEMENT) {
        set_error(error, error_capacity, "movement is not in this phase");
        return 0;
    }
    if (preview->movement_submitted) {
        set_error(error, error_capacity, "movement was already submitted");
        return 0;
    }
    ship = battle_active_ship_index(&preview->battle);
    if (ship == preview->battle.ship_count) {
        set_error(error, error_capacity,
                  "no ship is assigned to the active country");
        return 0;
    }
    if (!movement_apply(&preview->ships[ship], preview->battle.wind_from,
                        preview->battle.wind_speed, notation,
                        error, error_capacity))
        return 0;
    preview->movement_submitted = 1;
    return 1;
}

int local_battle_preview_grapple(struct LocalBattlePreview *preview,
                                 size_t target, int grapple,
                                 char *message, size_t capacity)
{
    size_t active;
    struct PreviewContact *contact;
    int succeeded;

    if (preview == NULL || message == NULL || capacity == 0) {
        set_error(message, capacity, "battle preview is unavailable");
        return 0;
    }
    if (preview->phase != PREVIEW_PHASE_GRAPPLING) {
        set_error(message, capacity, "grappling is not in this phase");
        return 0;
    }
    active = active_ship_index(preview);
    if (active >= preview->battle.ship_count || target >= preview->battle.ship_count ||
        active == target) {
        set_error(message, capacity, "invalid grappling target");
        return 0;
    }
    contact = contact_at(preview, active, target);
    if (grapple) {
        int range = combat_range(&preview->ships[active],
                                 &preview->ships[target]);

        if ((range < 0 || range > 1) && !contact->grappled) {
            set_error(message, capacity,
                      "target is not within grappling range");
            return 0;
        }
        if (contact->grappled) {
            set_error(message, capacity, "ships are already grappled");
            return 0;
        }
        succeeded = same_country(&preview->ships[active],
                                 &preview->ships[target]) ||
                    preview_roll(preview) < 3;
        if (succeeded) {
            contact->grappled = 1;
            contact_at(preview, target, active)->grappled = 1;
            (void)battle_grapple_ships(preview->ships,
                                       preview->battle.ship_count,
                                       active, target);
            snprintf(message, capacity, "Grappled with %s.",
                     preview->ships[target].name);
        } else {
            snprintf(message, capacity, "Grapple attempt against %s failed.",
                     preview->ships[target].name);
        }
        return 1;
    }
    if (!contact->grappled) {
        set_error(message, capacity, "ships are not grappled");
        return 0;
    }
    succeeded = same_country(&preview->ships[active],
                             &preview->ships[target]) ||
                preview_roll(preview) < 3;
    if (succeeded) {
        contact->grappled = 0;
        contact_at(preview, target, active)->grappled = 0;
        (void)battle_ungrapple_ships(preview->ships,
                                     preview->battle.ship_count,
                                     active, target);
        snprintf(message, capacity, "Ungrappled from %s.",
                 preview->ships[target].name);
    } else {
        snprintf(message, capacity, "Attempt to ungrapple %s failed.",
                 preview->ships[target].name);
    }
    return 1;
}

int local_battle_preview_unfoul(struct LocalBattlePreview *preview,
                                size_t target, char *message,
                                size_t capacity)
{
    size_t active;
    struct PreviewContact *contact;

    if (preview == NULL || message == NULL || capacity == 0) {
        set_error(message, capacity, "battle preview is unavailable");
        return 0;
    }
    if (preview->phase != PREVIEW_PHASE_UNFOULING) {
        set_error(message, capacity, "unfouling is not in this phase");
        return 0;
    }
    active = active_ship_index(preview);
    if (active >= preview->battle.ship_count || target >= preview->battle.ship_count ||
        active == target) {
        set_error(message, capacity, "invalid unfouling target");
        return 0;
    }
    contact = contact_at(preview, active, target);
    if (!contact->fouled) {
        set_error(message, capacity, "ships are not fouled");
        return 0;
    }
    if (preview_roll(preview) <= 2) {
        contact->fouled = 0;
        contact_at(preview, target, active)->fouled = 0;
        (void)battle_unfoul_ships(preview->ships,
                                  preview->battle.ship_count,
                                  active, target);
        snprintf(message, capacity, "Unfouled from %s.",
                 preview->ships[target].name);
    } else {
        snprintf(message, capacity, "Attempt to unfoul from %s failed.",
                 preview->ships[target].name);
    }
    return 1;
}

int local_battle_preview_board(struct LocalBattlePreview *preview,
                               size_t target, unsigned crew,
                               unsigned defense_crew, char *message,
                               size_t capacity)
{
    size_t active;
    struct PreviewContact *contact;

    if (preview == NULL || message == NULL || capacity == 0) {
        set_error(message, capacity, "battle preview is unavailable");
        return 0;
    }
    if (!local_battle_preview_can_board(preview, target)) {
        set_error(message, capacity,
                  "target must be within range 1 and fouled or grappled");
        return 0;
    }
    if (crew > 3 || defense_crew > 3) {
        set_error(message, capacity, "boarding crew must be between 0 and 3");
        return 0;
    }
    active = active_ship_index(preview);
    if (preview->ships[active].fire.crew[2] == 0 &&
        (crew > 0 || defense_crew > 0)) {
        set_error(message, capacity, "no crew available to board or defend");
        return 0;
    }
    if (crew > 0 && same_country(&preview->ships[active],
                                 &preview->ships[target])) {
        set_error(message, capacity, "cannot board a friendly ship");
        return 0;
    }
    contact = contact_at(preview, active, target);
    if ((unsigned)contact->boarders + crew > 3 ||
        (unsigned)preview->defensive_boarders + defense_crew > 3) {
        set_error(message, capacity,
                  "preview boarding parties cannot exceed 3 sections");
        return 0;
    }
    contact->boarders = (unsigned char)(contact->boarders + crew);
    preview->defensive_boarders =
        (unsigned char)(preview->defensive_boarders + defense_crew);
    snprintf(message, capacity,
             "Boarding %s: %u sections sent; %u sections defending.",
             preview->ships[target].name, crew, defense_crew);
    return 1;
}

int local_battle_preview_recall(struct LocalBattlePreview *preview,
                                char *message, size_t capacity)
{
    size_t active;
    size_t i;
    unsigned recalled = 0;
    int has_contact = 0;

    if (preview == NULL || message == NULL || capacity == 0) {
        set_error(message, capacity, "battle preview is unavailable");
        return 0;
    }
    if (preview->phase != PREVIEW_PHASE_MELEE) {
        set_error(message, capacity, "recall is not in this phase");
        return 0;
    }
    active = active_ship_index(preview);
    if (active >= preview->battle.ship_count) {
        set_error(message, capacity,
                  "no ship is assigned to the active country");
        return 0;
    }
    for (i = 0; i < preview->battle.ship_count; ++i) {
        const struct PreviewContact *contact =
            read_contact_at(preview, active, i);

        if (i != active && (contact->fouled || contact->grappled))
            has_contact = 1;
    }
    if (!has_contact) {
        set_error(message, capacity,
                  "recall requires a fouled or grappled contact");
        return 0;
    }
    for (i = 0; i < preview->battle.ship_count; ++i) {
        struct PreviewContact *contact = contact_at(preview, active, i);

        recalled += contact->boarders;
        contact->boarders = 0;
    }
    recalled += preview->defensive_boarders;
    preview->defensive_boarders = 0;
    if (recalled == 0) {
        set_error(message, capacity, "no boarding parties to recall");
        return 0;
    }
    snprintf(message, capacity, "Recalled %u boarding sections.", recalled);
    return 1;
}

int local_battle_preview_fire_opportunity(
    const struct LocalBattlePreview *preview, unsigned side,
    struct FireOpportunity *opportunity, char *reason,
    size_t reason_capacity)
{
    size_t shooter;

    if (preview == NULL) {
        set_error(reason, reason_capacity, "battle preview is unavailable");
        return 0;
    }
    if (preview->phase != PREVIEW_PHASE_COMBAT) {
        set_error(reason, reason_capacity, "firing is not in this phase");
        return 0;
    }
    shooter = battle_active_ship_index(&preview->battle);
    if (shooter == preview->battle.ship_count) {
        set_error(reason, reason_capacity,
                  "no ship is assigned to the active country");
        return 0;
    }
    return combat_find_opportunity(&preview->battle, shooter, side,
                                   opportunity, reason, reason_capacity);
}

int local_battle_preview_fire(struct LocalBattlePreview *preview,
                              const struct FireOpportunity *opportunity,
                              enum FireAim aim, char *message, size_t capacity)
{
    size_t shooter;

    if (preview == NULL)
        return 0;
    if (preview->phase != PREVIEW_PHASE_COMBAT) {
        set_error(message, capacity, "firing is not in this phase");
        return 0;
    }
    shooter = battle_active_ship_index(&preview->battle);
    if (shooter == preview->battle.ship_count ||
        !combat_apply_fire(&preview->battle, shooter, opportunity, aim,
                           message, capacity))
        return 0;
    if (opportunity->target < preview->battle.ship_count)
        combat_update_status(&preview->ships[opportunity->target]);
    return 1;
}

int local_battle_preview_load(struct LocalBattlePreview *preview,
                              unsigned side, enum ShotType shot,
                              char *message, size_t capacity)
{
    size_t ship_index;
    struct ShipView *ship;
    const char *shot_name;

    if (preview == NULL || message == NULL || capacity == 0) {
        set_error(message, capacity, "battle preview is unavailable");
        return 0;
    }
    if (preview->phase != PREVIEW_PHASE_COMBAT) {
        set_error(message, capacity, "loading is not in this phase");
        return 0;
    }
    if (side > 1 || shot < SHOT_GRAPE || shot > SHOT_DOUBLE) {
        set_error(message, capacity, "invalid broadside or ammunition");
        return 0;
    }
    ship_index = battle_active_ship_index(&preview->battle);
    if (ship_index == preview->battle.ship_count) {
        set_error(message, capacity,
                  "no ship is assigned to the active country");
        return 0;
    }
    ship = &preview->ships[ship_index];
    if (ship->fire.struck) {
        set_error(message, capacity, "struck ship cannot load");
        return 0;
    }
    if (ship->fire.crew[2] == 0) {
        set_error(message, capacity, "out of crew");
        return 0;
    }
    if (ship->fire.guns[side] == 0 && ship->fire.carronades[side] == 0) {
        set_error(message, capacity, "broadside has no guns or carronades");
        return 0;
    }
    if (ship->fire.loaded[side]) {
        set_error(message, capacity, "broadside is already loaded");
        return 0;
    }

    ship->fire.load[side] = shot;
    ship->fire.loaded[side] = 1;
    ship->fire.initial_load[side] = 0;
    switch (shot) {
    case SHOT_GRAPE: shot_name = "grape"; break;
    case SHOT_CHAIN: shot_name = "chain"; break;
    case SHOT_ROUND: shot_name = "round"; break;
    case SHOT_DOUBLE: shot_name = "double"; break;
    default: shot_name = "unknown"; break;
    }
    snprintf(message, capacity, "%s broadside loaded with %s shot.",
             side == 0 ? "Port" : "Starboard", shot_name);
    return 1;
}
