/*
 *--------------------------------------
 * Program Name: SHARDS
 * Author: Anthony Cagliano
 * Author: Adam "beckadamtheinventor" Beckingham
 * License: 
 * Description:
 *--------------------------------------
*/

#include <ti/getcsc.h>
#include <sys/util.h>
#include <sys/rtc.h>

#include <stdint.h>
#include <stdbool.h>
#include <graphx.h>
#include <fileioc.h>

#include "events.h"
#include "player.h"
#include "renderer.h"
#include "level.h"

bool save_game(void);
bool load_game(void);
const char *savename = "Shards";

int main(void)
{
    srandom(rtc_Time());
    gfx_Begin();
    if (!load_game())
        init_new_game();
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
            frame_dirty |= 1;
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
    bool status = false;
    FILE *f;
    f = fopen(savename, "w+");
    if (!f)
        return false;

    // save player first
    if (fwrite(&player, sizeof(struct Player), 1, f) != 1)
        goto error;

    // then save level
    if (!level_save(f))
        goto error;

    status = true;
error:
    fclose(f);
    return status;
}

bool load_game(void)
{
    bool status = false;
    FILE *f;
    f = fopen(savename, "r");
    if (!f)
        return false;

    // read player struct
    if (fread(&player, sizeof(struct Player), 1, f) != 1)
        goto error;

    // load level params from save
    if (level_load(f))
        goto error;

    status = true;
error:
    fclose(f);
    return status;
}

void init_new_game(void)
{
    /** TODO: Init new game.
     * Figure out what things need to be set to default values and do it.
     */
}