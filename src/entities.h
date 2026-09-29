#ifndef ENTITIES_H
#define ENTITIES_H

#include <stdint.h>
#include "coordinates.h"

struct Entity
{
    uint8_t entity_type;
    coordinate_t pos;
    struct Entity *next;
};

enum _entity_types {
    ENTITY_NONE
};

#define MAX_ENTITIES 10

#endif