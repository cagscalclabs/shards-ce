#ifndef GRAPHICS_H
#define GRAPHICS_H

#include <stdint.h>

struct ColorList {
    uint8_t count;
    uint8_t *colors;
    uint8_t *probs;
};

struct LevelColors
{
    struct ColorList ceiling;
    struct ColorList wall;
    struct ColorList floor;
};

uint8_t colorlist_select(struct ColorList *colorlist);

/* –– Level Structs –––––––––––––––––––––––––––––––– */
extern struct LevelColors *levels[];

#endif