#pragma once
#include "player.h"

// Seventeen pairs of statements: nine about the final cipher, eight about
// how the floors work. The first seventeen are true; each one's opposite
// sits seventeen places later.
enum { LOOKUP_COST = 12, VERIFY_COST = 30, CLUE_PAIRS = 17, CLUES = 2 * CLUE_PAIRS };
enum Page { CLOSED, READING, CATALOG, RESPONSE, RELEASE, CIPHER };
enum Topic { FLOORS, ENTITIES, VERIFY, LEAVE };
struct Archive {
    uint16_t trace;
    uint8_t origin, count, log[CLUES], verified[CLUES];
    uint8_t page, topic, index, broken;
};
extern struct Archive archive;

// The Library turns up on its own between floors. Arriving that way, the
// origin is DRIFT; from Level 0's stillness it is ZERO.
enum { DRIFT = 0 };
void arrive_library(void);
void read_trace(void);
// What the stand-still path's terminal tells you, as clue numbers.
enum { RELEASE_CLUES = 4 };
extern const uint8_t release_clues[RELEASE_CLUES];
bool library_action(enum Action key);
bool truthful(uint8_t id);
const char *trace_text(uint8_t id);
const char *entry_name(void);
const char *entry_text(void);
unsigned truth_sixths(void);
