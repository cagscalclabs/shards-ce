/*
 *--------------------------------------
 * Program Name: SHARDS
 * Author: Anthony Cagliano
 * License: 
 * Description:
 *--------------------------------------
*/

#include <stdint.h>
#include <stdbool.h>

struct vector {
    uint8_t x, y;
    uint8_t theta;
};

struct Entity {
    uint8_t entity_type;
    struct vector pos;
    void (*move)(uint8_t);
    void (*interact)(void);
};

struct Player
{
    uint8_t entity_type;
    struct vector pos;
    void (*move)(uint8_t);
    void (*turn)(uint8_t);
    void (*interact)(void);
    unsigned int sanity;
};

struct Tile {

};

int main(void)
{
    gfx_Begin();
    bool exit_game = false;
    uint64_t tick = 0;
    do {
        // tick_start()
        // render
        // keypresses
        // tick_end();
        tick++;
    } while(!exit_game);

exit:
    gfx_End();
}
