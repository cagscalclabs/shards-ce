#pragma once
#include "player.h"

extern const char *message;
extern const char *const poem[8];
void enter(uint8_t stage);
void fracture(void);
bool advance_time(unsigned ms, bool active);
void footstep(void);
unsigned light_loss(void);
const char *notice(void);
