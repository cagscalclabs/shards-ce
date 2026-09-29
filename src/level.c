#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "level.h"

struct Level level = {0};
uint24_t g_seed;

/* ── Dynamic memory pools ────────────────────────────────────────────────── */

static BSPTree *node_pool;
static BSPLeaf *leaf_pool;
static WallSegment *wall_pool;

static uint24_t node_pool_size;
static uint24_t leaf_pool_size;
static uint24_t wall_pool_size;

static uint24_t node_count;
static uint24_t leaf_count;
static uint24_t wall_count;

static bool pools_alloc(uint24_t width, uint24_t height, uint8_t wall_density)
{
    uint24_t splits = width + height; /* upper bound on total splits  */
    node_pool_size = 2 * splits;      /* internal nodes + leaf nodes  */
    leaf_pool_size = splits;          /* ~half the nodes are leaves    */
    wall_pool_size = (uint24_t)((uint32_t)splits * wall_density / 255) + 1;

    node_pool = malloc(node_pool_size * sizeof(BSPTree));
    leaf_pool = malloc(leaf_pool_size * sizeof(BSPLeaf));
    wall_pool = malloc(wall_pool_size * sizeof(WallSegment));

    if (!node_pool || !leaf_pool || !wall_pool)
    {
        free(node_pool);
        node_pool = NULL;
        free(leaf_pool);
        leaf_pool = NULL;
        free(wall_pool);
        wall_pool = NULL;
        return false;
    }
    memset(node_pool, 0, node_pool_size * sizeof(BSPTree));
    memset(leaf_pool, 0, leaf_pool_size * sizeof(BSPLeaf));
    memset(wall_pool, 0, wall_pool_size * sizeof(WallSegment));
    return true;
}

static void pools_free(void)
{
    free(node_pool);
    node_pool = NULL;
    free(leaf_pool);
    leaf_pool = NULL;
    free(wall_pool);
    wall_pool = NULL;
}

/* ── Pool allocators ─────────────────────────────────────────────────────── */

static BSPTree *alloc_node(void)
{
    if (node_count >= node_pool_size)
        return NULL;
    return &node_pool[node_count++];
}

static BSPLeaf *alloc_leaf(void)
{
    if (leaf_count >= leaf_pool_size)
        return NULL;
    return &leaf_pool[leaf_count++];
}

static WallSegment *alloc_wall(void)
{
    if (wall_count >= wall_pool_size)
        return NULL;
    return &wall_pool[wall_count++];
}

/* ── Simple LCG RNG (no stdlib rand; deterministic from seed) ────────────── */

static uint24_t rng_state;

static void rng_seed(uint24_t seed)
{
    rng_state = seed ? seed : 1;
}

static uint8_t rng_u8(void)
{
    rng_state = rng_state * 1664525u + 1013904223u;
    return (uint8_t)(rng_state >> 8);
}

/* ── BSP generation ──────────────────────────────────────────────────────── */

/*
 * Recursively partition [x0,x1) x [z0,z1).
 * depth alternates the split axis: even = X split, odd = Z split.
 * wall_density: 0 = no walls, 255 = wall on every split.
 * callback fires after each split (may be NULL).
 */
static BSPTree *bsp_partition(
    uint24_t x0, uint24_t z0,
    uint24_t x1, uint24_t z1,
    uint8_t depth,
    uint8_t wall_density,
    level_gen_callback_fn callback)
{
    uint24_t width  = x1 - x0;
    uint24_t height = z1 - z0;

    /* Stop splitting when the region is too small (1 unit each axis) */
    bool split_x = (depth & 1) == 0;
    uint24_t span = split_x ? width : height;
    if (span < 2)
    {
        /* Emit a leaf */
        BSPLeaf *leaf = alloc_leaf();
        if (!leaf) return NULL;
        leaf->floor   = rng_u8();
        leaf->ceiling = rng_u8();
        leaf->walls   = NULL;
        BSPTree *node = alloc_node();
        if (!node) return NULL;
        node->split = 0;   /* 0 => leaf, per renderer convention */
        node->left  = leaf;
        node->right = NULL;
        return node;
    }

    /* Pick a split point in the middle third to avoid degenerate slivers */
    uint24_t third = span / 3;
    uint24_t split_offset = third + (rng_u8() % (third + 1));
    uint24_t split_val = (split_x ? x0 : z0) + split_offset;

    BSPTree *node = alloc_node();
    if (!node) return NULL;
    node->split = split_val;

    /* Recurse */
    if (split_x)
    {
        node->left  = bsp_partition(x0, z0, split_val, z1, depth + 1, wall_density, callback);
        node->right = bsp_partition(split_val, z0, x1, z1, depth + 1, wall_density, callback);
    }
    else
    {
        node->left  = bsp_partition(x0, z0, x1, split_val, depth + 1, wall_density, callback);
        node->right = bsp_partition(x0, split_val, x1, z1, depth + 1, wall_density, callback);
    }

    /* Place a wall on this partition boundary if density check passes */
    if (rng_u8() < wall_density)
    {
        WallSegment *wall = alloc_wall();
        if (wall)
        {
            if (split_x)
            {
                wall->x1 = split_val; wall->z1 = z0;
                wall->x2 = split_val; wall->z2 = z1;
            }
            else
            {
                wall->x1 = x0; wall->z1 = split_val;
                wall->x2 = x1; wall->z2 = split_val;
            }
            /* Default wall colors — caller may patch these after generation */
            wall->top    = 0x0F00;
            wall->middle = 0x0700;
            wall->bottom = 0x0800;

            /* Attach to leaf on left subtree (simple heuristic) */
            if (node->left)
            {
                BSPTree *left = (BSPTree *)node->left;
                if (left->split == 0 && left->left)
                {
                    BSPLeaf *leaf = (BSPLeaf *)left->left;
                    wall->x2 = wall->x1; /* terminate wall list with sentinel */
                    leaf->walls = wall;
                }
            }
        }
    }

    if (callback)
        callback(node, depth);

    return node;
}

/* ── Public API ──────────────────────────────────────────────────────────── */

bool level_bsptree_generate(
    uint24_t width,
    uint24_t height,
    uint8_t wall_density,
    uint24_t seed,
    level_gen_callback_fn callback)
{
    pools_free(); /* release any previous level */

    if (!pools_alloc(width, height, wall_density))
        return false;

    node_count = 0;
    leaf_count = 0;
    wall_count = 0;

    rng_seed(seed);

    BSPTree *root = bsp_partition(0, 0, width, height, 0, wall_density, callback);
    if (!root)
    {
        pools_free();
        return false;
    }

    level.map = root;
    return true;
}

typedef enum _level_type
{
    BSPTREE
} level_t;

bool level_generate(level_t type,
                    uint24_t width,
                    uint24_t height,
                    uint8_t wall_density,
                    level_gen_callback_fn callback)
{
    switch (type)
    {
    case BSPTREE:
        return level_bsptree_generate(width, height, wall_density, g_seed, callback);
    default:
        return false;
    }
}

void levelgen_set_seed(uint24_t seed)
{
    g_seed = seed;
}

void level_unload(void)
{
    pools_free();
    level.map = NULL;
}
