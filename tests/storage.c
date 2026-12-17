#include <assert.h>
#include <stddef.h>
#include <string.h>
#include <fileioc.h>
#include "save.h"
#include "events.h"
#include "library.h"
#include "firewall.h"
#include "tasks.h"

static uint8_t data[3][4096];
static size_t len[3], offset;
static bool truncate_write, corrupt_write;

static int slot(const char *name) {
    return !strcmp(name, "ShrdA12") ? 1 : !strcmp(name, "ShrdB12") ? 2 : 0;
}
uint8_t ti_Open(const char *name, const char *mode) {
    int id = slot(name);
    offset = 0;
    if (*mode == 'w')
        len[id] = 0;
    else if (!len[id])
        return 0;
    return id;
}
int ti_Delete(const char *name) {
    len[slot(name)] = 0;
    return 1;
}
int ti_Close(uint8_t f) { return f != 0; }
uint16_t ti_GetSize(uint8_t f) { return len[f]; }
size_t ti_Read(void *dst, size_t size, size_t n, uint8_t f) {
    if (offset + size * n > len[f]) return 0;
    memcpy(dst, data[f] + offset, size * n);
    offset += size * n;
    return n;
}
size_t ti_Write(const void *src, size_t size, size_t n, uint8_t f) {
    assert(offset + size * n <= sizeof data[f]);
    if (truncate_write && offset) return 0;
    memcpy(data[f] + offset, src, size * n);
    if (corrupt_write && !offset) data[f][7] ^= 1;
    offset += size * n;
    len[f] = offset;
    return n;
}

static void checkpoint(void) {
    assert(save_game());
    new_game(1234);
    assert(load_game());
    resume_scene();
}

static void route_saves(void) {
    new_game(19);
    enter(ZERO);
    advance_time(60000, false);
    checkpoint();
    assert(level.stage == LIBRARY && archive.origin == ZERO && strstr(notice(), "set you free"));
    for (int i = 0; i < 7; i++)
        act(FORWARD);
    act(USE);
    checkpoint();
    assert(archive.page == RELEASE);
    act(USE);
    assert(level.stage == END && archive.count == RELEASE_CLUES);

    new_game(91);
    player.lost = 2;
    enter(FIRST);
    act(RIGHT);
    act(FORWARD);
    level.progress = DONE;
    read_trace();
    struct Level origin = level;
    struct Player pose = player;
    act(USE);
    for (int i = 0; i < 6; i++)
        act(FORWARD);
    checkpoint();
    assert(level.stage == LIBRARY && archive.origin == FIRST && archive.page == CLOSED);
    act(USE);
    assert(archive.page == CATALOG);
    checkpoint();
    act(BACK);
    act(USE);
    assert(level.stage == FIRST && !memcmp(&origin, &level, sizeof level));
    assert(!memcmp(&pose, &player, sizeof player));

    // The End's terminal and The Firewall's keypad survive a reload.
    player.lost = 0;
    enter(END);
    player.pos = TERMINAL + SIZE;
    player.facing = 0;
    act(USE);
    assert(archive.page == CIPHER);
    checkpoint();
    assert(archive.page == CIPHER && level.stage == END);
    act(USE);
    player.pos = EXIT_DOOR + SIZE;
    act(USE);
    assert(level.stage == FIREWALL);
    uint8_t code[CODE_DIGITS];
    memcpy(code, firewall.code, CODE_DIGITS);
    player.pos = KEYPAD + SIZE;
    act(USE);
    act(USE);
    assert(firewall.lamps == 3);
    act(USE);
    act(FORWARD);
    checkpoint();
    assert(level.stage == FIREWALL && firewall.open && firewall.lamps == 3 && firewall.entry[0] == 1);
    assert(!memcmp(code, firewall.code, CODE_DIGITS));
    erase_game();
    assert(!load_game());
}

// An endless floor reloads at the same place in the same world.
static void endless_saves(void) {
    new_game(808);
    player.lost = 2;
    enter(FIRST + 10);
    assert(level.endless);
    for (unsigned y = MARGIN; y < SIZE - MARGIN && level.origin_x == 0; y++)
        for (unsigned x = 1; x < MARGIN; x++)
            if (!level.map[AT(x, y)] && !taken(AT(x, y))) {
                player.pos = AT(x, y);
                recentre();
                break;
            }
    assert(level.origin_x == -MARGIN);
    struct Level before = level;
    checkpoint();
    assert(!memcmp(&before, &level, sizeof level));
    level.map[0] = 0;
    assert(!save_game());
    level.map[0] = FOG;
    level.style = 200;
    assert(!save_game());
    erase_game();
    // The wood keeps its world, its pages and its watcher.
    for (unsigned seed = 3000; !forest(); seed++) {
        new_game(seed);
        player.lost = 2;
        enter(FIRST + seed % 16);
    }
    level.progress = 5;
    struct Level wood = level;
    checkpoint();
    assert(forest() && !memcmp(&wood, &level, sizeof level));
    level.task = 3;
    assert(!save_game());
    level.task = FOREST_TASK;
    level.threat = 0;
    assert(!save_game());
    level.threat = 1;
    level.layout = MODULES;
    assert(!save_game());
    erase_game();
}

void storage_tests(void) {
    endless_saves();
    route_saves();
    assert(!load_game());
    // Leftover files from older versions are never loaded, and are removed.
    new_game(23);
    ti_Open("ShrdA09", "w");
    assert(!load_game());
    erase_game();
    assert(!load_game());
    new_game(234);
    assert(save_game());
    player.coffee = FULL;
    truncate_write = true;
    assert(!save_game() && player.coffee == FULL);
    truncate_write = false;
    assert(load_game() && player.coffee == EMPTY);
    player.coffee = FULL;
    corrupt_write = true;
    assert(!save_game());
    corrupt_write = false;
    assert(load_game() && player.coffee == EMPTY);
    player.coffee = FULL;
    assert(save_game() && load_game() && player.coffee == FULL);
    data[2][24] ^= 1;
    assert(load_game() && player.coffee == EMPTY);
    player.lost = 6;
    fracture();
    act(FORWARD);
    unsigned p = player.pos;
    assert(level.stage == RUN && save_game());
    new_game(4);
    assert(load_game() && level.stage == RUN && player.pos == p);
    // The hallway furniture comes back where it stood.
    uint16_t props[RUN_PROPS];
    const uint16_t *now;
    assert(run_props(&now) == RUN_PROPS);
    memcpy(props, now, sizeof props);
    assert(save_game());
    new_game(5);
    assert(load_game() && run_props(&now) == RUN_PROPS && !memcmp(props, now, sizeof props) && solid_spot(props[0]));
    // An unlocked Firewall door stays unlocked; it cannot be unlocked elsewhere.
    new_game(93);
    enter(FIREWALL);
    firewall.unlocked = 1;
    assert(save_game());
    new_game(94);
    assert(load_game() && level.stage == FIREWALL && firewall.unlocked);
    enter(END);
    firewall.unlocked = 1;
    assert(!save_game() || !load_game());
    firewall.unlocked = 0;
    new_game(91);
    begin_sighting();
    advance_time(1900, false);
    assert(at_window() && save_game());
    new_game(92);
    assert(load_game());
    resume_scene();
    assert(player.coffee == SIGHTING && !at_window() && cup_full());
    advance_time(5300, false);
    assert(player.coffee == SPILLED);
    // The old office had a solid wall where the new desk room now stands.
    level.map[AT(5, 11)] = 1;
    player.coffee = REFILLED;
    resume_scene();
    assert(!level.map[player.pos] && level.map[DOOR] && distorted());
    for (int i = 0; i < 6; i++)
        act(FORWARD);
    assert(level.stage == ZERO);
    erase_game();
    assert(!load_game());
}
