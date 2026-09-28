#ifndef EVENTS_H
#define EVENTS_H

#include <stdint.h>

typedef void (*event_callback_fn)(void *ctx);

/**
 * @brief Push an event to the event queue
 * @param timeout   Time, in ms.
 * @param callback  Function to run after @b timeout ms.
 * @param ctx       Opague pointer to pass to @b callback.
 */
bool event_push(uint32_t timeout,
                event_callback_fn callback,
                void *ctx);

/** @brief Resolve all events on the queue
 * @note should only be called once per tick
 */
void event_dispatch(void);

event_callback_fn player_fracture_sanity_fn;
event_callback_fn render_gameover_text_fn;
event_callback_fn shard_collected_fn;

#endif