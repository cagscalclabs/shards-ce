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
uint8_t colors_ceiling_general[] = {

};

uint8_t colors_ceiling_industrial[] = {

};

uint8_t colors_ceiling_ocean[] = {

};

/** –– Wall Color Groups –––––––––––––––––––––––––––– */
uint8_t colors_wall_level0[] = {

};

uint8_t colors_wall_plants[] = {

};

uint8_t colors_wall_pools[] = {

};

uint8_t colors_wall_industrial[] = {

};

uint8_t colors_wall_stone[] = {

};

uint8_t colors_wall_wooden[] = {

};

uint8_t colors_wall_tech[] = {

};

uint8_t colors_wall_glitch[] = {

};

uint8_t colors_wall_void[] = {

};

uint8_t colors_wall_bookshelves[] = {

};

/** –– Floor Color Groups –––––––––––––––––––––––––––– */
uint8_t colors_floor_level0[] = {

};

uint8_t colors_floor_plants[] = {

};

uint8_t colors_floor_pools[] = {

};

uint8_t colors_floor_industrial[] = {
    // stone could be share this floor type

};

uint8_t colors_floor_wooden[] = {

};

uint8_t colors_floor_tech[] = {

};

uint8_t colors_floor_glitch[] = {

};

uint8_t colors_floor_void[] = {

};

/** –– Level 0 ––––––––––––––––––––––––––––––––––––––––– */
struct ColorOptions level0_ceiling = {
    .mode = COLOR_PICKER,
    .data.picker = {
        .count = sizeof(colors_ceiling_general),
        .colors = colors_ceiling_general,
        .probs = NULL}};

struct ColorOptions level0_walls = {
    .mode = COLOR_PICKER,
    .data.picker = {
        .count = sizeof(colors_wall_level0),
        .colors = colors_wall_level0,
        .probs = NULL}};

struct ColorOptions level0_floor = {
    .mode = COLOR_PICKER,
    .data.picker = {
        .count = sizeof(colors_floor_level0),
        .colors = colors_floor_level0,
        .probs = NULL}};

struct LevelColors colorinfo_level0 = {
    .ceiling = &level0_ceiling,
    .walls = &level0_walls,
    .floor = &level0_floor};

/** –– Level The Library –––––––––––––––––––– */
struct ColorOptions level_library_ceiling = {
    .mode = COLOR_PICKER,
    .data.picker = {
        .count = sizeof(colors_ceiling_industrial),
        .colors = colors_ceiling_industrial,
        .probs = NULL}};

struct ColorOptions level_library_walls = {
    .mode = TEXTURE,
    .data.texture = {
        .sprite = NULL}};

struct ColorOptions level_library_floor = {
    .mode = COLOR_PICKER,
    .data.picker = {
        .count = sizeof(colors_floor_industrial),
        .colors = colors_floor_industrial,
        .probs = NULL}};

struct LevelColors level_library_colorinfo = {
    .ceiling = &level_library_ceiling,
    .walls = &level_library_walls,
    .floor = &level_library_floor};