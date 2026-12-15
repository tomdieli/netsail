#include "movement.h"

#include <ctype.h>

static int parse_movement(const char *text)
{
    const unsigned char *p;
    char previous = '\0';
    int has_operation = 0;

    if (text == NULL)
        return 0;
    p = (const unsigned char *)text;

    for (; *p != '\0'; ++p) {
        if (isspace(*p))
            continue;
        if (*p >= '1' && *p <= '7') {
            if (previous == 'F')
                return 0;
            previous = 'F';
        } else if (*p == 'l' || *p == 'r') {
            if (previous == 'T')
                return 0;
            previous = 'T';
        } else if (*p == 'b') {
            previous = 'B';
        } else if (*p == 'd' || *p == '0') {
            if (has_operation)
                return 0;
            while (*++p != '\0') {
                if (!isspace(*p))
                    return 0;
            }
            return 1;
        } else {
            return 0;
        }
        has_operation = 1;
    }
    return has_operation;
}

int movement_is_valid(const char *text)
{
    return parse_movement(text);
}
