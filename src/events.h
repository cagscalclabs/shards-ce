#ifndef EVENTS_H
#define EVENTS_H

#include <stdint.h>

enum event_class
{
    EV_TEXT,
    EV_ACTION
};

enum event_type
{
    EV_SINGLE,
    EV_INTERVAL,
    EV_TIMEOUT
};

enum events_list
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

struct Event
{
    uint8_t type;
    union
    {
        struct text_event_data text;
        struct action_event_data action;
    } data;
};

/**
 * @brief Push an event to the event queue
 * @param type      One of enum @b event_type
 * @param timeout   Time, in ms.
 * @param event     Event data struct.
 * @param data      Opague pointer to event data.
 * @note In EV_SINGLE, timeout is ignored and the event runs
 * during the @b event_dispatch call for that tick.
 * @note In EV_TIMEOUT, the event runs after @b timeout ms and
 * then is deleted.
 * @note In EV_INTERVAL, the event runs after @b timeout ms and
 * then repeats every @b timeout ms.
 */
void event_push(uint8_t type,
                uint32_t timeout,
                struct Event *event,
                void *data);

/** @brief Resolve all events on the queue
 * @note should only be called once per tick
 */
void event_dispatch(void);

#endif