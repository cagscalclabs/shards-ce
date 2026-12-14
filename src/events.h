#pragma once
#include "player.h"

void say(const char *text);
void resume_scene(void);
void begin_sighting(void);
bool at_window(void);
bool cup_full(void);
unsigned ripple(void);
extern const char *const poem[8];
void enter(uint8_t stage);
void fracture(void);
bool advance_time(unsigned ms, bool active);
void footstep(void);
unsigned light_loss(void);
const char *notice(void);
unsigned caption_light(void);
// The Void: milliseconds walked there, light left (0 to 32), the poem's
// fade (0 to 32), and whether it has ended.
unsigned void_time(void);
unsigned void_brightness(void);
unsigned void_poem(void);
bool void_over(void);
