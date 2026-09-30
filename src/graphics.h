#ifndef GRAPHICS_H
#define GRAPHICS_H

#include <stdint.h>

struct ColorList {
    uint8_t count;
    uint8_t *colors;
    uint8_t *probs;
};

struct LevelColors {
    struct ColorList ceiling;
    struct ColorList wall;
    struct ColorList floor;
};

uint8_t colorlist_select(struct ColorList *colorlist);

// TODO: Define all colors in color groups.
/** –– Ceiling Color Groups –––––––––––––––––––––––––––– */
extern uint8_t ceiling_general[];
extern uint8_t ceiling_industrial[];
extern uint8_t ceiling_ocean[];

/** –– Wall Color Groups –––––––––––––––––––––––––––– */
extern uint8_t walls_level0[];
extern uint8_t walls_plants[];
extern uint8_t walls_pools[];
extern uint8_t walls_industrial[];
extern uint8_t walls_stone[];
extern uint8_t walls_wooden[];
extern uint8_t walls_tech[];
extern uint8_t walls_glitch[];
extern uint8_t walls_void[];

/** –– Floor Color Groups –––––––––––––––––––––––––––– */
extern uint8_t floor_level0[];
extern uint8_t floor_plants[];
extern uint8_t floor_pools[];
extern uint8_t floor_industrial[];
extern uint8_t floor_wooden[];
extern uint8_t floor_tech[];
extern uint8_t floor_glitch[];
extern uint8_t floor_void[];
extern uint8_t floor_ocean[];

#endif