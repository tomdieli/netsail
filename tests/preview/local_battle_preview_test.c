#include "local_battle_preview.h"
#include "mock_battle.h"
#include "battle/contacts.h"

#include <assert.h>
#include <string.h>

static void advance_to_phase(struct LocalBattlePreview *preview,
                             enum LocalBattlePreviewPhase phase)
{
    char message[128];
    unsigned advances = 0;

    while (local_battle_preview_phase(preview) != phase) {
        assert(advances++ < 7);
        assert(local_battle_preview_advance_phase(
            preview, message, sizeof(message)));
    }
}

static void test_collision_fouling_and_unfouling(void)
{
    struct BattleView initial_battle = *mock_battle();
    struct ShipView ships[3];
    struct LocalBattlePreview *preview;
    const struct BattleView *state;
    char message[128];
    char error[128];

    memcpy(ships, initial_battle.ships, sizeof(ships));
    initial_battle.ships = ships;
    initial_battle.random_state = 38;
    ships[0].x = 48;
    ships[0].y = 50;
    ships[0].heading = HEADING_SW;
    ships[1].x = 47;
    ships[1].y = 51;
    ships[1].heading = HEADING_W;

    preview = local_battle_preview_create(&initial_battle, error,
                                          sizeof(error));
    assert(preview != NULL);
    state = local_battle_preview_view(preview);
    assert(local_battle_preview_phase(preview) == PREVIEW_PHASE_UNFOULING);
    assert(!local_battle_preview_move(preview, "1", error, sizeof(error)));
    assert(strcmp(error, "movement is not in this phase") == 0);

    advance_to_phase(preview, PREVIEW_PHASE_MOVEMENT);
    assert(local_battle_preview_move(preview, "1", error, sizeof(error)));
    assert(state->ships[0].x == 47 && state->ships[0].y == 51);
    assert(!local_battle_preview_has_contact(preview, 1));
    assert(local_battle_preview_advance_phase(
        preview, message, sizeof(message)));
    assert(local_battle_preview_phase(preview) == PREVIEW_PHASE_FOULING);
    assert(strstr(message, "fouled") != NULL);
    assert(local_battle_preview_has_contact(preview, 1));
    assert(!local_battle_preview_can_board(preview, 1));

    advance_to_phase(preview, PREVIEW_PHASE_UNFOULING);
    assert(state->turn == initial_battle.turn + 1);
    assert(local_battle_preview_unfoul(preview, 1, message, sizeof(message)));
    assert(strstr(message, "Unfouled") != NULL);
    assert(!local_battle_preview_has_contact(preview, 1));
    local_battle_preview_destroy(preview);
}

static void test_grappling_and_boarding(void)
{
    struct BattleView initial_battle = *mock_battle();
    struct ShipView ships[3];
    struct LocalBattlePreview *preview;
    struct LocalBattlePreview *unlinked_preview;
    struct LocalBattlePreview *ungrapple_preview;
    char message[128];
    char error[128];

    memcpy(ships, initial_battle.ships, sizeof(ships));
    initial_battle.ships = ships;
    initial_battle.random_state = 11;
    ships[1].x = 48;
    ships[1].y = 51;
    ships[2].x = 70;
    ships[2].y = 70;

    unlinked_preview = local_battle_preview_create(
        &initial_battle, error, sizeof(error));
    assert(unlinked_preview != NULL);
    advance_to_phase(unlinked_preview, PREVIEW_PHASE_MELEE);
    assert(!local_battle_preview_can_board(unlinked_preview, 1));
    assert(!local_battle_preview_board(unlinked_preview, 1, 1, 0,
                                       error, sizeof(error)));
    local_battle_preview_destroy(unlinked_preview);

    ungrapple_preview = local_battle_preview_create(
        &initial_battle, error, sizeof(error));
    assert(ungrapple_preview != NULL);
    advance_to_phase(ungrapple_preview, PREVIEW_PHASE_GRAPPLING);
    assert(local_battle_preview_grapple(ungrapple_preview, 1, 1,
                                        message, sizeof(message)));
    assert(local_battle_preview_has_contact(ungrapple_preview, 1));
    assert(battle_ships_are_grappled(
        local_battle_preview_view(ungrapple_preview)->ships, 3, 0, 1));
    assert(local_battle_preview_grapple(ungrapple_preview, 1, 0,
                                        message, sizeof(message)));
    assert(strstr(message, "Ungrappled") != NULL);
    assert(!local_battle_preview_has_contact(ungrapple_preview, 1));
    assert(!battle_ships_are_grappled(
        local_battle_preview_view(ungrapple_preview)->ships, 3, 0, 1));
    local_battle_preview_destroy(ungrapple_preview);

    preview = local_battle_preview_create(&initial_battle, error,
                                          sizeof(error));
    assert(preview != NULL);
    advance_to_phase(preview, PREVIEW_PHASE_GRAPPLING);
    assert(local_battle_preview_grapple(preview, 1, 1,
                                        message, sizeof(message)));
    assert(strstr(message, "Grappled") != NULL);
    assert(local_battle_preview_has_contact(preview, 1));
    assert(!local_battle_preview_can_board(preview, 1));
    assert(!local_battle_preview_board(preview, 1, 1, 0,
                                       error, sizeof(error)));

    advance_to_phase(preview, PREVIEW_PHASE_MELEE);
    assert(local_battle_preview_can_board(preview, 1));
    assert(local_battle_preview_board(preview, 1, 2, 1,
                                      message, sizeof(message)));
    assert(strstr(message, "2 sections sent") != NULL);
    assert(!local_battle_preview_board(preview, 1, 2, 0,
                                       error, sizeof(error)));
    assert(strstr(error, "cannot exceed 3") != NULL);
    assert(local_battle_preview_recall(preview, message, sizeof(message)));
    assert(strstr(message, "Recalled 3") != NULL);
    assert(!local_battle_preview_recall(preview, error, sizeof(error)));
    assert(strstr(error, "no boarding parties") != NULL);
    local_battle_preview_destroy(preview);
}

int main(void)
{
    struct BattleView initial_battle = *mock_battle();
    struct ShipView initial_ships[3];
    const struct BattleView *initial = &initial_battle;
    struct LocalBattlePreview *preview;
    struct LocalBattlePreview *no_guns_preview;
    const struct BattleView *state;
    struct FireOpportunity opportunity;
    char error[128];
    char message[256];
    unsigned initial_x;
    unsigned initial_y;
    unsigned side;
    int found_opportunity = 0;

    memcpy(initial_ships, initial_battle.ships, sizeof(initial_ships));
    initial_battle.ships = initial_ships;
    initial_ships[0].heading = HEADING_SW;
    initial_x = initial_ships[0].x;
    initial_y = initial_ships[0].y;

    preview = local_battle_preview_create(initial, error, sizeof(error));
    assert(preview != NULL);
    assert(error[0] == '\0');
    state = local_battle_preview_view(preview);
    assert(state != NULL);
    assert(state->ships != initial->ships);
    assert(state->ships[0].combat_status[0] != '\0');
    assert(initial->ships[0].combat_status[0] == '\0');
    assert(!local_battle_preview_fire_opportunity(
        preview, 0, &opportunity, error, sizeof(error)));
    assert(strcmp(error, "firing is not in this phase") == 0);
    advance_to_phase(preview, PREVIEW_PHASE_COMBAT);

    for (side = 0; side < 2; ++side) {
        if (local_battle_preview_fire_opportunity(
                preview, side, &opportunity, error, sizeof(error))) {
            found_opportunity = 1;
            break;
        }
    }
    assert(found_opportunity);
    assert(local_battle_preview_fire(preview, &opportunity, FIRE_RIGGING,
                                     message, sizeof(message)));
    assert(!state->ships[0].fire.loaded[side]);
    assert(state->ships[0].fire.load[side] == SHOT_EMPTY);
    assert(local_battle_preview_load(preview, side, SHOT_GRAPE,
                                     message, sizeof(message)));
    assert(state->ships[0].fire.loaded[side]);
    assert(state->ships[0].fire.load[side] == SHOT_GRAPE);
    assert(!state->ships[0].fire.initial_load[side]);
    assert(!local_battle_preview_load(preview, side, SHOT_ROUND,
                                      error, sizeof(error)));
    assert(strcmp(error, "broadside is already loaded") == 0);

    initial_ships[0].fire.loaded[0] = 0;
    initial_ships[0].fire.load[0] = SHOT_EMPTY;
    initial_ships[0].fire.guns[0] = 0;
    initial_ships[0].fire.carronades[0] = 0;
    no_guns_preview = local_battle_preview_create(
        &initial_battle, error, sizeof(error));
    assert(no_guns_preview != NULL);
    advance_to_phase(no_guns_preview, PREVIEW_PHASE_COMBAT);
    assert(!local_battle_preview_load(no_guns_preview, 0, SHOT_ROUND,
                                      error, sizeof(error)));
    assert(strcmp(error, "broadside has no guns or carronades") == 0);
    local_battle_preview_destroy(no_guns_preview);

    advance_to_phase(preview, PREVIEW_PHASE_MOVEMENT);
    {
        struct ShipView before = state->ships[0];

        assert(!local_battle_preview_move(preview, "7", error, sizeof(error)));
        assert(error[0] != '\0');
        assert(state->ships[0].x == before.x);
        assert(state->ships[0].y == before.y);
        assert(state->ships[0].heading == before.heading);
    }
    assert(local_battle_preview_move(preview, "1", error, sizeof(error)));
    assert(state->ships[0].heading == HEADING_SW);
    assert(state->ships[0].x == initial_x - 1);
    assert(state->ships[0].y == initial_y + 1);
    assert(initial->ships[0].x == initial_x);
    assert(initial->ships[0].y == initial_y);
    assert(!local_battle_preview_move(preview, "1", error, sizeof(error)));
    assert(strcmp(error, "movement was already submitted") == 0);

    local_battle_preview_destroy(preview);

    preview = local_battle_preview_create(NULL, error, sizeof(error));
    assert(preview == NULL);
    assert(strcmp(error, "invalid initial battle state") == 0);
    assert(local_battle_preview_view(NULL) == NULL);
    local_battle_preview_destroy(NULL);

    test_collision_fouling_and_unfouling();
    test_grappling_and_boarding();
    return 0;
}
