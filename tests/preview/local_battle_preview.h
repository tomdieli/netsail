#ifndef LOCAL_BATTLE_PREVIEW_H
#define LOCAL_BATTLE_PREVIEW_H

#include "battle/view.h"
#include "rules/combat/combat.h"

#include <stddef.h>

/* Client-only emulation; this is not a network or server session. */
struct LocalBattlePreview;

enum LocalBattlePreviewPhase {
    PREVIEW_PHASE_UNFOULING,
    PREVIEW_PHASE_MOVEMENT,
    PREVIEW_PHASE_FOULING,
    PREVIEW_PHASE_GRAPPLING,
    PREVIEW_PHASE_COMBAT,
    PREVIEW_PHASE_MELEE,
    PREVIEW_PHASE_WIND_CHANGE
};

struct LocalBattlePreview *local_battle_preview_create(
    const struct BattleView *initial, char *error, size_t error_capacity);
void local_battle_preview_destroy(struct LocalBattlePreview *preview);
/* Borrowed view for rendering and input; callers must not mutate its ships. */
const struct BattleView *local_battle_preview_view(
    const struct LocalBattlePreview *preview);
enum LocalBattlePreviewPhase local_battle_preview_phase(
    const struct LocalBattlePreview *preview);
const char *local_battle_preview_phase_name(
    enum LocalBattlePreviewPhase phase);
int local_battle_preview_advance_phase(struct LocalBattlePreview *preview,
                                      char *message, size_t capacity);
int local_battle_preview_has_contact(const struct LocalBattlePreview *preview,
                                     size_t target);
int local_battle_preview_can_board(const struct LocalBattlePreview *preview,
                                   size_t target);

int local_battle_preview_move(struct LocalBattlePreview *preview,
                              const char *notation, char *error,
                              size_t error_capacity);
int local_battle_preview_grapple(struct LocalBattlePreview *preview,
                                 size_t target, int grapple,
                                 char *message, size_t capacity);
int local_battle_preview_unfoul(struct LocalBattlePreview *preview,
                                size_t target, char *message,
                                size_t capacity);
int local_battle_preview_board(struct LocalBattlePreview *preview,
                               size_t target, unsigned crew,
                               unsigned defense_crew, char *message,
                               size_t capacity);
int local_battle_preview_recall(struct LocalBattlePreview *preview,
                                char *message, size_t capacity);
int local_battle_preview_fire_opportunity(
    const struct LocalBattlePreview *preview, unsigned side,
    struct FireOpportunity *opportunity, char *reason,
    size_t reason_capacity);
int local_battle_preview_fire(struct LocalBattlePreview *preview,
                              const struct FireOpportunity *opportunity,
                              enum FireAim aim, char *message, size_t capacity);
int local_battle_preview_load(struct LocalBattlePreview *preview,
                              unsigned side, enum ShotType shot,
                              char *message, size_t capacity);

#endif
