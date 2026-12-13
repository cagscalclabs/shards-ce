#pragma once
#include "player.h"

enum { LOOKUP_COST = 12, VERIFY_COST = 30, CLUES = 24 };
enum Page { CLOSED, READING, CATALOG, RESPONSE };
enum Topic { FLOORS, ENTITIES, VERIFY, LEAVE };
struct Archive {
    uint16_t trace, paused_hunter;
    uint8_t origin, count, log[CLUES], verified[CLUES];
    uint8_t page, topic, index, broken;
};
extern struct Archive archive;
void read_trace(void);
bool library_action(enum Action key);
bool truthful(uint8_t id);
const char *trace_text(uint8_t id);
const char *entry_name(void);
const char *entry_text(void);
unsigned truth_sixths(void);
