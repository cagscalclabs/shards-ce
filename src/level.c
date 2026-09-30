#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "level.h"

struct Level level = {0};
uint24_t g_seed;

static const struct LevelPreset default_preset = {
    .width = {.min = 96, .max = 128},
    .height = {.min = 96, .max = 128},
    .wall_density = {.min = 32, .max = 128},
};

/* –– Level Data –––––––––––––––––––––––––––––––––––––––––––––– */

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

bool level_generate(level_t type,
                    const struct LevelPreset *preset,
                    level_gen_callback_fn callback)
{
    const struct LevelPreset *g_preset = preset ? preset : &default_preset;
    if (g_preset->width.min == 0 || g_preset->height.min == 0 ||
        g_preset->width.min > g_preset->width.max ||
        g_preset->height.min > g_preset->height.max ||
        g_preset->wall_density.min > g_preset->wall_density.max)
        return false;

    uint24_t width = g_preset->width.min + random() % (g_preset->width.max - g_preset->width.min + 1);
    uint24_t height = g_preset->height.min + random() % (g_preset->height.max - g_preset->height.min + 1);
    uint8_t wall_density = g_preset->wall_density.min + random() % (g_preset->wall_density.max - g_preset->wall_density.min + 1);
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

/* Size of the level struct fields we persist — excludes the map pointer */
#define LEVEL_SAVE_SIZE (sizeof(level_t) + sizeof(uint24_t) * 3 + sizeof(uint8_t) + sizeof(void *))

bool level_save(void *file)
{
    FILE *f = (FILE *)file;
    if (!f)
        return false;

    /* Write level metadata (type, seed, w, h, wall_density) — skip map/entity pointers */
    if (fwrite(&level.type, sizeof(level.type), 1, f) != 1)
        return false;
    if (fwrite(&level.seed, sizeof(level.seed), 1, f) != 1)
        return false;
    if (fwrite(&level.w, sizeof(level.w), 1, f) != 1)
        return false;
    if (fwrite(&level.h, sizeof(level.h), 1, f) != 1)
        return false;
    if (fwrite(&level.wall_density, sizeof(level.wall_density), 1, f) != 1)
        return false;

    /* Walk entity linked list — write count then each entity */
    uint8_t entity_count = 0;
    for (struct Entity *e = level.entity; e; e = e->next)
        entity_count++;
    if (fwrite(&entity_count, sizeof(entity_count), 1, f) != 1)
        return false;
    for (struct Entity *e = level.entity; e; e = e->next)
    {
        /* Write entity fields only — skip the next pointer */
        if (fwrite(&e->entity_type, sizeof(e->entity_type), 1, f) != 1)
            return false;
        if (fwrite(&e->pos, sizeof(e->pos), 1, f) != 1)
            return false;
    }

    return true;
}

bool level_load(void *file)
{
    FILE *f = (FILE *)file;
    if (!f)
        return false;

    /* Read level metadata */
    if (fread(&level.type, sizeof(level.type), 1, f) != 1)
        return false;
    if (fread(&level.seed, sizeof(level.seed), 1, f) != 1)
        return false;
    if (fread(&level.w, sizeof(level.w), 1, f) != 1)
        return false;
    if (fread(&level.h, sizeof(level.h), 1, f) != 1)
        return false;
    if (fread(&level.wall_density, sizeof(level.wall_density), 1, f) != 1)
        return false;

    /* Regenerate map from saved parameters */
    levelgen_set_seed(level.seed);
    const struct LevelPreset saved_preset = {
        .width = {.min = level.w, .max = level.w},
        .height = {.min = level.h, .max = level.h},
        .wall_density = {.min = level.wall_density, .max = level.wall_density},
    };
    if (!level_generate(level.type, &saved_preset, NULL))
        return false;

    /* Read entities and rebuild linked list */
    uint8_t entity_count;
    if (fread(&entity_count, sizeof(entity_count), 1, f) != 1)
        return false;
    level.entity = NULL;
    struct Entity *prev = NULL;
    for (uint8_t i = 0; i < entity_count; i++)
    {
        struct Entity *e = malloc(sizeof(struct Entity));
        if (!e)
            return false;
        if (fread(&e->entity_type, sizeof(e->entity_type), 1, f) != 1)
        {
            free(e);
            return false;
        }
        if (fread(&e->pos, sizeof(e->pos), 1, f) != 1)
        {
            free(e);
            return false;
        }
        e->next = NULL;
        if (prev)
            prev->next = e;
        else
            level.entity = e;
        prev = e;
    }

    return true;
}
