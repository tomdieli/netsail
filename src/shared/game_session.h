#ifndef NETSAIL_GAME_SESSION_H
#define NETSAIL_GAME_SESSION_H

#include <stddef.h>
#include <stdint.h>

struct GamePlayer {
    uint32_t id;
};

struct GameSession;

struct GameSession *game_session_create(size_t ship_count,
                                        size_t player_count,
                                        const uint32_t ship_owner_ids[],
                                        char *error,
                                        size_t error_capacity);
void game_session_destroy(struct GameSession *session);

size_t game_session_ship_count(const struct GameSession *session);
size_t game_session_player_count(const struct GameSession *session);
const struct GamePlayer *game_session_player(
    const struct GameSession *session, size_t player_index);
uint32_t game_session_ship_owner(const struct GameSession *session,
                                 size_t ship_index);
size_t game_session_player_ship_count(const struct GameSession *session,
                                      uint32_t player_id);
int game_session_player_owns_ship(const struct GameSession *session,
                                  uint32_t player_id, size_t ship_index);

#endif
