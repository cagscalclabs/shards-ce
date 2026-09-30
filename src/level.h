#ifndef LEVELGEN_H
#define LEVELGEN_H

#include <stdint.h>
#include <stdbool.h>
#include "renderer.h"
#include "entities.h"

typedef enum _level_type
{
    BSPTREE
} level_t;

struct LevelConfig
{

    struct
    {
        uint8_t count;
        uint8_t *data[];
    } sprite_walls;
    struct
    {

    } sprite_ceiling;
    struct
    {

    } sprite_floor;
    struct LevelPreset *preset;
};

/** Holds current level data. */
struct Level
{
    level_t type;
    uint24_t seed;
    uint24_t w, h;
    uint8_t wall_density;
    struct Entity *entity;
    void *map;
};
extern struct Level level;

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

/** @brief Contains min/max data for map generation. */
struct LevelPreset
{
    struct
    {
        uint24_t min;
        uint24_t max;
    } width;
    struct
    {
        uint24_t min;
        uint24_t max;
    } height;
    struct
    {
        uint8_t min;
        uint8_t max;
    } wall_density;
};

/** Uses inclusive preset ranges (NULL selects defaults) and the current seed. */
bool level_generate(level_t type,
                    const struct LevelPreset *preset,
                    level_gen_callback_fn callback);

void levelgen_set_seed(uint24_t seed);

/** Free all level memory. Call before generating a new level or on exit. */
void level_unload(void);

/**
 * Save the current level seed to an open file handle.
 * The level can be fully reconstructed from the seed alone.
 */
bool level_save(void *file);

/**
 * Load a level seed from an open file handle and regenerate the level.
 * @note Calls level_generate internally — level.type must be set beforehand.
 */
bool level_load(void *file);

#endif
