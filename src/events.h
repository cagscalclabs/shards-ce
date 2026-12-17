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
// Roll the Library's odds for the next floor. True if it comes instead.
bool drifted(void);
// How long a floor is wandered before a missing token turns up.
enum { TOKEN_WAIT = 90000 };
// Glitch lines between floors: out of steps, the escape through the
// Firewall's door, or caught by what hunts the floor (drawn in reds).
// FRACTURE: the allowance ran out. ESCAPE: the Firewall's door. GRAB: an
// occupant found you. PASSAGE: the wood lets you go, nothing lost.
enum Rift { RIFT_NONE, RIFT_FRACTURE, RIFT_ESCAPE, RIFT_GRAB, RIFT_PASSAGE };
void begin_rift(enum Rift kind);
enum Rift rift(void);
bool rifting(void);
unsigned rift_cover(void); // 0 clear to 256 covered
bool advance_time(unsigned ms, bool active);
void footstep(void);
unsigned light_loss(void);
unsigned stirring(void);
bool lamp_dark(unsigned tile);
// The occupant's stutter is dark right now.
bool stuttering(void);
const char *notice(void);
unsigned caption_light(void);
// The Void: milliseconds walked there, light left (0 to 32), the poem's
// fade (0 to 32), and whether it has ended.
unsigned void_time(void);
unsigned void_brightness(void);
unsigned void_poem(void);
bool void_over(void);
