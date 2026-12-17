#pragma once
#include "level.h"

enum Coffee { EMPTY, FULL, SPILLED, REFILLED, SIGHTING, ALTERED };
enum Action { IDLE, FORWARD, BACK, LEFT, RIGHT, USE, OTHER, SECOND, BACK_MENU };
// Tokens found along the way: the Level Decoder draws the floor around
// you, the Seeker leans toward what is worth finding.
enum Token { DECODER = 1, SEEKER = 2, TOKENS = DECODER | SEEKER };
struct Player {
    uint16_t pos, steps;
    uint8_t facing, lost, coffee, returns;
    // Tokens held, and the Library's odds in tenths of turning up next.
    uint8_t tokens, drift;
    uint32_t seed;
};
extern struct Player player;
bool distorted(void);
void new_game(uint32_t seed);
void act(enum Action action);
// Walk up to 64 units; one step is counted per 64 units travelled.
bool stride_on(bool reverse, unsigned units);
// Within two and a quarter tiles and a 45 degree cone of the view.
bool in_reach(unsigned target);
