#ifndef EVENTS_H
#define EVENTS_H

#include <stdint.h>

enum _event_types {
    EV_TEXT,
    EV_ACTION
};

enum _events_list
{
    SANITY_FRACTURE,
    SHARD_COLLECTED,
    EV_GAMEOVER,
    EV_NUM_EVENTS
};

typedef void (*event_action_fn)(void *ctx);

struct text_event_data {
    uint8_t lines;
    const char **string;
};

struct action_event_data {
    event_action_fn action_fn;
};

struct event {
    uint8_t type;
    union
    {
        struct text_event_data text;
        struct action_event_data action;
    } data;
};

#endif