#include <string.h>
#include "events.h"
#include "camera.h"
#include "entities.h"

enum Threat threat(void) { return level.stage == RUN ? SHADOW : (level.stage - FIRST) % 4; }

unsigned pursuit_interval(void) {
    static const unsigned base[] = {1800, 1350, 950, 1040};
    if (level.stage == RUN) return 310 + 12 * (7 - player.lost);
    return base[threat()] * (12 - player.lost) / 12;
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

// Search out from the player. Stop as soon as we know the hunter's next tile.
void pursue(void) {
    static uint16_t queue[CELLS];
    static uint8_t seen[CELLS];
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
                level.hunter = p;
                if (p == player.pos) fracture();
                return;
            }
            seen[n] = 1;
            queue[end++] = n;
        }
    }
}
