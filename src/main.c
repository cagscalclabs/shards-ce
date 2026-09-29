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
#include <ti/getcsc.h>
#include <fileioc.h>

#include "events.h"
#include "player.h"
#include "renderer.h"
#include "level.h"

bool save_game(void);
bool load_game();

int main(void)
{
    /* TODO: Once the save schema is finalized, load the player and level
     * data from the save AppVar. Parse the sequential BSP tree data into
     * allocated nodes and leaves, restoring their links and wall data.
     */
    gfx_Begin();
    bool exit_game = false;
    bool frame_dirty = true;
    bool save_needed = false;
    uint64_t tick = 0;
    do {
        // tick_start()

        /** Begin keypress handling */
        sk_key_t key = os_GetCSC();
        if (key == sk_Right)
        {
            player.pos.r--;
            frame_dirty |= 1;
        }
        if (key == sk_Left)
        {
            player.pos.r++;
            frame_dirty |= 1;
        }
        if (key == sk_Up || key == sk_Down)
        {
            int24_t x = 0;
            int24_t z = (key == sk_Up) ? 1 : -1;
            rotate_xz(&x, &z, player.pos.r);
            player.pos.x += x;
            player.pos.z += z;
        }
        if (key == sk_Clear)
            exit_game |= 1;
        if (key == sk_Enter)
        {
            /** TODO: Check if an entity exists within 1 block in the direction
             * the player is facing.
             */
        }
        /** End keypress handling */

        /** Begin end of tick processes */
        event_dispatch();
        if (frame_dirty)
        {
            // TODO: ask beck what the last arg is and maybe for an example
            render_column_data(level.map, player.pos.x, 0, player.pos.z, player.pos.r, NULL);
        }
        tick++;
    } while (!exit_game);

exit:
    if (save_needed)
        if (!save_game())
        {
            gfx_PrintStringXY(0, 0, "error saving game");
            os_GetKey();
        }

    gfx_End();
}

bool save_game(void)
{
    /** TODO: Save:
     * 1. player struct
     * 2. level struct, including serialized BSPTree and Entity linked list
     */
}

bool load_game(void)
{
    /** TODO: Load:
     * 1. player struct into memory
     * 2. level struct, load serialized BSP and Entity list into memory
     */
}
