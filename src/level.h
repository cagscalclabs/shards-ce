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

typedef enum _level_type
{
    BSPTREE
} level_t;

/**
 * Callback fired after each BSP split during generation.
 * @param node  The node just created.
 * @param depth Current tree depth (0 = root split).
 */
typedef void (*level_gen_callback_fn)(BSPTree *node, uint8_t depth);

/**
 * Generate a BSP level into the static node/leaf/wall pools.
 * @param width        Map width in world units.
 * @param height       Map height in world units.
 * @param wall_density 0 = no walls on splits, 255 = wall on every split.
 * @param seed         RNG seed; use a different value per level.
 * @param callback     Called after each split (may be NULL).
 * @return false if a pool overflows (reduce size or increase pool constants).
 */
bool level_bsptree_generate(
    uint24_t width,
    uint24_t height,
    uint8_t wall_density,
    uint24_t seed,
    level_gen_callback_fn callback);

/** Convenience wrapper — uses the seed set by levelgen_set_seed. */
bool level_generate(level_t type,
                    uint24_t width,
                    uint24_t height,
                    uint8_t wall_density,
                    level_gen_callback_fn callback);

void levelgen_set_seed(uint24_t seed);

/** Free all level memory. Call before generating a new level or on exit. */
void level_unload(void);

#endif
