#include <stdint.h>
#include "events.h"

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
struct event sanity_fracture = {
    .type = EV_ACTION,
    .data.action = {
        .action_fn = player_fracture_sanity}};

struct event shard_collected = {
    .type = EV_TEXT,
    .data.text = {
        .lines = 7,
        .string = shard_collected_text}};

struct event game_over = {
    .type = EV_TEXT,
    .data.text = {
        .lines = 1,
        .string = game_over_text}};

/** Events List */
struct event_data *events[EV_NUM_EVENTS] = {
    &sanity_fracture,
    &shard_collected,
    &game_over};

/** Event Dispatcher */
void event_dispatch(struct event *ev)
{
    if (!ev)
        return;
    switch (ev->type)
    {
    case EV_TEXT:
    {
        struct text_event_data *t_ev = &ev->data.text;
        for (uint8_t i = 0; i < t_ev->lines; i++)
            display_string(t_ev->string[i]);
        break;
    }
    case EV_ACTION:
        break;
    }
}

/** Event Functions */

void player_fracture_sanity(NULL)
{
}