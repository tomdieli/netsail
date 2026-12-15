#include "game_session.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void verify_assignment(size_t ship_count, size_t player_count,
                              const uint32_t owners[])
{
    struct GameSession *session;
    char error[128];
    size_t ship;

    session = game_session_create(ship_count, player_count, owners,
                                  error, sizeof(error));
    assert(session != NULL);
    assert(error[0] == '\0');
    assert(game_session_ship_count(session) == ship_count);
    assert(game_session_player_count(session) == player_count);
    for (ship = 0; ship < player_count; ++ship) {
        const struct GamePlayer *player = game_session_player(session, ship);
        size_t assigned = 0;
        size_t owner_index;

        assert(player != NULL);
        assert(player->id == ship);
        for (owner_index = 0; owner_index < ship_count; ++owner_index) {
            assert(game_session_ship_owner(session, owner_index) ==
                   owners[owner_index]);
            if (owners[owner_index] == player->id) {
                assert(game_session_player_owns_ship(
                    session, player->id, owner_index));
                ++assigned;
            }
        }
        assert(game_session_player_ship_count(session, player->id) == assigned);
        assert(assigned > 0);
    }
    assert(game_session_player(session, player_count) == NULL);
    assert(game_session_ship_owner(session, ship_count) == UINT32_MAX);
    game_session_destroy(session);
}

int main(void)
{
    static const uint32_t single_player[] = {0};
    static const uint32_t one_player[] = {0, 0, 0, 0};
    static const uint32_t two_players[] = {0, 0, 1, 1};
    static const uint32_t three_players[] = {0, 1, 1, 2};
    static const uint32_t one_per_ship[] = {0, 1, 2, 3};
    static const uint32_t invalid_owner[] = {0, 2};
    static const uint32_t unassigned_player[] = {0, 0, 2};
    struct GameSession *session;
    char error[128];

    verify_assignment(1, 1, single_player);
    verify_assignment(4, 1, one_player);
    verify_assignment(4, 2, two_players);
    verify_assignment(4, 3, three_players);
    verify_assignment(4, 4, one_per_ship);

    session = game_session_create(0, 0, NULL, error, sizeof(error));
    assert(session == NULL);
    assert(strcmp(error,
                  "session requires ships and between one player and one player per ship") == 0);
    session = game_session_create(2, 0, one_player, error, sizeof(error));
    assert(session == NULL);
    assert(error[0] != '\0');
    session = game_session_create(2, 3, one_per_ship, error, sizeof(error));
    assert(session == NULL);
    assert(error[0] != '\0');
    session = game_session_create(2, 1, NULL, error, sizeof(error));
    assert(session == NULL);
    assert(error[0] != '\0');
    session = game_session_create(2, 2, invalid_owner, error, sizeof(error));
    assert(session == NULL);
    assert(strcmp(error,
                  "ship owner ID is outside the session player list") == 0);
    session = game_session_create(3, 3, unassigned_player, error, sizeof(error));
    assert(session == NULL);
    assert(strcmp(error,
                  "every player must own at least one ship") == 0);

    {
        static const uint32_t owners[] = {0, 1, 1};

        session = game_session_create(3, 2, owners, error, sizeof(error));
        assert(session != NULL);
        assert(game_session_player_owns_ship(session, 0, 0));
        assert(!game_session_player_owns_ship(session, 0, 1));
        assert(game_session_player_owns_ship(session, 1, 2));
        assert(!game_session_player_owns_ship(session, 2, 0));
        game_session_destroy(session);
    }

    game_session_destroy(NULL);
    assert(game_session_ship_count(NULL) == 0);
    assert(game_session_player_count(NULL) == 0);
    puts("game session tests passed");
    return 0;
}
