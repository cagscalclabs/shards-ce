#pragma once
#include <stdbool.h>

enum Threat { SHADOW, OBSERVER, LISTENER, MIMIC };
enum Threat threat(void);
unsigned pursuit_interval(void);
bool can_see_hunter(void);
bool hunter_moves(unsigned silence_ms);
void pursue(void);
void glide_tick(unsigned ms);
bool gliding(void);
void glide_offset(int *x, int *y);
