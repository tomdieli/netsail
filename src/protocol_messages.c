#include "netsail/messages.h"
#include "netsail/protocol.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

#include <json-c/json.h>

static const char *heading_name(enum Heading heading)
{
    static const char *const names[] = {
        "N", "NE", "E", "SE", "S", "SW", "W", "NW"
    };

    return (unsigned)heading <= HEADING_NW ? names[heading] : NULL;
}

static int parse_heading(const char *text, enum Heading *heading)
{
    unsigned i;

    for (i = 0; i <= HEADING_NW; ++i) {
        if (strcmp(text, heading_name((enum Heading)i)) == 0) {
            *heading = (enum Heading)i;
            return 1;
        }
    }
    return 0;
}

static int add_value(struct json_object *object, const char *key,
                     struct json_object *value)
{
    if (value == NULL)
        return 0;
    if (json_object_object_add(object, key, value) != 0) {
        json_object_put(value);
        return 0;
    }
    return 1;
}

static int add_string(struct json_object *object, const char *key,
                      const char *value)
{
    return value != NULL &&
           add_value(object, key, json_object_new_string(value));
}

static int add_u32(struct json_object *object, const char *key, uint32_t value)
{
    return add_value(object, key, json_object_new_int64(value));
}

static struct json_object *new_message(const char *type)
{
    struct json_object *object = json_object_new_object();

    if (object == NULL)
        return NULL;
    if (!add_u32(object, "v", NETSAIL_PROTOCOL_VERSION) ||
        !add_string(object, "type", type)) {
        json_object_put(object);
        return NULL;
    }
    return object;
}

static int finish_message(struct json_object *object,
                          char *buffer, size_t capacity)
{
    const char *text;
    size_t length;

    if (object == NULL || buffer == NULL) {
        if (object != NULL)
            json_object_put(object);
        errno = EINVAL;
        return -1;
    }
    text = json_object_to_json_string_ext(object, JSON_C_TO_STRING_PLAIN);
    if (text == NULL) {
        json_object_put(object);
        errno = ENOMEM;
        return -1;
    }
    length = strlen(text);
    if (length >= capacity || length > NETSAIL_MAX_FRAME_SIZE) {
        json_object_put(object);
        errno = EMSGSIZE;
        return -1;
    }
    memcpy(buffer, text, length + 1);
    json_object_put(object);
    return (int)length;
}

static struct json_object *required_field(struct json_object *object,
                                          const char *key,
                                          enum json_type type)
{
    struct json_object *value;

    if (!json_object_object_get_ex(object, key, &value) ||
        json_object_get_type(value) != type)
        return NULL;
    return value;
}

static int get_u32(struct json_object *object, const char *key,
                   uint32_t *value)
{
    struct json_object *field = required_field(object, key, json_type_int);
    int64_t number;

    if (field == NULL)
        return 0;
    number = json_object_get_int64(field);
    if (number < 0 || (uint64_t)number > UINT32_MAX)
        return 0;
    *value = (uint32_t)number;
    return 1;
}

static int get_unsigned(struct json_object *object, const char *key,
                        unsigned *value)
{
    uint32_t number;

    if (!get_u32(object, key, &number) || number > UINT_MAX)
        return 0;
    *value = (unsigned)number;
    return 1;
}

static int get_string(struct json_object *object, const char *key,
                      char *buffer, size_t capacity)
{
    struct json_object *field = required_field(object, key, json_type_string);
    const char *text;
    size_t length;

    if (field == NULL || capacity == 0)
        return 0;
    text = json_object_get_string(field);
    length = (size_t)json_object_get_string_len(field);
    if (text == NULL || length >= capacity ||
        memchr(text, '\0', length) != NULL)
        return 0;
    memcpy(buffer, text, length);
    buffer[length] = '\0';
    return 1;
}

static int get_optional_string(struct json_object *object, const char *key,
                               char *buffer, size_t capacity)
{
    struct json_object *field;

    if (!json_object_object_get_ex(object, key, &field)) {
        if (capacity > 0)
            buffer[0] = '\0';
        return 1;
    }
    if (json_object_get_type(field) != json_type_string)
        return 0;
    return get_string(object, key, buffer, capacity);
}

static int parse_contact_mask(struct json_object *object, const char *key,
                              uint64_t mask[NETSAIL_CONTACT_WORDS])
{
    static const char digits[] = "0123456789abcdef";
    char text[NETSAIL_MAX_SHIPS / 4 + 1];
    size_t i;

    if (!get_string(object, key, text, sizeof(text)) ||
        strlen(text) != NETSAIL_MAX_SHIPS / 4)
        return 0;
    memset(mask, 0, NETSAIL_CONTACT_WORDS * sizeof(*mask));
    for (i = 0; i < NETSAIL_MAX_SHIPS / 4; ++i) {
        const char *digit = strchr(digits, (int)text[i]);
        unsigned value;

        if (digit == NULL)
            return 0;
        value = (unsigned)(digit - digits);
        mask[i / 16] |= (uint64_t)value << ((i % 16) * 4);
    }
    return 1;
}

static void format_contact_mask(const uint64_t mask[NETSAIL_CONTACT_WORDS],
                                char text[NETSAIL_MAX_SHIPS / 4 + 1])
{
    static const char digits[] = "0123456789abcdef";
    size_t i;

    for (i = 0; i < NETSAIL_MAX_SHIPS / 4; ++i) {
        unsigned value = (unsigned)((mask[i / 16] >> ((i % 16) * 4)) & 0xf);
        text[i] = digits[value];
    }
    text[NETSAIL_MAX_SHIPS / 4] = '\0';
}

static const char *shot_name(enum ShotType shot)
{
    static const char *const names[] = {
        "empty", "grape", "chain", "round", "double"
    };

    return (unsigned)shot <= SHOT_DOUBLE ? names[shot] : NULL;
}

static int parse_shot(const char *text, enum ShotType *shot)
{
    unsigned value;

    for (value = SHOT_EMPTY; value <= SHOT_DOUBLE; ++value) {
        if (strcmp(text, shot_name((enum ShotType)value)) == 0) {
            *shot = (enum ShotType)value;
            return 1;
        }
    }
    return 0;
}

static int parse_unsigned_array(struct json_object *object, const char *key,
                                unsigned *values, size_t count)
{
    struct json_object *array = required_field(object, key, json_type_array);
    size_t i;

    if (array == NULL || json_object_array_length(array) != count)
        return 0;
    for (i = 0; i < count; ++i) {
        struct json_object *value = json_object_array_get_idx(array, i);
        int64_t number;

        if (value == NULL || json_object_get_type(value) != json_type_int)
            return 0;
        number = json_object_get_int64(value);
        if (number < 0 || number > UINT_MAX)
            return 0;
        values[i] = (unsigned)number;
    }
    return 1;
}

static int parse_bool_array(struct json_object *object, const char *key,
                            int *values, size_t count)
{
    struct json_object *array = required_field(object, key, json_type_array);
    size_t i;

    if (array == NULL || json_object_array_length(array) != count)
        return 0;
    for (i = 0; i < count; ++i) {
        struct json_object *value = json_object_array_get_idx(array, i);

        if (value == NULL || json_object_get_type(value) != json_type_boolean)
            return 0;
        values[i] = json_object_get_boolean(value);
    }
    return 1;
}

static int parse_shot_array(struct json_object *object, const char *key,
                            enum ShotType values[2])
{
    struct json_object *array = required_field(object, key, json_type_array);
    size_t i;

    if (array == NULL || json_object_array_length(array) != 2)
        return 0;
    for (i = 0; i < 2; ++i) {
        struct json_object *value = json_object_array_get_idx(array, i);
        const char *text;

        if (value == NULL || json_object_get_type(value) != json_type_string)
            return 0;
        text = json_object_get_string(value);
        if (text == NULL || !parse_shot(text, &values[i]))
            return 0;
    }
    return 1;
}

static int parse_int_array(struct json_object *object, const char *key,
                           int *values, size_t count)
{
    struct json_object *array = required_field(object, key, json_type_array);
    size_t i;

    if (array == NULL || json_object_array_length(array) != count)
        return 0;
    for (i = 0; i < count; ++i) {
        struct json_object *value = json_object_array_get_idx(array, i);
        int64_t number;

        if (value == NULL || json_object_get_type(value) != json_type_int)
            return 0;
        number = json_object_get_int64(value);
        if (number < -1 || number > INT_MAX)
            return 0;
        values[i] = (int)number;
    }
    return 1;
}

static int parse_combat_ships(struct json_object *array,
                              struct NetSailMessage *message)
{
    unsigned char seen[NETSAIL_MAX_SHIPS] = {0};
    size_t count = json_object_array_length(array);
    size_t i;

    if (count == 0 || count > NETSAIL_MAX_SHIPS)
        return 0;
    for (i = 0; i < count; ++i) {
        struct json_object *ship = json_object_array_get_idx(array, i);
        struct NetSailShipCombat parsed;
        struct NetSailShipCombat *state;
        struct json_object *field;
        struct json_object *captured;
        char symbol[2];

        if (ship == NULL || json_object_get_type(ship) != json_type_object)
            return 0;
        field = required_field(ship, "struck", json_type_boolean);
        captured = required_field(ship, "captured", json_type_boolean);
        memset(&parsed, 0, sizeof(parsed));
        if (!get_u32(ship, "id", &parsed.id) || parsed.id >= count ||
            seen[parsed.id])
            return 0;
        state = &parsed;
        if (!get_string(ship, "bow_symbol", symbol, sizeof(symbol)) ||
            symbol[0] == '\0' ||
            !get_unsigned(ship, "hull", &state->hull) ||
            !parse_unsigned_array(ship, "crew", state->crew, 3) ||
            !parse_unsigned_array(ship, "guns", state->guns, 2) ||
            !parse_unsigned_array(ship, "carronades", state->carronades, 2) ||
            !parse_shot_array(ship, "load", state->load) ||
            !parse_bool_array(ship, "initial_load", state->initial_load, 2) ||
            !parse_bool_array(ship, "loaded", state->loaded, 2) ||
            !parse_int_array(ship, "rigging", state->rigging, 4) ||
            !get_unsigned(ship, "prize_crew", &state->prize_crew) ||
            captured == NULL || field == NULL)
            return 0;
        state->bow_symbol = symbol[0];
        state->captured = json_object_get_boolean(captured);
        state->struck = json_object_get_boolean(field);
        seen[state->id] = 1;
        message->combat_ships[state->id] = parsed;
    }
    message->ship_count = count;
    return 1;
}

static int parse_ship_positions(struct json_object *array,
                                struct NetSailMessage *message)
{
    unsigned char seen[NETSAIL_MAX_SHIPS] = {0};
    size_t i;
    size_t count = json_object_array_length(array);

    if (count == 0 || count > NETSAIL_MAX_SHIPS)
        return 0;
    for (i = 0; i < count; ++i) {
        struct json_object *ship = json_object_array_get_idx(array, i);
        char heading[4];
        struct NetSailShipPosition parsed;
        struct NetSailShipPosition *position = &parsed;

        if (ship == NULL || json_object_get_type(ship) != json_type_object ||
            !get_u32(ship, "id", &position->id) ||
            !get_unsigned(ship, "x", &position->x) ||
            !get_unsigned(ship, "y", &position->y) ||
            position->x > 255 || position->y > 255 ||
            !get_string(ship, "heading", heading, sizeof(heading)) ||
            !parse_heading(heading, &position->heading) ||
            !parse_contact_mask(ship, "fouled_with",
                                position->fouled_with) ||
            !parse_contact_mask(ship, "grappled_with",
                                position->grappled_with) ||
            position->id >= count ||
            seen[position->id])
            return 0;
        seen[position->id] = 1;
        message->ships[position->id] = parsed;
    }
    message->ship_count = count;
    for (i = 0; i < count; ++i) {
        size_t target;
        const struct NetSailShipPosition *ship = &message->ships[i];

        for (target = 0; target < NETSAIL_MAX_SHIPS; ++target) {
            int present =
                (ship->fouled_with[target / 64] &
                 (UINT64_C(1) << (target % 64))) != 0;
            int grappled =
                (ship->grappled_with[target / 64] &
                 (UINT64_C(1) << (target % 64))) != 0;

            if (target >= count) {
                if (present || grappled)
                    return 0;
            } else if (target == ship->id) {
                if (present || grappled)
                    return 0;
            } else {
                const struct NetSailShipPosition *other =
                    &message->ships[target];
                int reciprocal =
                    (other->fouled_with[ship->id / 64] &
                     (UINT64_C(1) << (ship->id % 64))) != 0;
                int reciprocal_grappled =
                    (other->grappled_with[ship->id / 64] &
                     (UINT64_C(1) << (ship->id % 64))) != 0;

                if (present != reciprocal || grappled != reciprocal_grappled)
                    return 0;
            }
        }
    }
    return 1;
}

static int parse_owned_ship_ids(struct json_object *array,
                                struct NetSailMessage *message)
{
    unsigned char seen[NETSAIL_MAX_SHIPS] = {0};
    size_t i;
    size_t count = json_object_array_length(array);

    if (count == 0 || count > NETSAIL_MAX_SHIPS)
        return 0;
    for (i = 0; i < count; ++i) {
        struct json_object *value = json_object_array_get_idx(array, i);
        int64_t number;
        uint32_t ship_id;

        if (value == NULL || json_object_get_type(value) != json_type_int)
            return 0;
        number = json_object_get_int64(value);
        if (number < 0 ||
            (uint64_t)number >= NETSAIL_MAX_SHIPS)
            return 0;
        ship_id = (uint32_t)number;
        if (ship_id >= NETSAIL_MAX_SHIPS || seen[ship_id])
            return 0;
        seen[ship_id] = 1;
        message->owned_ship_ids[i] = ship_id;
    }
    message->owned_ship_count = count;
    return 1;
}

int netsail_message_parse(const void *payload, size_t length,
                          struct NetSailMessage *message)
{
    struct json_tokener *tokener;
    struct json_object *root;
    struct json_object *field;
    enum json_tokener_error parse_error;
    const char *text = payload;
    char type[32];
    size_t parse_end;
    size_t i;
    int success = 0;

    if (payload == NULL || message == NULL || length == 0 ||
        length > NETSAIL_MAX_FRAME_SIZE || length > INT_MAX) {
        errno = EINVAL;
        return 0;
    }
    for (i = 0; i < length; ++i) {
        if (text[i] == '\0') {
            errno = EPROTO;
            return 0;
        }
    }

    tokener = json_tokener_new_ex(8);
    if (tokener == NULL) {
        errno = ENOMEM;
        return 0;
    }
    json_tokener_set_flags(tokener, JSON_TOKENER_STRICT);
    root = json_tokener_parse_ex(tokener, text, (int)length);
    parse_error = json_tokener_get_error(tokener);
    parse_end = json_tokener_get_parse_end(tokener);
    while (parse_end < length && isspace((unsigned char)text[parse_end]))
        ++parse_end;
    if (parse_error != json_tokener_success || root == NULL ||
        parse_end != length || json_object_get_type(root) != json_type_object)
        goto done;

    memset(message, 0, sizeof(*message));
    if (!get_u32(root, "v", &message->version) ||
        message->version != NETSAIL_PROTOCOL_VERSION ||
        !get_string(root, "type", type, sizeof(type)))
        goto done;
    if (strcmp(type, "join") == 0) {
        message->type = NETSAIL_MESSAGE_JOIN;
        success = 1;
    } else if (strcmp(type, "movement_order") == 0) {
        message->type = NETSAIL_MESSAGE_MOVEMENT_ORDER;
        success = get_u32(root, "turn", &message->turn) &&
                  message->turn > 0 &&
                  get_u32(root, "ship_id", &message->ship_id) &&
                  get_string(root, "notation", message->notation,
                             sizeof(message->notation)) &&
                  message->notation[0] != '\0';
    } else if (strcmp(type, "unfouling_order") == 0) {
        struct json_object *attempt;

        message->type = NETSAIL_MESSAGE_UNFOULING_ORDER;
        attempt = required_field(root, "attempt", json_type_boolean);
        success = attempt != NULL &&
                  get_u32(root, "turn", &message->turn) &&
                  message->turn > 0 &&
                  get_u32(root, "ship_id", &message->ship_id) &&
                  get_u32(root, "target_id", &message->target_id) &&
                  message->ship_id != message->target_id;
        if (success)
            message->attempt = json_object_get_boolean(attempt);
    } else if (strcmp(type, "grappling_order") == 0) {
        struct json_object *attempt;

        message->type = NETSAIL_MESSAGE_GRAPPLING_ORDER;
        attempt = required_field(root, "attempt", json_type_boolean);
        success = attempt != NULL &&
                  get_u32(root, "turn", &message->turn) &&
                  message->turn > 0 &&
                  get_u32(root, "ship_id", &message->ship_id) &&
                  get_u32(root, "target_id", &message->target_id) &&
                  message->ship_id != message->target_id;
        if (success)
            message->attempt = json_object_get_boolean(attempt);
    } else if (strcmp(type, "combat_order") == 0) {
        struct json_object *fire;
        char aim[2];

        message->type = NETSAIL_MESSAGE_COMBAT_ORDER;
        fire = required_field(root, "fire", json_type_boolean);
        success = fire != NULL &&
                  get_u32(root, "turn", &message->turn) &&
                  message->turn > 0 &&
                  get_u32(root, "ship_id", &message->ship_id) &&
                  get_unsigned(root, "side", &message->side) &&
                  message->side < 2 &&
                  get_string(root, "aim", aim, sizeof(aim)) &&
                  aim[1] == '\0';
        if (success) {
            message->fire = json_object_get_boolean(fire);
            message->aim = aim[0];
            success = message->fire
                ? (message->aim == 'h' || message->aim == 'r')
                : message->aim == 'n';
        }
    } else if (strcmp(type, "reload_order") == 0) {
        char ammo[16];

        message->type = NETSAIL_MESSAGE_RELOAD_ORDER;
        success = get_u32(root, "turn", &message->turn) &&
                  message->turn > 0 &&
                  get_u32(root, "ship_id", &message->ship_id) &&
                  get_unsigned(root, "side", &message->side) &&
                  message->side < 2 &&
                  get_string(root, "ammo", ammo, sizeof(ammo)) &&
                  parse_shot(ammo, &message->ammo) &&
                  message->ammo >= SHOT_GRAPE &&
                  message->ammo <= SHOT_DOUBLE;
    } else if (strcmp(type, "unfouling_resolved") == 0) {
        message->type = NETSAIL_MESSAGE_UNFOULING_RESOLVED;
        success = get_u32(root, "turn", &message->turn) &&
                  message->turn > 0 &&
                  json_object_object_get_ex(root, "ships", &field) &&
                  json_object_get_type(field) == json_type_array &&
                  parse_ship_positions(field, message);
    } else if (strcmp(type, "grappling_started") == 0) {
        message->type = NETSAIL_MESSAGE_GRAPPLING_STARTED;
        success = get_u32(root, "turn", &message->turn) &&
                  message->turn > 0 &&
                  json_object_object_get_ex(root, "ships", &field) &&
                  json_object_get_type(field) == json_type_array &&
                  parse_ship_positions(field, message);
    } else if (strcmp(type, "grappling_event") == 0) {
        message->type = NETSAIL_MESSAGE_GRAPPLING_EVENT;
        success = get_u32(root, "turn", &message->turn) &&
                  message->turn > 0 &&
                  get_string(root, "report", message->report,
                             sizeof(message->report));
    } else if (strcmp(type, "grappling_resolved") == 0) {
        message->type = NETSAIL_MESSAGE_GRAPPLING_RESOLVED;
        success = get_u32(root, "turn", &message->turn) &&
                  message->turn > 0 &&
                  json_object_object_get_ex(root, "ships", &field) &&
                  json_object_get_type(field) == json_type_array &&
                  parse_ship_positions(field, message);
    } else if (strcmp(type, "combat_started") == 0) {
        message->type = NETSAIL_MESSAGE_COMBAT_STARTED;
        success = get_u32(root, "turn", &message->turn) &&
                  message->turn > 0 &&
                  json_object_object_get_ex(root, "ships", &field) &&
                  json_object_get_type(field) == json_type_array &&
                  parse_ship_positions(field, message);
    } else if (strcmp(type, "combat_event") == 0) {
        message->type = NETSAIL_MESSAGE_COMBAT_EVENT;
        success = get_u32(root, "turn", &message->turn) &&
                  message->turn > 0 &&
                  get_string(root, "report", message->report,
                             sizeof(message->report));
    } else if (strcmp(type, "combat_resolved") == 0) {
        message->type = NETSAIL_MESSAGE_COMBAT_RESOLVED;
        success = get_u32(root, "turn", &message->turn) &&
                  get_u32(root, "next_turn", &message->next_turn) &&
                  message->turn > 0 && message->turn < UINT32_MAX &&
                  message->next_turn == message->turn + 1 &&
                  json_object_object_get_ex(root, "ships", &field) &&
                  json_object_get_type(field) == json_type_array &&
                  parse_combat_ships(field, message);
    } else if (strcmp(type, "welcome") == 0) {
        char heading[4];

        message->type = NETSAIL_MESSAGE_WELCOME;
        success = get_string(root, "scenario", message->scenario,
                             sizeof(message->scenario)) &&
                  get_u32(root, "player_id", &message->player_id) &&
                  message->player_id < NETSAIL_MAX_SHIPS &&
                  get_u32(root, "turn", &message->turn) &&
                  message->turn > 0 &&
                  get_unsigned(root, "wind_speed", &message->wind_speed) &&
                  message->wind_speed > 0 && message->wind_speed <= 6 &&
                  get_string(root, "wind_from", heading, sizeof(heading)) &&
                  parse_heading(heading, &message->wind_from) &&
                  json_object_object_get_ex(root, "owned_ship_ids", &field) &&
                  json_object_get_type(field) == json_type_array &&
                  parse_owned_ship_ids(field, message);
    } else if (strcmp(type, "order_ack") == 0) {
        message->type = NETSAIL_MESSAGE_ORDER_ACK;
        field = required_field(root, "accepted", json_type_boolean);
        success = field != NULL &&
                  get_u32(root, "turn", &message->turn) &&
                  get_u32(root, "ship_id", &message->ship_id) &&
                  get_optional_string(root, "reason", message->reason,
                                      sizeof(message->reason));
        if (success)
            message->accepted = json_object_get_boolean(field);
    } else if (strcmp(type, "movement_resolved") == 0) {
        message->type = NETSAIL_MESSAGE_MOVEMENT_RESOLVED;
        success = get_u32(root, "turn", &message->turn) &&
                  get_u32(root, "next_turn", &message->next_turn) &&
                  message->turn > 0 && message->turn < UINT32_MAX &&
                  message->next_turn == message->turn + 1 &&
                  json_object_object_get_ex(root, "ships", &field) &&
                  json_object_get_type(field) == json_type_array &&
                  parse_ship_positions(field, message);
    } else if (strcmp(type, "error") == 0) {
        message->type = NETSAIL_MESSAGE_ERROR;
        success = get_string(root, "reason", message->reason,
                             sizeof(message->reason));
    }

done:
    if (root != NULL)
        json_object_put(root);
    json_tokener_free(tokener);
    if (!success)
        errno = EPROTO;
    return success;
}

int netsail_message_encode_join(char *buffer, size_t capacity)
{
    return finish_message(new_message("join"), buffer, capacity);
}

int netsail_message_encode_movement_order(char *buffer, size_t capacity,
                                          uint32_t turn, uint32_t ship_id,
                                          const char *notation)
{
    struct json_object *object;

    if (turn == 0 || notation == NULL ||
        strlen(notation) >= NETSAIL_MESSAGE_TEXT_LENGTH) {
        errno = EINVAL;
        return -1;
    }
    object = new_message("movement_order");
    if (object == NULL ||
        !add_u32(object, "turn", turn) ||
        !add_u32(object, "ship_id", ship_id) ||
        !add_string(object, "notation", notation)) {
        if (object != NULL)
            json_object_put(object);
        errno = ENOMEM;
        return -1;
    }
    return finish_message(object, buffer, capacity);
}

int netsail_message_encode_unfouling_order(char *buffer, size_t capacity,
                                           uint32_t turn, uint32_t ship_id,
                                           uint32_t target_id, int attempt)
{
    struct json_object *object;

    if (turn == 0 || ship_id == target_id ||
        (attempt != 0 && attempt != 1)) {
        errno = EINVAL;
        return -1;
    }
    object = new_message("unfouling_order");
    if (object == NULL ||
        !add_u32(object, "turn", turn) ||
        !add_u32(object, "ship_id", ship_id) ||
        !add_u32(object, "target_id", target_id) ||
        !add_value(object, "attempt", json_object_new_boolean(attempt))) {
        if (object != NULL)
            json_object_put(object);
        errno = ENOMEM;
        return -1;
    }
    return finish_message(object, buffer, capacity);
}

int netsail_message_encode_grappling_order(
    char *buffer, size_t capacity, uint32_t turn, uint32_t ship_id,
    uint32_t target_id, int attempt)
{
    struct json_object *object;

    if (turn == 0 || ship_id == target_id ||
        (attempt != 0 && attempt != 1)) {
        errno = EINVAL;
        return -1;
    }
    object = new_message("grappling_order");
    if (object == NULL ||
        !add_u32(object, "turn", turn) ||
        !add_u32(object, "ship_id", ship_id) ||
        !add_u32(object, "target_id", target_id) ||
        !add_value(object, "attempt", json_object_new_boolean(attempt))) {
        if (object != NULL)
            json_object_put(object);
        errno = ENOMEM;
        return -1;
    }
    return finish_message(object, buffer, capacity);
}

int netsail_message_encode_grappling_event(
    char *buffer, size_t capacity, uint32_t turn, const char *report)
{
    struct json_object *object;

    if (turn == 0 || report == NULL ||
        strlen(report) >= NETSAIL_MESSAGE_REPORT_LENGTH) {
        errno = EINVAL;
        return -1;
    }
    object = new_message("grappling_event");
    if (object == NULL ||
        !add_u32(object, "turn", turn) ||
        !add_string(object, "report", report)) {
        if (object != NULL)
            json_object_put(object);
        errno = ENOMEM;
        return -1;
    }
    return finish_message(object, buffer, capacity);
}

int netsail_message_encode_combat_order(
    char *buffer, size_t capacity, uint32_t turn, uint32_t ship_id,
    unsigned side, int fire, char aim)
{
    struct json_object *object;

    if (turn == 0 || side > 1 || (fire != 0 && fire != 1) ||
        (fire ? (aim != 'h' && aim != 'r') : aim != 'n')) {
        errno = EINVAL;
        return -1;
    }
    object = new_message("combat_order");
    if (object == NULL ||
        !add_u32(object, "turn", turn) ||
        !add_u32(object, "ship_id", ship_id) ||
        !add_u32(object, "side", side) ||
        !add_value(object, "fire", json_object_new_boolean(fire)) ||
        !add_string(object, "aim", (char[2]){aim, '\0'})) {
        if (object != NULL)
            json_object_put(object);
        errno = ENOMEM;
        return -1;
    }
    return finish_message(object, buffer, capacity);
}

int netsail_message_encode_reload_order(
    char *buffer, size_t capacity, uint32_t turn, uint32_t ship_id,
    unsigned side, enum ShotType ammo)
{
    struct json_object *object;
    const char *ammo_name = shot_name(ammo);

    if (turn == 0 || side > 1 || ammo < SHOT_GRAPE || ammo > SHOT_DOUBLE) {
        errno = EINVAL;
        return -1;
    }
    object = new_message("reload_order");
    if (object == NULL || ammo_name == NULL ||
        !add_u32(object, "turn", turn) ||
        !add_u32(object, "ship_id", ship_id) ||
        !add_u32(object, "side", side) ||
        !add_string(object, "ammo", ammo_name)) {
        if (object != NULL)
            json_object_put(object);
        errno = ENOMEM;
        return -1;
    }
    return finish_message(object, buffer, capacity);
}

int netsail_message_encode_welcome(char *buffer, size_t capacity,
                                   uint32_t player_id,
                                   const uint32_t owned_ship_ids[],
                                   size_t owned_ship_count,
                                   const struct BattleView *battle)
{
    struct json_object *object;
    struct json_object *ship_ids;
    const char *wind_name;
    size_t i;

    if (owned_ship_ids == NULL || owned_ship_count == 0 ||
        owned_ship_count > NETSAIL_MAX_SHIPS ||
        battle == NULL || battle->ships == NULL ||
        battle->turn == 0 || battle->wind_speed == 0 ||
        battle->wind_speed > 6 || battle->scenario == NULL ||
        battle->ship_count == 0 ||
        battle->ship_count > NETSAIL_MAX_SHIPS ||
        strlen(battle->scenario) >= NETSAIL_MESSAGE_SCENARIO_LENGTH) {
        errno = EINVAL;
        return -1;
    }
    ship_ids = json_object_new_array();
    if (ship_ids == NULL) {
        errno = ENOMEM;
        return -1;
    }
    wind_name = heading_name(battle->wind_from);
    if (wind_name == NULL) {
        json_object_put(ship_ids);
        errno = EINVAL;
        return -1;
    }
    for (i = 0; i < owned_ship_count; ++i) {
        size_t j;
        struct json_object *ship_id;

        if (owned_ship_ids[i] >= battle->ship_count) {
            json_object_put(ship_ids);
            errno = EINVAL;
            return -1;
        }
        for (j = 0; j < i; ++j) {
            if (owned_ship_ids[j] == owned_ship_ids[i]) {
                json_object_put(ship_ids);
                errno = EINVAL;
                return -1;
            }
        }
        ship_id = json_object_new_int64(owned_ship_ids[i]);
        if (ship_id == NULL ||
            json_object_array_add(ship_ids, ship_id) != 0) {
            if (ship_id != NULL)
                json_object_put(ship_id);
            json_object_put(ship_ids);
            errno = ENOMEM;
            return -1;
        }
    }
    object = new_message("welcome");
    if (object == NULL) {
        json_object_put(ship_ids);
        errno = ENOMEM;
        return -1;
    }
    if (!add_string(object, "scenario", battle->scenario) ||
        !add_u32(object, "player_id", player_id) ||
        !add_u32(object, "turn", battle->turn) ||
        !add_string(object, "phase", "unfouling") ||
        !add_string(object, "wind_from", wind_name) ||
        !add_u32(object, "wind_speed", battle->wind_speed)) {
        json_object_put(object);
        json_object_put(ship_ids);
        errno = ENOMEM;
        return -1;
    }
    if (!add_value(object, "owned_ship_ids", ship_ids)) {
        json_object_put(object);
        errno = ENOMEM;
        return -1;
    }
    return finish_message(object, buffer, capacity);
}

int netsail_message_encode_order_ack(char *buffer, size_t capacity,
                                     uint32_t turn, uint32_t ship_id,
                                     int accepted, const char *reason)
{
    struct json_object *object = new_message("order_ack");

    if (object == NULL ||
        !add_u32(object, "turn", turn) ||
        !add_u32(object, "ship_id", ship_id) ||
        !add_value(object, "accepted", json_object_new_boolean(accepted != 0)) ||
        (reason != NULL && reason[0] != '\0' &&
         !add_string(object, "reason", reason))) {
        if (object != NULL)
            json_object_put(object);
        errno = ENOMEM;
        return -1;
    }
    return finish_message(object, buffer, capacity);
}

static struct json_object *encode_ship_positions(
    const struct BattleView *battle)
{
    struct json_object *ships = json_object_new_array();
    size_t i;

    if (ships == NULL)
        return NULL;
    for (i = 0; i < battle->ship_count; ++i) {
        const struct ShipView *ship = &battle->ships[i];
        struct json_object *entry = json_object_new_object();
        const char *heading = heading_name(ship->heading);
        char fouled_with[NETSAIL_MAX_SHIPS / 4 + 1];
        char grappled_with[NETSAIL_MAX_SHIPS / 4 + 1];

        format_contact_mask(ship->fouled_with, fouled_with);
        format_contact_mask(ship->grappled_with, grappled_with);
        if (entry == NULL || heading == NULL ||
            ship->x > 255 || ship->y > 255 ||
            !add_u32(entry, "id", (uint32_t)i) ||
            !add_u32(entry, "x", ship->x) ||
            !add_u32(entry, "y", ship->y) ||
            !add_string(entry, "heading", heading) ||
            !add_string(entry, "fouled_with", fouled_with) ||
            !add_string(entry, "grappled_with", grappled_with) ||
            json_object_array_add(ships, entry) != 0) {
            if (entry != NULL)
                json_object_put(entry);
            json_object_put(ships);
            errno = EINVAL;
            return NULL;
        }
    }
    return ships;
}

static int add_json_unsigned_array(struct json_object *object,
                                   const char *key,
                                   const unsigned values[], size_t count)
{
    struct json_object *array = json_object_new_array();
    size_t i;

    if (array == NULL)
        return 0;
    for (i = 0; i < count; ++i) {
        struct json_object *value = json_object_new_int64(values[i]);

        if (value == NULL || json_object_array_add(array, value) != 0) {
            if (value != NULL)
                json_object_put(value);
            json_object_put(array);
            return 0;
        }
    }
    return add_value(object, key, array);
}

static int add_json_int_array(struct json_object *object, const char *key,
                              const int values[], size_t count)
{
    struct json_object *array = json_object_new_array();
    size_t i;

    if (array == NULL)
        return 0;
    for (i = 0; i < count; ++i) {
        struct json_object *value = json_object_new_int(values[i]);

        if (value == NULL || json_object_array_add(array, value) != 0) {
            if (value != NULL)
                json_object_put(value);
            json_object_put(array);
            return 0;
        }
    }
    return add_value(object, key, array);
}

static int add_json_bool_array(struct json_object *object, const char *key,
                               const int values[], size_t count)
{
    struct json_object *array = json_object_new_array();
    size_t i;

    if (array == NULL)
        return 0;
    for (i = 0; i < count; ++i) {
        struct json_object *value = json_object_new_boolean(values[i]);

        if (value == NULL || json_object_array_add(array, value) != 0) {
            if (value != NULL)
                json_object_put(value);
            json_object_put(array);
            return 0;
        }
    }
    return add_value(object, key, array);
}

static int add_json_shot_array(struct json_object *object, const char *key,
                               const enum ShotType values[2])
{
    struct json_object *array = json_object_new_array();
    size_t i;

    if (array == NULL)
        return 0;
    for (i = 0; i < 2; ++i) {
        const char *name = shot_name(values[i]);
        struct json_object *value;

        if (name == NULL) {
            json_object_put(array);
            return 0;
        }
        value = json_object_new_string(name);
        if (value == NULL || json_object_array_add(array, value) != 0) {
            if (value != NULL)
                json_object_put(value);
            json_object_put(array);
            return 0;
        }
    }
    return add_value(object, key, array);
}

static struct json_object *encode_combat_ships(
    const struct BattleView *battle)
{
    struct json_object *ships = json_object_new_array();
    size_t i;

    if (ships == NULL)
        return NULL;
    for (i = 0; i < battle->ship_count; ++i) {
        const struct ShipView *ship = &battle->ships[i];
        struct json_object *entry = json_object_new_object();
        unsigned id = (unsigned)i;

        if (entry == NULL ||
            !add_u32(entry, "id", id) ||
            !add_string(entry, "bow_symbol",
                        (char[2]){ship->bow_symbol, '\0'}) ||
            !add_u32(entry, "hull", ship->fire.hull) ||
            !add_json_unsigned_array(entry, "crew", ship->fire.crew, 3) ||
            !add_json_unsigned_array(entry, "guns", ship->fire.guns, 2) ||
            !add_json_unsigned_array(entry, "carronades",
                                     ship->fire.carronades, 2) ||
            !add_json_shot_array(entry, "load", ship->fire.load) ||
            !add_json_bool_array(entry, "initial_load",
                                 ship->fire.initial_load, 2) ||
            !add_json_bool_array(entry, "loaded", ship->fire.loaded, 2) ||
            !add_json_int_array(entry, "rigging", ship->fire.rigging, 4) ||
            !add_u32(entry, "prize_crew", ship->fire.prize_crew) ||
            !add_value(entry, "captured",
                       json_object_new_boolean(ship->fire.captured)) ||
            !add_value(entry, "struck",
                       json_object_new_boolean(ship->fire.struck)) ||
            json_object_array_add(ships, entry) != 0) {
            if (entry != NULL)
                json_object_put(entry);
            json_object_put(ships);
            return NULL;
        }
    }
    return ships;
}

int netsail_message_encode_combat_started(
    char *buffer, size_t capacity, uint32_t turn,
    const struct BattleView *battle)
{
    struct json_object *object;
    struct json_object *ships;

    if (battle == NULL || battle->ships == NULL || turn == 0 ||
        battle->ship_count == 0 || battle->ship_count > NETSAIL_MAX_SHIPS) {
        errno = EINVAL;
        return -1;
    }
    object = new_message("combat_started");
    ships = encode_ship_positions(battle);
    if (object == NULL || ships == NULL ||
        !add_u32(object, "turn", turn) ||
        !add_value(object, "ships", ships)) {
        if (object != NULL)
            json_object_put(object);
        if (ships != NULL)
            json_object_put(ships);
        errno = ENOMEM;
        return -1;
    }
    return finish_message(object, buffer, capacity);
}

int netsail_message_encode_combat_event(char *buffer, size_t capacity,
                                        uint32_t turn, const char *report)
{
    struct json_object *object;

    if (turn == 0 || report == NULL ||
        strlen(report) >= NETSAIL_MESSAGE_REPORT_LENGTH) {
        errno = EINVAL;
        return -1;
    }
    object = new_message("combat_event");
    if (object == NULL ||
        !add_u32(object, "turn", turn) ||
        !add_string(object, "report", report)) {
        if (object != NULL)
            json_object_put(object);
        errno = ENOMEM;
        return -1;
    }
    return finish_message(object, buffer, capacity);
}

int netsail_message_encode_combat_resolved(
    char *buffer, size_t capacity, uint32_t turn, uint32_t next_turn,
    const struct BattleView *battle)
{
    struct json_object *object;
    struct json_object *ships;

    if (battle == NULL || battle->ships == NULL ||
        battle->ship_count == 0 || battle->ship_count > NETSAIL_MAX_SHIPS ||
        turn == 0 || turn == UINT32_MAX || next_turn != turn + 1) {
        errno = EINVAL;
        return -1;
    }
    object = new_message("combat_resolved");
    ships = encode_combat_ships(battle);
    if (object == NULL || ships == NULL ||
        !add_u32(object, "turn", turn) ||
        !add_u32(object, "next_turn", next_turn) ||
        !add_value(object, "ships", ships)) {
        if (object != NULL)
            json_object_put(object);
        if (ships != NULL)
            json_object_put(ships);
        errno = ENOMEM;
        return -1;
    }
    return finish_message(object, buffer, capacity);
}

int netsail_message_encode_unfouling_resolved(
    char *buffer, size_t capacity, uint32_t turn,
    const struct BattleView *battle)
{
    struct json_object *object;
    struct json_object *ships;

    if (battle == NULL || battle->ships == NULL || turn == 0 ||
        battle->ship_count == 0 ||
        battle->ship_count > NETSAIL_MAX_SHIPS) {
        errno = EINVAL;
        return -1;
    }
    object = new_message("unfouling_resolved");
    ships = encode_ship_positions(battle);
    if (object == NULL || ships == NULL ||
        !add_u32(object, "turn", turn) ||
        !add_value(object, "ships", ships)) {
        if (object != NULL)
            json_object_put(object);
        if (ships != NULL)
            json_object_put(ships);
        errno = ENOMEM;
        return -1;
    }
    return finish_message(object, buffer, capacity);
}

static int encode_grappling_state(
    char *buffer, size_t capacity, uint32_t turn,
    const struct BattleView *battle, const char *type)
{
    struct json_object *object;
    struct json_object *ships;

    if (battle == NULL || battle->ships == NULL || turn == 0 ||
        battle->ship_count == 0 ||
        battle->ship_count > NETSAIL_MAX_SHIPS) {
        errno = EINVAL;
        return -1;
    }
    object = new_message(type);
    ships = encode_ship_positions(battle);
    if (object == NULL || ships == NULL ||
        !add_u32(object, "turn", turn) ||
        !add_value(object, "ships", ships)) {
        if (object != NULL)
            json_object_put(object);
        if (ships != NULL)
            json_object_put(ships);
        errno = ENOMEM;
        return -1;
    }
    return finish_message(object, buffer, capacity);
}

int netsail_message_encode_grappling_started(
    char *buffer, size_t capacity, uint32_t turn,
    const struct BattleView *battle)
{
    return encode_grappling_state(buffer, capacity, turn, battle,
                                  "grappling_started");
}

int netsail_message_encode_grappling_resolved(
    char *buffer, size_t capacity, uint32_t turn,
    const struct BattleView *battle)
{
    return encode_grappling_state(buffer, capacity, turn, battle,
                                  "grappling_resolved");
}

int netsail_message_encode_movement_resolved(
    char *buffer, size_t capacity, uint32_t resolved_turn,
    uint32_t next_turn, const struct BattleView *battle)
{
    struct json_object *object;
    struct json_object *ships;

    if (battle == NULL || battle->ships == NULL ||
        battle->ship_count == 0 ||
        battle->ship_count > NETSAIL_MAX_SHIPS ||
        resolved_turn == 0 || resolved_turn == UINT32_MAX ||
        next_turn != resolved_turn + 1) {
        errno = EINVAL;
        return -1;
    }
    object = new_message("movement_resolved");
    ships = encode_ship_positions(battle);
    if (object == NULL || ships == NULL ||
        !add_u32(object, "turn", resolved_turn) ||
        !add_u32(object, "next_turn", next_turn) ||
        !add_string(object, "phase", "unfouling")) {
        if (object != NULL)
            json_object_put(object);
        if (ships != NULL)
            json_object_put(ships);
        errno = ENOMEM;
        return -1;
    }
    if (!add_value(object, "ships", ships)) {
        json_object_put(object);
        errno = ENOMEM;
        return -1;
    }
    return finish_message(object, buffer, capacity);
}

int netsail_message_encode_error(char *buffer, size_t capacity,
                                 const char *reason)
{
    struct json_object *object;

    if (reason == NULL) {
        errno = EINVAL;
        return -1;
    }
    object = new_message("error");
    if (object == NULL || !add_string(object, "reason", reason)) {
        if (object != NULL)
            json_object_put(object);
        errno = ENOMEM;
        return -1;
    }
    return finish_message(object, buffer, capacity);
}
