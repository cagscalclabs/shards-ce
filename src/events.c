#include <stdbool.h>
#include <stdint.h>
#include <sys/util.h>
#include "events.h"
#include "player.h"
#include "level.h"

/** Event struct */
struct Event
{
    uint32_t timeout;
    uint32_t now;
    event_callback_fn callback;
    void *ctx;
};

#define EVENTS_QUEUE_MAX 256
struct Event event_queue[EVENTS_QUEUE_MAX] = {0};
uint8_t ev_write_idx = 0;
uint8_t ev_read_idx = 0;
uint8_t ev_queue_len = 0;

level_gen_callback_fn glitch_screen_fn;

bool event_push(uint32_t timeout,
                event_callback_fn callback,
                void *ctx)
{
    if (!callback)
        return;

    // populate struct fields
    struct Event ev = {
        .timeout = timeout,
        .now = clock(),
        .callback = callback,
        .ctx = ctx};

    // copy into queue
    memcpy(&event_queue[ev_write_idx++], &ev, sizeof(struct Event));

    ev_queue_len++; // update queue length
}

/** Event Dispatcher */
void event_dispatch(void)
{
    for (;
         ev_queue_len > 0;
         ev_read_idx++, ev_queue_len--)
    {
        struct Event *ev = &event_queue[ev_read_idx];

        // if timeout is not elapsed
        // push event again with new remaining time
        uint32_t time_elapsed = clock() - ev->now;
        if (time_elapsed < ev->timeout)
        {
            event_push(ev->timeout - time_elapsed,
                       ev->callback,
                       ev->ctx);
            continue;
        }
        ev->callback(ev->ctx);
    }
}

/** Event Functions */

void ev_render_text(const char **strings, uint8_t count)
{
    for (uint8_t idx = 0; idx < count; idx++)
        // replace with whatever string rendering logic is needed
        render_text(strings[idx]);
}

void player_fracture_sanity_fn(void *arg)
{
    struct Player *player = (struct Player *)arg;
    player->sanity.shards--;
    player->sanity.sanity = 0;
    level_unload();
    levelgen_set_seed((uint24_t)random());
    switch (player->sanity.shards)
    {
    case 0:
        // do Level The Void transition
        break;
    case 1:
        // do Level ! transition
        break;
    default:
        // 128 * 128 map, random wall density 32-128, with glitching screen effect
        level_generate(BSPTREE, NULL, glitch_screen_fn);
    }
}

void render_gameover_text_fn(void *arg)
{
    (void)arg;
    const char *strings[7] = {
        "As the darkness closes around you...",
        "You find yourself strangely at peace.",
        "You can't remember what you were running from.",
        "You can't remember why you were running.",
        "There is no reality.",
        "There is only...",
        "Void."};
    ev_render_text(strings, 7);
}

void shard_collected_fn(void *arg)
{
    (void)arg;
    const char *strings[1] = {
        "Your thoughts become a bit clearer."};
    ev_render_text(strings, 1);
}

void glitch_screen_fn(BSPTree *node, uint8_t depth)
{
    (void)node;
    (void)depth;
    // make the screen appear like the random LCD tearing glitch
    // noise generator/HSV static?
}
