#pragma once
#include "player.h"

enum { TURN = 32, EAST = TURN / 4 };
static inline int ahead(void) { return delta[((player.facing + 4) >> 3) & 3]; }
static inline int world_x(void) { return (player.pos % SIZE) * 128 + 64 + level.offset_x; }
static inline int world_y(void) { return (player.pos / SIZE) * 128 + 64 + level.offset_y; }

void direction(int *x, int *y);
void view(int dx, int dy, int *forward, int *side);
bool visible(unsigned tile);
// Return projected half-height. Face contains the texture column and X-wall flag.
unsigned cast_ray(int dx, int dy, uint8_t *face);
