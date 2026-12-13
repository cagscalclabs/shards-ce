#pragma once
#include "player.h"

enum Panel { LANDING, DECODE, CONFIRM };
struct Staircase {
    uint8_t target, key, floor, panel, cursor, note;
    char guess[5];
};
extern struct Staircase stairs;
void puzzle_init(void);
void stair_action(enum Action action);
const char *puzzle_key(bool real);
void cryptogram(char *encoded, char *decoded);
