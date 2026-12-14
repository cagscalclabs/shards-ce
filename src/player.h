#pragma once
#include "level.h"

enum Coffee { EMPTY, FULL, SPILLED, REFILLED, SIGHTING, ALTERED };
enum Action { IDLE, FORWARD, BACK, LEFT, RIGHT, USE, OTHER, SECOND, BACK_MENU };
struct Player {
    uint16_t pos, steps;
    uint8_t facing, lost, coffee, returns;
    uint32_t seed;
};
extern struct Player player;
bool distorted(void);
void new_game(uint32_t seed);
void act(enum Action action);
