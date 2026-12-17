#pragma once
#include "level.h"

enum Material { OFFICE, PAPER, IVY, PIPE, TILE, BLOCK, VENT, PLANK, SIGNAL, ALARM, BOOKS, BARK };
// The wood has no stage of its own; it borrows the slot after the last.
enum { FOREST_LOOK = WON + 1 };
enum { TEXELS = 32, WALL_INK = 32, GROUND_INK = WALL_INK + 7 * 8, PALETTE_SIZE = GROUND_INK + 5 * 8 };
extern uint8_t surface[TEXELS][TEXELS];
extern uint8_t ground[96][320];
extern uint8_t spans[256][TEXELS + 1];
void build_projection(void);
void build_ground(void);
enum Material material_for(unsigned stage);
void build_surface(enum Material material);
