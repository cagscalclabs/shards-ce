#pragma once
#include <stdbool.h>
#include <stdint.h>

enum Stage {
  INTRO,
  ZERO,
  FIRST,
  LAST = FIRST + 15,
  RUN,
  VOID,
  LIBRARY,
  END,
  FIREWALL,
  WON
};
enum { SIZE = 32, CELLS = SIZE * SIZE, MAX_LOST = 8 };
#define AT(x, y) ((y) * SIZE + (x))
enum {
  DESK = AT(5, 13),
  WINDOW = AT(8, 12),
  BREWER = AT(5, 3),
  MOVED_BREWER = AT(4, 3),
  DOOR = AT(5, 8),
  CLOCK = AT(6, 3),
  // The Library and The End share the hall terminal position.
  TERMINAL = AT(15, 14),
  LIBRARY_DOOR = AT(6, 11),
  EXIT_DOOR = AT(15, 7),
  // The Firewall: a short room facing the glitched door and its keypad.
  FIREWALL_DOOR = AT(15, 7),
  KEYPAD = AT(17, 7),
  // Level !: the glitching doors at either end of the hallway.
  RUN_START_DOOR = AT(0, 3),
  RUN_END_DOOR = AT(0, 16),
  // The intro's glance from the desk to the window, and back.
  GLANCE = 9,
};

// Rolled from a floor's profile on entry. They shape the map, the light
// and the occupant, so a floor is recognizable but never quite the same.
enum Layout {
  MODULES,
  MAZE,
  HALL,
  CAVE,
  ATRIUM,
  WARREN,
  LAYOUTS,
  FOREST = LAYOUTS
};
enum Light { LIT, DIM, GLOOM, FLICKER = 4 };
enum { SPOTS = 4 };
// Endless floors keep the map as a 32 x 32 window onto a world generated
// tile by tile from a seed. The window recentres whenever the player comes
// within MARGIN tiles of its edge. Its outer ring holds FOG: never walkable,
// drawn as darkness, so the window's edge is never seen as a wall.
enum { MARGIN = 8, FOG = 2 };

struct Level {
  uint8_t stage;
  uint8_t map[CELLS];
  uint16_t shards[MAX_LOST - 1];
  uint16_t hunter;
  uint16_t budget;
  int8_t offset_x, offset_y;
  uint8_t layout, light, threat;
  uint8_t task, progress;
  uint16_t spot[SPOTS];
  // Endless floors only: world tile of window cell (0, 0), the world seed
  // and the generator's two settings.
  uint8_t endless, style, density;
  int16_t origin_x, origin_y;
  uint32_t world;
  // A token waiting on this floor, and which one.
  uint16_t token;
  uint8_t token_kind;
  // A Mimic's disguise, and whether it has dropped it.
  uint8_t guise, revealed;
};
// Level 0 is the only floor entered with every shard held, so the shorter
// allowance applies there. Each missing shard adds time to find it.
static inline unsigned step_budget(unsigned lost) {
  return lost ? 1024 + 256 * lost : 512;
}
static inline bool ordinary(unsigned stage) {
  return stage >= FIRST && stage <= LAST;
}
extern struct Level level;
extern const int delta[4];
uint8_t roll(uint8_t limit);
uint8_t random_byte(void);
void generate(void);
void library_room(void);
const char *floor_name(unsigned stage);
// A random walkable tile more than min_distance steps from the player that
// nothing else uses and that passes the optional test. Zero when none does.
unsigned far_tile(unsigned min_distance, bool (*fits)(unsigned tile));
bool taken(unsigned tile);
// A random free tile between lo and hi steps from the player, or zero.
unsigned near_tile(unsigned lo, unsigned hi);
// Endless floors: recentre the window on the player if needed. Objects that
// fall outside it are placed again elsewhere in view. True if it moved.
bool recentre(void);
// Level !'s hallway furniture, drawn from level.world.
enum {
  RUN_PROPS = 8,
  RUN_WAKE_STEPS = 8
}; // Eight half-tile strides: four tiles.
unsigned run_props(const uint16_t **out);
bool run_prop(unsigned tile);
void desk_view(void);
// A bounded wood of FOREST_SIZE tiles a side, seen through the endless
// window. Eight pages lie in it, one in each region around the middle.
enum { FOREST_SIZE = 128, FOREST_PAGES = 8, FOREST_BUDGET = 4096 };
static inline bool forest(void) {
  return ordinary(level.stage) && level.layout == FOREST;
}
// Window tile of a page not yet taken, or zero when out of view.
unsigned forest_page(unsigned i);
// Mark the window's outer ring as fog on endless floors.
void fog_edges(void);
extern uint16_t queue[CELLS];
extern uint8_t mark[CELLS];
