#include "game_session.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct GameSession {
    size_t ship_count;
    size_t player_count;
    struct GamePlayer *players;
    uint32_t *ship_owner_ids;
};

static void set_error(char *error, size_t capacity, const char *message)
{
    if (error != NULL && capacity > 0)
        snprintf(error, capacity, "%s", message);
}

static int valid_arguments(size_t ship_count, size_t player_count,
                           const uint32_t ship_owner_ids[],
                           char *error, size_t error_capacity)
{
    size_t *ship_counts;
    size_t ship;
    int valid = 1;

    if (ship_count == 0 || player_count == 0 ||
        player_count > ship_count || player_count > UINT32_MAX ||
        ship_owner_ids == NULL ||
        player_count > (size_t)-1 / sizeof(*ship_counts) ||
        player_count > (size_t)-1 / sizeof(struct GamePlayer) ||
        ship_count > (size_t)-1 / sizeof(uint32_t)) {
        set_error(error, error_capacity,
                  "session requires ships and between one player and one player per ship");
        errno = EINVAL;
        return 0;
    }

    ship_counts = calloc(player_count, sizeof(*ship_counts));
    if (ship_counts == NULL) {
        set_error(error, error_capacity, "unable to validate player assignments");
        return 0;
    }
    for (ship = 0; ship < ship_count; ++ship) {
        uint32_t owner_id = ship_owner_ids[ship];

        if ((size_t)owner_id >= player_count) {
            set_error(error, error_capacity,
                      "ship owner ID is outside the session player list");
            valid = 0;
            break;
        }
        ++ship_counts[owner_id];
    }
    if (valid) {
        size_t player;

        for (player = 0; player < player_count; ++player) {
            if (ship_counts[player] == 0) {
                set_error(error, error_capacity,
                          "every player must own at least one ship");
                valid = 0;
                break;
            }
        }
    }
    free(ship_counts);
    if (!valid)
        errno = EINVAL;
    return valid;
}

struct GameSession *game_session_create(size_t ship_count,
                                        size_t player_count,
                                        const uint32_t ship_owner_ids[],
                                        char *error,
                                        size_t error_capacity)
{
    struct GameSession *session;
    size_t player;

    if (!valid_arguments(ship_count, player_count, ship_owner_ids,
                         error, error_capacity))
        return NULL;
    session = calloc(1, sizeof(*session));
    if (session == NULL) {
        set_error(error, error_capacity, "unable to allocate game session");
        return NULL;
    }
    session->players = calloc(player_count, sizeof(*session->players));
    session->ship_owner_ids = malloc(ship_count *
                                     sizeof(*session->ship_owner_ids));
    if (session->players == NULL || session->ship_owner_ids == NULL) {
        set_error(error, error_capacity, "unable to allocate session assignments");
        game_session_destroy(session);
        return NULL;
    }
    session->ship_count = ship_count;
    session->player_count = player_count;
    memcpy(session->ship_owner_ids, ship_owner_ids,
           ship_count * sizeof(*session->ship_owner_ids));
    for (player = 0; player < player_count; ++player)
        session->players[player].id = (uint32_t)player;
    if (error != NULL && error_capacity > 0)
        error[0] = '\0';
    return session;
}

void game_session_destroy(struct GameSession *session)
{
    if (session == NULL)
        return;
    free(session->players);
    free(session->ship_owner_ids);
    free(session);
}

size_t game_session_ship_count(const struct GameSession *session)
{
    return session == NULL ? 0 : session->ship_count;
}

size_t game_session_player_count(const struct GameSession *session)
{
    return session == NULL ? 0 : session->player_count;
}

const struct GamePlayer *game_session_player(
    const struct GameSession *session, size_t player_index)
{
    if (session == NULL || player_index >= session->player_count)
        return NULL;
    return &session->players[player_index];
}

uint32_t game_session_ship_owner(const struct GameSession *session,
                                 size_t ship_index)
{
    if (session == NULL || ship_index >= session->ship_count)
        return UINT32_MAX;
    return session->ship_owner_ids[ship_index];
}

size_t game_session_player_ship_count(const struct GameSession *session,
                                      uint32_t player_id)
{
    size_t count = 0;
    size_t ship;

    if (session == NULL || (size_t)player_id >= session->player_count)
        return 0;
    for (ship = 0; ship < session->ship_count; ++ship) {
        if (session->ship_owner_ids[ship] == player_id)
            ++count;
    }
    return count;
}

int game_session_player_owns_ship(const struct GameSession *session,
                                  uint32_t player_id, size_t ship_index)
{
    return session != NULL && ship_index < session->ship_count &&
           (size_t)player_id < session->player_count &&
           session->ship_owner_ids[ship_index] == player_id;
}
