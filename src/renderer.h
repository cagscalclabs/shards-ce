#pragma once
#include "materials.h"
void renderer_init(void);
void renderer_reset(void);
void render(void);
bool animate_threat(void);
bool threat_gliding(void);
void ending(void);
// The lights of the old world going out, on the way into the Void.
void void_entry(void);
enum MenuPage { TITLE, CONTROLS, CREDITS, RESTART, WRITE_ERROR };
void menu_draw(enum MenuPage page, unsigned choice, bool saved);
void textured(uint8_t *top, const uint8_t *column, const uint8_t *counts, unsigned base);
void strip(uint8_t *top, unsigned height, unsigned color);
// Provided by main: samples the keypad mid-frame so short taps are not lost.
void poll_keys(void);
