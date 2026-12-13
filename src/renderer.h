#pragma once
#include "materials.h"
void renderer_init(void);
void render(void);
bool animate_threat(void);
void ending(void);
enum MenuPage { TITLE, CONTROLS, CREDITS, RESTART, WRITE_ERROR };
void menu_draw(enum MenuPage page, unsigned choice, bool saved);
void textured(uint8_t *top, const uint8_t *column, const uint8_t *counts, unsigned base);
void strip(uint8_t *top, unsigned height, unsigned color);
