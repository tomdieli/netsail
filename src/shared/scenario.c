#include "scenario.h"

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <json-c/json.h>

enum {
    SCENARIO_FILE_MAX = 1024 * 1024,
    SCENARIO_MESSAGE_MAX = 64
};

struct NetSailScenario {
    struct json_object *document;
    struct BattleView battle;
};

static void set_error(char *error, size_t capacity, const char *message)
{
    if (error != NULL && capacity > 0)
        snprintf(error, capacity, "%s", message);
}

static struct json_object *object_field(struct json_object *object,
                                        const char *key,
                                        enum json_type type)
{
    struct json_object *value;

    if (object == NULL ||
        !json_object_object_get_ex(object, key, &value) ||
        json_object_get_type(value) != type)
        return NULL;
    return value;
}

static const char *string_field(struct json_object *object, const char *key)
{
    struct json_object *value = object_field(object, key, json_type_string);
    const char *text;
    size_t length;

    if (value == NULL)
        return NULL;
    text = json_object_get_string(value);
    length = (size_t)json_object_get_string_len(value);
    if (text == NULL || length == 0 || memchr(text, '\0', length) != NULL)
        return NULL;
    return text;
}

static int unsigned_field(struct json_object *object, const char *key,
                          unsigned minimum, unsigned maximum,
                          unsigned *result)
{
    struct json_object *value = object_field(object, key, json_type_int);
    int64_t number;

    if (value == NULL)
        return 0;
    number = json_object_get_int64(value);
    if (number < (int64_t)minimum || number > (int64_t)maximum)
        return 0;
    *result = (unsigned)number;
    return 1;
}

static int boolean_field(struct json_object *object, const char *key,
                         int *result)
{
    struct json_object *value = object_field(object, key, json_type_boolean);

    if (value == NULL)
        return 0;
    *result = json_object_get_boolean(value);
    return 1;
}

static int parse_heading(const char *text, enum Heading *heading)
{
    static const char *const names[] = {
        "N", "NE", "E", "SE", "S", "SW", "W", "NW"
    };
    unsigned i;

    for (i = 0; i <= HEADING_NW; ++i) {
        if (strcmp(text, names[i]) == 0) {
            *heading = (enum Heading)i;
            return 1;
        }
    }
    return 0;
}

static int parse_shot(const char *text, enum ShotType *shot)
{
    static const char *const names[] = {
        "empty", "grape", "chain", "round", "double"
    };
    unsigned i;

    for (i = SHOT_EMPTY; i <= SHOT_DOUBLE; ++i) {
        if (strcmp(text, names[i]) == 0) {
            *shot = (enum ShotType)i;
            return 1;
        }
    }
    return 0;
}

static int unsigned_array(struct json_object *object, const char *key,
                          unsigned *values, size_t count,
                          unsigned maximum)
{
    struct json_object *array = object_field(object, key, json_type_array);
    size_t i;

    if (array == NULL || json_object_array_length(array) != count)
        return 0;
    for (i = 0; i < count; ++i) {
        struct json_object *value = json_object_array_get_idx(array, i);
        int64_t number;

        if (value == NULL || json_object_get_type(value) != json_type_int)
            return 0;
        number = json_object_get_int64(value);
        if (number < 0 || number > maximum)
            return 0;
        values[i] = (unsigned)number;
    }
    return 1;
}

static int int_array(struct json_object *object, const char *key,
                     int *values, size_t count, int minimum, int maximum)
{
    struct json_object *array = object_field(object, key, json_type_array);
    size_t i;

    if (array == NULL || json_object_array_length(array) != count)
        return 0;
    for (i = 0; i < count; ++i) {
        struct json_object *value = json_object_array_get_idx(array, i);
        int64_t number;

        if (value == NULL || json_object_get_type(value) != json_type_int)
            return 0;
        number = json_object_get_int64(value);
        if (number < minimum || number > maximum)
            return 0;
        values[i] = (int)number;
    }
    return 1;
}

static int shot_array(struct json_object *object, const char *key,
                      enum ShotType *values, size_t count)
{
    struct json_object *array = object_field(object, key, json_type_array);
    size_t i;

    if (array == NULL || json_object_array_length(array) != count)
        return 0;
    for (i = 0; i < count; ++i) {
        struct json_object *value = json_object_array_get_idx(array, i);
        const char *text;
        size_t length;

        if (value == NULL || json_object_get_type(value) != json_type_string)
            return 0;
        text = json_object_get_string(value);
        length = (size_t)json_object_get_string_len(value);
        if (text == NULL || memchr(text, '\0', length) != NULL ||
            !parse_shot(text, &values[i]))
            return 0;
    }
    return 1;
}

static int boolean_array(struct json_object *object, const char *key,
                         int *values, size_t count)
{
    struct json_object *array = object_field(object, key, json_type_array);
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

static int parse_ship(struct json_object *source, struct ShipView *ship)
{
    struct json_object *movement;
    struct json_object *fire;
    const char *symbol;
    const char *heading;
    unsigned quality;

    if (source == NULL || json_object_get_type(source) != json_type_object)
        return 0;
    symbol = string_field(source, "bow_symbol");
    if (symbol == NULL || symbol[1] != '\0')
        return 0;
    ship->bow_symbol = symbol[0];
    symbol = string_field(source, "stern_symbol");
    if (symbol == NULL || symbol[1] != '\0')
        return 0;
    ship->stern_symbol = symbol[0];
    ship->country = string_field(source, "country");
    ship->name = string_field(source, "name");
    ship->condition = string_field(source, "condition");
    heading = string_field(source, "heading");
    if (ship->country == NULL || ship->name == NULL ||
        ship->condition == NULL || heading == NULL ||
        !parse_heading(heading, &ship->heading) ||
        !unsigned_field(source, "x", 0, 255, &ship->x) ||
        !unsigned_field(source, "y", 0, 255, &ship->y))
        return 0;

    movement = object_field(source, "movement", json_type_object);
    if (movement == NULL ||
        !unsigned_field(movement, "ship_class", 1, 6,
                        &ship->movement.ship_class) ||
        !unsigned_field(movement, "battle_speed", 0, 20,
                        &ship->movement.battle_speed) ||
        !unsigned_field(movement, "full_speed", 0, 20,
                        &ship->movement.full_speed) ||
        !unsigned_field(movement, "turning_ability", 0, 20,
                        &ship->movement.turning_ability) ||
        !unsigned_field(movement, "rigging_gone", 0, 4,
                        &ship->movement.rigging_gone) ||
        !unsigned_field(movement, "drift", 0, 3,
                        &ship->movement.drift) ||
        !boolean_field(movement, "full_sails", &ship->movement.full_sails) ||
        !boolean_field(movement, "crew_can_move",
                       &ship->movement.crew_can_move) ||
        !boolean_field(movement, "snagged", &ship->movement.snagged))
        return 0;

    fire = object_field(source, "fire", json_type_object);
    if (fire == NULL ||
        !unsigned_field(fire, "quality", 0, 5, &quality) ||
        !unsigned_field(fire, "hull", 0, 100, &ship->fire.hull) ||
        !unsigned_field(fire, "max_hull", 1, 100, &ship->fire.max_hull) ||
        ship->fire.hull > ship->fire.max_hull ||
        !unsigned_array(fire, "crew", ship->fire.crew, 3, 100) ||
        !unsigned_array(fire, "guns", ship->fire.guns, 2, 100) ||
        !unsigned_array(fire, "carronades", ship->fire.carronades, 2, 100) ||
        !shot_array(fire, "load", ship->fire.load, 2) ||
        !int_array(fire, "initial_load", ship->fire.initial_load, 2, 0, 1) ||
        !boolean_array(fire, "loaded", ship->fire.loaded, 2) ||
        !int_array(fire, "rigging", ship->fire.rigging, 4, -1, 100) ||
        !int_array(fire, "max_rigging", ship->fire.max_rigging, 4, -1, 100))
        return 0;
    ship->fire.quality = quality;
    ship->fire.full_sails = ship->movement.full_sails;
    return 1;
}

static char *read_file(const char *path, size_t *length)
{
    FILE *file;
    long file_length;
    char *contents;

    file = fopen(path, "rb");
    if (file == NULL)
        return NULL;
    if (fseek(file, 0, SEEK_END) != 0 ||
        (file_length = ftell(file)) < 0 ||
        file_length > SCENARIO_FILE_MAX ||
        fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        errno = EFBIG;
        return NULL;
    }
    contents = malloc((size_t)file_length + 1);
    if (contents == NULL) {
        fclose(file);
        return NULL;
    }
    if (fread(contents, 1, (size_t)file_length, file) != (size_t)file_length) {
        free(contents);
        fclose(file);
        errno = EIO;
        return NULL;
    }
    fclose(file);
    contents[file_length] = '\0';
    *length = (size_t)file_length;
    return contents;
}

static struct json_object *parse_document(const char *contents, size_t length)
{
    struct json_tokener *tokener;
    struct json_object *root;
    enum json_tokener_error error;
    size_t end;

    if (length == 0 || length > INT_MAX)
        return NULL;
    tokener = json_tokener_new_ex(16);
    if (tokener == NULL)
        return NULL;
    json_tokener_set_flags(tokener, JSON_TOKENER_STRICT);
    root = json_tokener_parse_ex(tokener, contents, (int)length);
    error = json_tokener_get_error(tokener);
    end = json_tokener_get_parse_end(tokener);
    while (end < length &&
           (contents[end] == ' ' || contents[end] == '\t' ||
            contents[end] == '\r' || contents[end] == '\n'))
        ++end;
    if (error != json_tokener_success || end != length ||
        root == NULL || json_object_get_type(root) != json_type_object) {
        if (root != NULL)
            json_object_put(root);
        root = NULL;
    }
    json_tokener_free(tokener);
    return root;
}

struct NetSailScenario *netsail_scenario_load(const char *path,
                                               char *error,
                                               size_t error_capacity)
{
    struct NetSailScenario *scenario = NULL;
    struct json_object *ships;
    struct json_object *messages;
    const char *name;
    const char *wind_from;
    size_t file_length;
    char *contents;
    size_t i;

    if (path == NULL) {
        set_error(error, error_capacity, "scenario path is required");
        errno = EINVAL;
        return NULL;
    }
    contents = read_file(path, &file_length);
    if (contents == NULL) {
        set_error(error, error_capacity, "could not read scenario file");
        return NULL;
    }
    scenario = calloc(1, sizeof(*scenario));
    if (scenario == NULL) {
        free(contents);
        set_error(error, error_capacity, "out of memory");
        return NULL;
    }
    scenario->document = parse_document(contents, file_length);
    free(contents);
    if (scenario->document == NULL) {
        set_error(error, error_capacity, "scenario is not valid JSON");
        goto failed;
    }

    name = string_field(scenario->document, "name");
    wind_from = string_field(scenario->document, "wind_from");
    if (name == NULL || wind_from == NULL ||
        !parse_heading(wind_from, &scenario->battle.wind_from) ||
        !unsigned_field(scenario->document, "wind_speed", 1, 6,
                        &scenario->battle.wind_speed)) {
        set_error(error, error_capacity, "scenario metadata is invalid");
        goto failed;
    }
    ships = object_field(scenario->document, "ships", json_type_array);
    if (ships == NULL || json_object_array_length(ships) == 0 ||
        json_object_array_length(ships) > NETSAIL_MAX_SHIPS) {
        set_error(error, error_capacity, "scenario ship list is invalid");
        goto failed;
    }
    scenario->battle.ship_count = json_object_array_length(ships);
    scenario->battle.ships = calloc(scenario->battle.ship_count,
                                    sizeof(*scenario->battle.ships));
    if (scenario->battle.ships == NULL) {
        set_error(error, error_capacity, "out of memory");
        goto failed;
    }
    for (i = 0; i < scenario->battle.ship_count; ++i) {
        if (!parse_ship(json_object_array_get_idx(ships, i),
                        &scenario->battle.ships[i])) {
            set_error(error, error_capacity, "scenario ship data is invalid");
            goto failed;
        }
    }

    messages = object_field(scenario->document, "messages", json_type_array);
    if (messages != NULL) {
        if (json_object_array_length(messages) > SCENARIO_MESSAGE_MAX) {
            set_error(error, error_capacity, "scenario message list is invalid");
            goto failed;
        }
        scenario->battle.message_count = json_object_array_length(messages);
        if (scenario->battle.message_count > 0) {
            const char **entries = calloc(scenario->battle.message_count,
                                          sizeof(*entries));

            if (entries == NULL) {
                set_error(error, error_capacity, "out of memory");
                goto failed;
            }
            for (i = 0; i < scenario->battle.message_count; ++i) {
                struct json_object *message =
                    json_object_array_get_idx(messages, i);
                size_t message_length;

                if (message == NULL ||
                    json_object_get_type(message) != json_type_string) {
                    free(entries);
                    set_error(error, error_capacity,
                              "scenario message list is invalid");
                    goto failed;
                }
                entries[i] = json_object_get_string(message);
                message_length =
                    (size_t)json_object_get_string_len(message);
                if (entries[i] == NULL || message_length == 0 ||
                    memchr(entries[i], '\0', message_length) != NULL) {
                    free(entries);
                    set_error(error, error_capacity,
                              "scenario message list is invalid");
                    goto failed;
                }
            }
            scenario->battle.messages = entries;
        }
    } else if (json_object_object_get_ex(scenario->document, "messages",
                                         &messages)) {
        set_error(error, error_capacity, "scenario message list is invalid");
        goto failed;
    }

    scenario->battle.scenario = name;
    scenario->battle.active_country = scenario->battle.ships[0].country;
    scenario->battle.wind_direction = wind_from;
    scenario->battle.turn = 1;
    if (error != NULL && error_capacity > 0)
        error[0] = '\0';
    return scenario;

failed:
    netsail_scenario_destroy(scenario);
    errno = EINVAL;
    return NULL;
}

void netsail_scenario_destroy(struct NetSailScenario *scenario)
{
    if (scenario == NULL)
        return;
    free((void *)scenario->battle.messages);
    free(scenario->battle.ships);
    if (scenario->document != NULL)
        json_object_put(scenario->document);
    free(scenario);
}

struct BattleView *netsail_scenario_battle(struct NetSailScenario *scenario)
{
    return scenario == NULL ? NULL : &scenario->battle;
}
