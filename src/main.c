/*
 *--------------------------------------
 * Program Name: SHARDS
 * Author: Anthony Cagliano
 * Author: Adam "beckadamtheinventor" Beckingham
 * License: 
 * Description:
 *--------------------------------------
*/

#include <stdint.h>
#include <stdbool.h>
#include <graphx.h>

#include "events.h"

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

        /** End of tick processes */
        event_dispatch();
        tick++;
    } while(!exit_game);

exit:
    gfx_End();
}

void player_move_fn(uint8_t direction)
{
}

void player_turn_fn(uint8_t direction)
{
}

void player_interact_fn(void)
{
}