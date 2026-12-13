#ifndef GRAPHICS_H
#define GRAPHICS_H

#include <stdint.h>

enum color_options_mode
{
    COLOR_PICKER,
    TEXTURE
};

struct ColorOptions
{
    uint8_t mode;
    union
    {
        struct
        {
            uint8_t count;
            uint8_t *colors;
            uint8_t *probs;
        } picker;
        struct
        {
            uint8_t *sprite;
        } texture;
    } data;
};

struct LevelColors
{
    struct ColorOptions *ceiling;
    struct ColorOptions *walls;
    struct ColorOptions *floor;
};

/* –– Level Structs –––––––––––––––––––––––––––––––– */
extern struct LevelColors *levels[];

#endif