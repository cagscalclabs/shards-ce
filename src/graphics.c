#include <stdint.h>
#include <sys/util.h>
#include "graphics.h"

/** –– Game Palette –––––––––––––––––––––––––––––––––––– */

uint8_t palette[] = {
    /**
     * Main game palette.
     */
};

/** –– Ceiling Color Groups –––––––––––––––––––––––––––– */
uint8_t ceiling_general[] = {

};

uint8_t ceiling_industrial[] = {

};

uint8_t ceiling_ocean[] = {

};

/** –– Wall Color Groups –––––––––––––––––––––––––––– */
uint8_t wall_level0[] = {

};

uint8_t wall_plants[] = {

};

uint8_t wall_pools[] = {

};

uint8_t wall_industrial[] = {

};

uint8_t wall_stone[] = {

};

uint8_t wall_wooden[] = {

};

uint8_t wall_tech[] = {

};

uint8_t wall_glitch[] = {

};

uint8_t wall_void[] = {

};

uint8_t wall_bookshelves[] = {

};

/** –– Floor Color Groups –––––––––––––––––––––––––––– */
uint8_t floor_level0[] = {

};

uint8_t floor_plants[] = {

};

uint8_t floor_pools[] = {

};

uint8_t floor_industrial[] = { // stone could be share this floor type

};

uint8_t floor_wooden[] = {

};

uint8_t floor_tech[] = {

};

uint8_t floor_glitch[] = {

};

uint8_t floor_void[] = {

};

uint8_t colorlist_select(struct ColorList *colorlist) {
    if (!colorlist->probs)
        return colorlist->colors[random() % colorlist->count];
    for (int8_t i = colorlist->count - 1; i > 0; i--) {
        if (random() % 100 < colorlist->probs[i])
            return colorlist->colors[i];
    }
    return colorlist->colors[0];
}

struct LevelColors colors_level0 = {
    .ceiling = {
        .count = sizeof(ceiling_general),
        .colors = ceiling_general,
        .probs = NULL},
    .wall = {.count = sizeof(wall_level0), .colors = wall_level0, .probs = NULL},
    .floor = {.count = sizeof(floor_level0), .colors = floor_level0, .probs = NULL}};

struct LevelColors colors_the_library = {
    .ceiling = {
        .count = sizeof(ceiling_general),
        .colors = ceiling_general,
        .probs = NULL},
    .wall = {.count = sizeof(wall_level0), .colors = wall_level0, .probs = NULL},
    .floor = {.count = sizeof(floor_level0), .colors = floor_level0, .probs = NULL}};

struct LevelColors colors_the_end = {
    .ceiling = {
        .count = sizeof(ceiling_general),
        .colors = ceiling_general,
        .probs = NULL},
    .wall = {.count = sizeof(wall_level0), .colors = wall_level0, .probs = NULL},
    .floor = {.count = sizeof(floor_level0), .colors = floor_level0, .probs = NULL}};

struct LevelColors colors_infinite_staircase = {
    .ceiling = {
        .count = sizeof(ceiling_general),
        .colors = ceiling_general,
        .probs = NULL},
    .wall = {.count = sizeof(wall_level0), .colors = wall_level0, .probs = NULL},
    .floor = {.count = sizeof(floor_level0), .colors = floor_level0, .probs = NULL}};

struct LevelColors colors_run_for_your_life = {
    .ceiling = {
        .count = sizeof(ceiling_general),
        .colors = ceiling_general,
        .probs = NULL},
    .wall = {.count = sizeof(wall_level0), .colors = wall_level0, .probs = NULL},
    .floor = {.count = sizeof(floor_level0), .colors = floor_level0, .probs = NULL}};

struct LevelColors colors_the_void = {
    .ceiling = {
        .count = sizeof(ceiling_general),
        .colors = ceiling_general,
        .probs = NULL},
    .wall = {.count = sizeof(wall_level0), .colors = wall_level0, .probs = NULL},
    .floor = {.count = sizeof(floor_level0), .colors = floor_level0, .probs = NULL}};

struct LevelColors *levels[] = {
    &colors_level0,
    &colors_the_library,
    &colors_the_end,
    &colors_infinite_staircase,
    &colors_run_for_your_life,
    &colors_the_void};
