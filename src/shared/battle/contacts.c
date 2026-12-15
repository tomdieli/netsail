#include "contacts.h"

static int has_contact(const uint64_t contacts[NETSAIL_CONTACT_WORDS],
                       size_t other)
{
    size_t word = other / 64;
    unsigned bit = (unsigned)(other % 64);

    return (contacts[word] & (UINT64_C(1) << bit)) != 0;
}

static void set_contact(uint64_t contacts[NETSAIL_CONTACT_WORDS],
                        size_t other, int present)
{
    size_t word = other / 64;
    unsigned bit = (unsigned)(other % 64);
    uint64_t mask = UINT64_C(1) << bit;

    if (present)
        contacts[word] |= mask;
    else
        contacts[word] &= ~mask;
}

int battle_ships_are_fouled(const struct ShipView ships[], size_t ship_count,
                            size_t first, size_t second)
{
    return ships != NULL && first < ship_count && second < ship_count &&
           first != second &&
           has_contact(ships[first].fouled_with, second) &&
           has_contact(ships[second].fouled_with, first);
}

int battle_ships_are_grappled(const struct ShipView ships[], size_t ship_count,
                              size_t first, size_t second)
{
    return ships != NULL && first < ship_count && second < ship_count &&
           first != second &&
           has_contact(ships[first].grappled_with, second) &&
           has_contact(ships[second].grappled_with, first);
}

int battle_ship_is_fouled(const struct ShipView *ship)
{
    size_t word;

    if (ship == NULL)
        return 0;
    for (word = 0; word < NETSAIL_CONTACT_WORDS; ++word) {
        if (ship->fouled_with[word] != 0)
            return 1;
    }
    return 0;
}

int battle_ship_is_grappled(const struct ShipView *ship)
{
    size_t word;

    if (ship == NULL)
        return 0;
    for (word = 0; word < NETSAIL_CONTACT_WORDS; ++word) {
        if (ship->grappled_with[word] != 0)
            return 1;
    }
    return 0;
}

int battle_ship_is_snagged(const struct ShipView *ship)
{
    return ship != NULL &&
           (ship->movement.snagged || battle_ship_is_fouled(ship) ||
            battle_ship_is_grappled(ship));
}

int battle_foul_ships(struct ShipView ships[], size_t ship_count,
                      size_t first, size_t second)
{
    if (ships == NULL || first >= ship_count || second >= ship_count ||
        first == second)
        return 0;
    set_contact(ships[first].fouled_with, second, 1);
    set_contact(ships[second].fouled_with, first, 1);
    return 1;
}

int battle_unfoul_ships(struct ShipView ships[], size_t ship_count,
                        size_t first, size_t second)
{
    if (ships == NULL || first >= ship_count || second >= ship_count ||
        first == second ||
        !battle_ships_are_fouled(ships, ship_count, first, second))
        return 0;
    set_contact(ships[first].fouled_with, second, 0);
    set_contact(ships[second].fouled_with, first, 0);
    return 1;
}

int battle_grapple_ships(struct ShipView ships[], size_t ship_count,
                         size_t first, size_t second)
{
    if (ships == NULL || first >= ship_count || second >= ship_count ||
        first == second)
        return 0;
    set_contact(ships[first].grappled_with, second, 1);
    set_contact(ships[second].grappled_with, first, 1);
    return 1;
}

int battle_ungrapple_ships(struct ShipView ships[], size_t ship_count,
                           size_t first, size_t second)
{
    if (ships == NULL || first >= ship_count || second >= ship_count ||
        first == second ||
        !battle_ships_are_grappled(ships, ship_count, first, second))
        return 0;
    set_contact(ships[first].grappled_with, second, 0);
    set_contact(ships[second].grappled_with, first, 0);
    return 1;
}

