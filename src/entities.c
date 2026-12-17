#include <string.h>
#include "events.h"
#include "camera.h"
#include "entities.h"
#include "tasks.h"

enum Threat threat(void) { return level.stage == RUN ? SHADOW : level.threat; }

unsigned pursuit_interval(void) {
    static const unsigned base[] = {1800, 1350, 950, 1040};
    if (level.stage == RUN) return 310 + 12 * (7 - player.lost);
    unsigned interval = base[threat()] * (12 - player.lost) / 12;
    // In the wood, every page taken brings it on faster.
    if (forest()) interval = interval * (12 - pages_taken()) / 12;
    return interval;
}

bool can_see_hunter(void) { return visible(level.hunter); }

bool hunter_moves(unsigned silence_ms) {
    switch (threat()) {
    case OBSERVER:
        return !can_see_hunter();
    case LISTENER:
        return silence_ms < 1000u + 180u * player.lost;
    case MIMIC: {
        int x = (int)(level.hunter % SIZE) - (int)(player.pos % SIZE);
        int y = (int)(level.hunter / SIZE) - (int)(player.pos / SIZE);
        int range = 3 + player.lost;
        return x * x + y * y <= range * range;
    }
    default:
        return true;
    }
}

// The hunter steps a tile at a time, but is seen to cross the gap: drawn
// trailing back toward the tile it left, closing the distance over a moment.
static unsigned glide_from, glide_to, glide_ms;

static unsigned glide_length(void) {
    unsigned interval = pursuit_interval();
    return interval < 600 ? interval : 600;
}

void glide_tick(unsigned ms) {
    if (glide_ms < 60000) glide_ms += ms;
}

bool gliding(void) { return level.hunter && level.hunter == glide_to && glide_ms < glide_length(); }

void glide_offset(int *x, int *y) {
    *x = *y = 0;
    if (!gliding()) return;
    int dx = (int)(glide_from % SIZE) - (int)(glide_to % SIZE), dy = (int)(glide_from / SIZE) - (int)(glide_to / SIZE);
    // Anything but one step (a respawn, the window sliding) just appears.
    if (dx * dx + dy * dy != 1) return;
    int left = (int)(glide_length() - glide_ms) * 128 / (int)glide_length();
    *x = dx * left;
    *y = dy * left;
}

// Search out from the player. Stop as soon as we know the hunter's next tile.
void pursue(void) {
    uint8_t *seen = mark;
    memcpy(seen, level.map, CELLS);
    queue[0] = player.pos;
    seen[player.pos] = 1;
    unsigned end = 1;
    for (unsigned head = 0; head < end; ++head) {
        unsigned p = queue[head];
        for (unsigned d = 0; d < 4; ++d) {
            unsigned n = p + delta[d];
            if (seen[n]) continue;
            if (n == level.hunter) {
                // Caught: it stops a step away, so you see what found you.
                if (p == player.pos) {
                    begin_rift(RIFT_GRAB);
                    return;
                }
                glide_from = n;
                glide_to = p;
                glide_ms = 0;
                level.hunter = p;
                return;
            }
            seen[n] = 1;
            queue[end++] = n;
        }
    }
}
