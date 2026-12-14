#pragma once
#include <stdint.h>
#include <stdbool.h>

enum Stage { INTRO, ZERO, FIRST, LAST = FIRST + 15, RUN, VOID, LIBRARY, END, STAIRS, WON };
enum { SIZE = 32, CELLS = SIZE * SIZE, MAX_LOST = 8 };
#define AT(x, y) ((y) * SIZE + (x))
enum {
    DESK = AT(5, 13),
    WINDOW = AT(8, 12),
    BREWER = AT(5, 3),
    MOVED_BREWER = AT(4, 3),
    DOOR = AT(5, 8),
    CLOCK = AT(6, 3)
};

struct Level {
    uint8_t stage;
    uint8_t legacy_budget; // Preserve the original save prefix.
    uint8_t map[CELLS];
    uint16_t shards[MAX_LOST - 1];
    uint16_t hunter;
    uint16_t budget;
    int8_t offset_x, offset_y;
};
static inline unsigned step_budget(unsigned lost) { return 1024 + 256 * lost; }
extern struct Level level;
extern const int delta[4];
uint8_t roll(uint8_t limit);
uint8_t random_byte(void);
void generate(void);
