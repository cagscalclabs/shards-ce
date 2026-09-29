#ifndef LEVELGEN_H
#define LEVELGEN_H

#include <stdint.h>
#include <stdbool.h>
#include "renderer.h"
#include "entities.h"

/** Holds current level data. */
struct Level
{
    int24_t num;
    BSPTree *map;
    struct Entity *entity;
};
extern struct Level level;

bool level_generate(uint8_t wall_density);

#endif