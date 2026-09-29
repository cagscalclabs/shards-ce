#ifndef COORDINATES_H
#define COORDINATES_H

#include <stdint.h>

typedef struct coordinate
{
    uint24_t x, z;
} coordinate_t;

typedef struct vector
{
    uint24_t x, z;
    uint8_t r;
} vector_t;

#endif