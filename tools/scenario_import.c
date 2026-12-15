// Scenario import utility for netsail
// This program reads the scenario data from the original Sail source code and
// generates JSON files for each scenario in the specified output directory.
#include "sail.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include <json-c/json.h>

static const char *const country_names[NNATION] = {
    "American", "British", "Spanish", "French", "Japanese"
};

static const char country_symbols[NNATION] = {'a', 'b', 's', 'f', 'j'};
static const char *const headings[] = {
    NULL, "N", "NE", "E", "SE", "S", "SW", "W", "NW"
};

static int add(struct json_object *object, const char *key,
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
    return add(object, key, json_object_new_string(value));
}

static int add_int(struct json_object *object, const char *key, int value)
{
    return add(object, key, json_object_new_int(value));
}

static int add_bool(struct json_object *object, const char *key, int value)
{
    return add(object, key, json_object_new_boolean(value));
}

static int add_int_array(struct json_object *object, const char *key,
                         const int *values, size_t count)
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
    return add(object, key, array);
}

static int add_uint8_array(struct json_object *object, const char *key,
                           const uint8_t *values, size_t count)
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
    return add(object, key, array);
}

static int add_bool_array(struct json_object *object, const char *key,
                          const int *values, size_t count)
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
    return add(object, key, array);
}

static int add_fire(struct json_object *ship,
                    const struct ShipSpecs *specs)
{
    struct json_object *fire = json_object_new_object();
    int guns[] = {specs->gun.l, specs->gun.r};
    int carronades[] = {specs->car.l, specs->car.r};
    int rigging[] = {
        specs->rig[0], specs->rig[1], specs->rig[2], specs->rig[3]
    };
    int max_rigging[] = {
        specs->rig[0], specs->rig[1], specs->rig[2], specs->rig[3]
    };
    int initial_load[] = {1, 1};
    int loaded[] = {1, 1};
    uint8_t crew[] = {
        specs->crew[0], specs->crew[1], specs->crew[2]
    };
    const char *load[] = {"round", "round"};
    struct json_object *load_array = json_object_new_array();
    size_t i;
    int success;

    if (fire == NULL || load_array == NULL) {
        if (fire != NULL)
            json_object_put(fire);
        if (load_array != NULL)
            json_object_put(load_array);
        return 0;
    }
    for (i = 0; i < 2; ++i) {
        struct json_object *value = json_object_new_string(load[i]);

        if (value == NULL || json_object_array_add(load_array, value) != 0) {
            if (value != NULL)
                json_object_put(value);
            json_object_put(load_array);
            json_object_put(fire);
            return 0;
        }
    }
    success =
        add_int(fire, "quality", specs->qual) &&
        add_int(fire, "hull", specs->hull) &&
        add_int(fire, "max_hull", specs->hull) &&
        add_int(fire, "total_guns", specs->guns) &&
        add_uint8_array(fire, "crew", crew, 3) &&
        add_int_array(fire, "guns", guns, 2) &&
        add_int_array(fire, "carronades", carronades, 2) &&
        add(fire, "load", load_array) &&
        add_int_array(fire, "initial_load", initial_load, 2) &&
        add_bool_array(fire, "loaded", loaded, 2) &&
        add_int_array(fire, "rigging", rigging, 4) &&
        add_int_array(fire, "max_rigging", max_rigging, 4);
    if (!success) {
        json_object_put(fire);
        return 0;
    }
    return add(ship, "fire", fire);
}

static int add_ship(struct json_object *array,
                    const struct ScenarioShip *source,
                    unsigned stern_number)
{
    struct json_object *ship = json_object_new_object();
    struct json_object *movement = json_object_new_object();
    const struct ShipSpecs *specs = &source->specs;
    char stern_symbol[2] = {(char)('0' + stern_number), '\0'};
    int success;

    if (ship == NULL || movement == NULL) {
        if (ship != NULL)
            json_object_put(ship);
        if (movement != NULL)
            json_object_put(movement);
        return 0;
    }
    success =
        source->nationality < NNATION &&
        source->shipdir >= dir_N && source->shipdir <= dir_NW &&
        specs->sclass <= ship_Brig &&
        add_string(ship, "name", source->shipname) &&
        add_string(ship, "country", country_names[source->nationality]) &&
        add_string(ship, "condition", "Sound") &&
        add_string(ship, "bow_symbol",
                   (char[2]){country_symbols[source->nationality], '\0'}) &&
        add_string(ship, "stern_symbol", stern_symbol) &&
        add_int(ship, "x", source->shipcol) &&
        add_int(ship, "y", source->shiprow) &&
        add_string(ship, "heading", headings[source->shipdir]) &&
        add(movement, "source_class",
            json_object_new_int(specs->sclass)) &&
        add(movement, "ship_class",
            json_object_new_int(specs->sclass == ship_Driftwood
                                    ? ship_Line : specs->sclass)) &&
        add(movement, "battle_speed", json_object_new_int(specs->bs)) &&
        add(movement, "full_speed", json_object_new_int(specs->fs)) &&
        add(movement, "turning_ability", json_object_new_int(specs->ta)) &&
        add(movement, "rigging_gone", json_object_new_int(0)) &&
        add(movement, "drift", json_object_new_int(0)) &&
        add_bool(movement, "full_sails", 0) &&
        add_bool(movement, "crew_can_move", 1) &&
        add_bool(movement, "snagged", 0);
    if (!success) {
        json_object_put(ship);
        json_object_put(movement);
        return 0;
    }
    if (!add(ship, "movement", movement)) {
        json_object_put(ship);
        return 0;
    }
    if (!add_fire(ship, specs)) {
        json_object_put(ship);
        return 0;
    }
    if (json_object_array_add(array, ship) != 0) {
        json_object_put(ship);
        return 0;
    }
    return 1;
}

static int add_scenario(struct json_object *document, unsigned index)
{
    const struct Scenario *source = &_scenarios[index];
    struct json_object *ships = json_object_new_array();
    unsigned country_counts[NNATION] = {0};
    size_t i;
    int success;

    if (ships == NULL || source->name == NULL || source->ship == NULL ||
        source->vessels == 0 || source->vessels > NSHIP ||
        source->winddir < dir_N || source->winddir > dir_NW) {
        if (ships != NULL)
            json_object_put(ships);
        return 0;
    }
    for (i = 0; i < source->vessels; ++i) {
        const struct ScenarioShip *ship = &source->ship[i];
        unsigned stern_number;

        if (ship->nationality >= NNATION) {
            json_object_put(ships);
            return 0;
        }
        stern_number = country_counts[ship->nationality]++;
        if (stern_number > 9 ||
            !add_ship(ships, ship, stern_number)) {
            json_object_put(ships);
            return 0;
        }
    }
    success =
        add_int(document, "id", (int)index) &&
        add_string(document, "name", source->name) &&
        add_string(document, "wind_from", headings[source->winddir]) &&
        add_int(document, "wind_speed", source->windspeed) &&
        add_int(document, "wind_change", source->windchange) &&
        add_int(document, "vessels", source->vessels);
    if (!success) {
        json_object_put(ships);
        return 0;
    }
    if (!add(document, "ships", ships))
        return 0;
    return 1;
}

static void scenario_slug(const char *name, char *slug, size_t capacity)
{
    size_t output = 0;
    int separator = 0;

    while (*name != '\0' && output + 1 < capacity) {
        unsigned char ch = (unsigned char)*name++;

        if ((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
            (ch >= '0' && ch <= '9')) {
            if (separator && output > 0 && output + 1 < capacity)
                slug[output++] = '-';
            separator = 0;
            slug[output++] = (char)tolower(ch);
        } else {
            separator = 1;
        }
    }
    while (output > 0 && slug[output - 1] == '-')
        --output;
    slug[output] = '\0';
}

static int write_scenario(const char *directory, unsigned index,
                          struct json_object *scenario)
{
    char slug[80];
    char path[512];
    char temporary[520];
    const char *name;
    const char *json;
    FILE *file;
    int written;
    int failed = 0;

    name = json_object_get_string(
        json_object_object_get(scenario, "name"));
    if (name == NULL)
        return 0;
    scenario_slug(name, slug, sizeof(slug));
    written = snprintf(path, sizeof(path), "%s/%02u-%s.json",
                       directory, index, slug);
    if (written < 0 || (size_t)written >= sizeof(path))
        return 0;
    written = snprintf(temporary, sizeof(temporary), "%s.tmp", path);
    if (written < 0 || (size_t)written >= sizeof(temporary))
        return 0;
    json = json_object_to_json_string_ext(
        scenario, JSON_C_TO_STRING_PRETTY | JSON_C_TO_STRING_SPACED);
    if (json == NULL)
        return 0;
    file = fopen(temporary, "wb");
    if (file == NULL)
        return 0;
    if (fputs(json, file) == EOF || fputc('\n', file) == EOF)
        failed = 1;
    if (fclose(file) != 0)
        failed = 1;
    if (failed) {
        remove(temporary);
        return 0;
    }
    if (rename(temporary, path) != 0) {
        remove(temporary);
        return 0;
    }
    return 1;
}

int main(int argc, char **argv)
{
    struct stat status;
    unsigned i;

    if (argc != 2) {
        fprintf(stderr, "usage: %s output-directory\n", argv[0]);
        return EXIT_FAILURE;
    }
    if (mkdir(argv[1], 0755) != 0 && errno != EEXIST) {
        perror("create output directory");
        return EXIT_FAILURE;
    }
    if (stat(argv[1], &status) != 0 || !S_ISDIR(status.st_mode)) {
        fprintf(stderr, "%s is not a directory\n", argv[1]);
        return EXIT_FAILURE;
    }
    for (i = 0; i < NSCENE; ++i) {
        struct json_object *scenario = json_object_new_object();
        int success;

        if (scenario == NULL) {
            fprintf(stderr, "out of memory\n");
            return EXIT_FAILURE;
        }
        success = add_scenario(scenario, i) &&
                  write_scenario(argv[1], i, scenario);
        json_object_put(scenario);
        if (!success) {
            fprintf(stderr, "could not generate scenario %u (%s)\n",
                    i, _scenarios[i].name != NULL
                           ? _scenarios[i].name : "unnamed");
            return EXIT_FAILURE;
        }
    }
    printf("Generated %u Sail scenarios in %s\n", NSCENE, argv[1]);
    return EXIT_SUCCESS;
}
