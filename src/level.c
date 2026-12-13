#include <string.h>
#include "camera.h"
#include "library.h"

struct Level level;
const int delta[4] = {-SIZE, 1, SIZE, -1};

// Distance along the two bends, measured from the pursuer's starting tile.
unsigned run_distance(unsigned tile) {
    unsigned x = tile % SIZE, y = tile / SIZE;
    if (y == 3) return x - 1;
    if (y == 16) return 40 + 28 - x;
    return 27 + y - 3;
}

#ifdef HOST_TEST
static void carve(uint8_t *p, unsigned w, unsigned h) {
    while (h--) {
        memset(p, 0, w);
        p += SIZE;
    }
}
#else
extern void carve(uint8_t *p, unsigned w, unsigned h);
#endif

uint8_t random_byte(void) {
    uint32_t x = player.seed;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    player.seed = x;
    return (uint8_t)x;
}

uint8_t roll(uint8_t limit) { return ((uint16_t)random_byte() * limit) >> 8; }

// Every 6x6 module has a clear 5x5 interior. One opening always leads
// toward the origin. Additional openings turn corridors into open suites.
void generate(void) {
    archive.trace = 0;
    level.budget = step_budget(player.lost);
    level.offset_x = level.offset_y = 0;
    memset(level.map, 1, CELLS);
    memset(level.shards, 0, sizeof level.shards);
    level.hunter = 0;
    player.steps = player.facing = 0;
    player.pos = AT(3, 3);
    if (level.stage == INTRO || level.stage == WON) {
        carve(level.map + AT(2, 4), 6, 3);
        player.pos = AT(5, 6);
        return;
    }
    if (level.stage == VOID || level.stage == END || level.stage == STAIRS) return;
    if (level.stage == RUN) {
        // One continuous route. Turn right at both corners.
        carve(level.map + AT(1, 3), 28, 1);
        carve(level.map + AT(28, 3), 1, 14);
        carve(level.map + AT(3, 16), 26, 1);
        player.pos = AT(7, 3);
        player.facing = EAST;
        level.hunter = AT(1, 3);
        const uint16_t route[] = {AT(12, 3),  AT(21, 3),  AT(28, 3), AT(28, 11),
                                  AT(28, 16), AT(15, 16), AT(3, 16)};
        memcpy(level.shards, route, sizeof route);
        return;
    }

    unsigned style = level.stage == ZERO ? 0 : level.stage - FIRST;
    unsigned openness = 85 - (style % 4) * 13 - player.lost * 5;
    uint16_t rooms[24];
    unsigned count = 0;
    for (unsigned y = 1; y < 31; y += 6) {
        for (unsigned x = 1; x < 31; x += 6) {
            uint8_t *room = level.map + AT(x, y);
            carve(room, 5, 5);
            if (x == 1 && y == 1) continue;
            rooms[count++] = AT(x + 2, y + 2);
            bool west = y == 1 || (x > 1 && roll(2));
            if (x > 1 && (west || roll(100) < openness)) {
                unsigned width = roll(100) < openness ? 5 : 1;
                carve(room - 1 + SIZE * roll(6 - width), 1, width);
            }
            if (y > 1 && (!west || roll(100) < openness)) {
                unsigned width = roll(100) < openness ? 5 : 1;
                carve(room - SIZE + roll(6 - width), width, 1);
            }
            // Four layouts, each with four degrees of openness. Keep a clear
            // perimeter and at least one route out from the shard tile.
            switch (style / 4) {
            case 1: // colonnade
                room[AT(1, 1)] = room[AT(3, 1)] = 1;
                room[AT(1, 3)] = room[AT(3, 3)] = 1;
                break;
            case 2: // parallel aisles
                for (unsigned j = 1; j < 4; ++j)
                    room[AT(1, j)] = room[AT(3, j)] = 1;
                break;
            case 3: // staggered partitions
                for (unsigned j = 1; j < 4; ++j)
                    room[AT(j, 1 + ((x + y) / 6 % 2) * 2)] = 1;
                break;
            }
            if (roll(100) < 15 + player.lost * 10) {
                unsigned col = 1 + 2 * roll(2);
                unsigned row = 1 + roll(3);
                if (style / 4 == 2)
                    room[AT(col, row)] = 0;
                else
                    room[AT(col, row)] = 1;
            }
        }
    }
    // Start looking through a doorway instead of into the outside wall.
    player.facing = EAST;
    level.map[AT(6, 3)] = 0;
    // Partial shuffle without replacement. Reserve the far corner for pursuit.
    if (player.lost) {
        unsigned pick = (style % 4 == 3) ? roll(count) : count - 1;
        level.hunter = rooms[pick];
        rooms[pick] = rooms[--count];
    }
    for (unsigned i = 0; i < player.lost; ++i) {
        unsigned pick = roll(count);
        level.shards[i] = rooms[pick];
        rooms[pick] = rooms[--count];
    }
    if (level.stage >= FIRST && level.stage <= LAST) archive.trace = rooms[roll(count)];
}
