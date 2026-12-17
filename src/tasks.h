#pragma once
#include "player.h"

// Every ordinary floor sets one task. Finishing it recovers a clue.
// Eight families of four variants; each variant has its own hint.
enum Family { PULSE, MIRROR, STILL, SWITCHES, PHONE, CONSOLE, BLACKOUT, LONE_DOOR, FAMILIES };
enum { VARIANTS = 4, TASKS = FAMILIES * VARIANTS, DONE = 255 };
// The wood's own task: its pages, one progress bit each.
enum { FOREST_TASK = TASKS };
// Ceiling lamp looks: ordinary, no lamp at all, dark, pulsing, red marker.
enum Lamp { LAMP_NORMAL, LAMP_NONE, LAMP_OFF, LAMP_PULSE, LAMP_RED };
// Sprite kinds understood by the renderer.
enum Sprite {
    S_SHARD, S_SHADOW, S_BREWER, S_DESK, S_DOOR, S_CLOCK, S_TRACE, S_OBSERVER, S_LISTENER, S_MIMIC,
    S_KEYPAD, S_MIRROR, S_SWITCH_RED, S_SWITCH_GOLD, S_SWITCH_GREEN, S_PHONE, S_CABINET, S_CHAIR,
    S_PAGE, S_LAMPLIGHTER, S_DECODER, S_SEEKER,
    // The Mimic: its true form, then its disguises other than a shard.
    S_MAW, S_FAKE_TRACE, S_FAKE_DECODER, S_FAKE_SEEKER, SPRITE_KINDS
};

void task_setup(void);
// Place one particular task on the current floor. False if it cannot fit.
bool task_choose(unsigned task);
// Endless floors, after the window moves: place the current task again if
// its objects fell out of view, or if it has not found room yet.
void task_relocate(bool scattered);
const char *task_hint(void);
const char *task_prompt(void);
// ENTER on an ordinary floor. Returns true when the task took the press.
bool task_use(void);
void task_turned(void);
// Called before each attempted move and after each successful one.
void task_step(bool reverse);
void task_moved(unsigned units);
bool task_tick(unsigned ms, bool active);
void task_reset_timers(void);
// Walking onto a page in the wood takes it. True if one was there.
bool take_page(unsigned tile);
unsigned pages_taken(void);
// The nearest thing worth finding, for the Seeker. Zero when none.
unsigned seeker_target(void);

// What the renderer needs.
enum Lamp lamp_state(unsigned tile);
bool lights_out(void);
bool ringing(void);
bool console_awake(unsigned index);
bool solid_spot(unsigned tile);
// Sprite kind standing on each spot, or 0 for none.
unsigned spot_sprite(unsigned index);
bool spot_console(unsigned index);
