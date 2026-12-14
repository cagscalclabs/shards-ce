#pragma once
#include "player.h"

// Ten pairs of statements about the final cipher. The first ten are true,
// each one's opposite sits ten places later.
enum { LOOKUP_COST = 12, VERIFY_COST = 30, CLUES = 20, CLUE_PAIRS = CLUES / 2 };
enum Page { CLOSED, READING, CATALOG, RESPONSE, RELEASE, CIPHER };
enum Topic { FLOORS, ENTITIES, VERIFY, LEAVE };
struct Archive {
    uint16_t trace, paused_hunter;
    uint8_t origin, count, log[CLUES], verified[CLUES];
    uint8_t page, topic, index, broken;
};
extern struct Archive archive;

// The floor left behind while consulting the Library.
struct Journey {
    uint8_t walls[CELLS / 8];
    uint16_t pos;
    int8_t x, y;
    uint8_t facing;
};
extern struct Journey journey;
void suspend_floor(void);
void read_trace(void);
// What the stand-still path's terminal tells you, as clue numbers.
enum { RELEASE_CLUES = 5 };
extern const uint8_t release_clues[RELEASE_CLUES];
bool library_action(enum Action key);
bool truthful(uint8_t id);
const char *trace_text(uint8_t id);
const char *entry_name(void);
const char *entry_text(void);
unsigned truth_sixths(void);
