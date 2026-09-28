#include <stdbool.h>
#include <stdint.h>
#include "events.h"
#include "player.h"

/** Text Elements */
const char *game_over_text[7] = {
    "As the darkness closes around you...",
    "You find yourself strangely at peace.",
    "You can't remember what you were running from.",   "You can't remember why you were running.",
    "There is no reality.",
    "There is only...",
    "Void."
};

const char *shard_collected_text[1] = {
    "Your thoughts become a bit clearer."};

/** Forward Declarations (for structs) */
event_action_fn player_fracture_sanity;

/** Structs */
struct Event sanity_fracture = {
    .type = EV_ACTION,
    .data.action = {
        .action_fn = player_fracture_sanity}};

struct Event shard_collected = {
    .type = EV_TEXT,
    .data.text = {
        .lines = 7,
        .string = shard_collected_text}};

struct Event game_over = {
    .type = EV_TEXT,
    .data.text = {
        .lines = 1,
        .string = game_over_text}};

/** Events List */
struct Event *events[EV_NUM_EVENTS] = {
    &sanity_fracture,
    &shard_collected,
    &game_over};

struct EventQueue
{
    uint8_t type;
    uint32_t timeout;
    uint32_t now;
    struct Event *event;
    void *data;
};

#define EVENTS_QUEUE_MAX 256
struct EventQueue event_queue[EVENTS_QUEUE_MAX] = {0};
uint8_t ev_write_idx = 0;
uint8_t ev_read_idx = 0;
uint8_t ev_queue_len = 0;

void event_push(uint8_t type,
                uint32_t timeout,
                struct Event *event,
                void *data)
{
    if (event == NULL)
        return;

    // populate struct fields
    struct EventQueue qtmp = {
        .type = type,
        .timeout = timeout,
        .now = clock(),
        .event = event,
        .data = data};

    // copy into queue
    memcpy(&event_queue[ev_write_idx++], &qtmp, sizeof(struct EventQueue));

    ev_queue_len++; // update queue length
}

/** Event Dispatcher */
void event_dispatch(void)
{
    for (;
         ev_queue_len > 0;
         ev_read_idx++, ev_queue_len--)
    {
        struct EventQueue *q = &event_queue[ev_read_idx];
        struct Event *e = q->event;
        if (!e)
            return;
        if (q->type == EV_TIMEOUT || q->type == EV_INTERVAL)
        {
            // if type is timeout, see if time elapsed
            if (clock() - q->now < q->timeout)
            {
                event_push(q->type,
                           q->timeout - (clock() - q->now),
                           e,
                           q->data);
                continue;
            }
        }
        switch (e->type)
        {
        case EV_TEXT:
        {
            struct text_event_data *t_ev = &e->data.text;
            for (uint8_t i = 0; i < t_ev->lines; i++)
                display_string(t_ev->string[i]);
            break;
        }
        case EV_ACTION:
            e->data.action.action_fn(q->data);
            break;
        }
    }
}

/** Event Functions */

void player_fracture_sanity(void *arg)
{
    struct Player *player = (struct Player *)arg;
    player->sanity.shards--;
    player->sanity.sanity = 0;
    switch (player->sanity.shards)
    {
    case 0:
        // do Level The Void transition
        break;
    case 1:
        // do Level ! transition
        break;
    default:
        // do generic random level selection
    }
}
