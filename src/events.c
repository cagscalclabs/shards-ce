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

/** Forward Declarations (for structs) */
void player_fracture_sanity(void);

/** Structs */
struct event game_over = {
    .type = EV_TEXT,
    .data.text = {.lines = 7,  .string = game_over_text}
};

struct event sanity_fracture = {
    .type = EV_ACTION,
    .data.action = {.action_fn = player_fracture_sanity}
};

/** Events List */
struct event_data *events[EV_NUM_EVENTS] = {
    &sanity_fracture,
    &game_over
};

/** Event Functions */

void player_fracture_sanity(void) {

}