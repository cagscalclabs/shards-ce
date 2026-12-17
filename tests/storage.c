#include <assert.h>
#include <stddef.h>
#include <string.h>
#include <fileioc.h>
#include "save.h"
#include "events.h"
#include "library.h"
#include "firewall.h"
#include "tasks.h"
#include "entities.h"

static uint8_t data[3][4096];
static size_t len[3], offset;
static bool truncate_write, corrupt_write;

static int slot(const char *name) {
    return !strcmp(name, "ShrdSav") ? 1 : !strcmp(name, "ShrdTmp") ? 2 : 0;
}
uint8_t ti_Rename(const char *from, const char *to) {
    int a = slot(from), b = slot(to);
    if (len[b]) return 1;
    if (!a || !b || !len[a]) return 2;
    memcpy(data[b], data[a], len[a]);
    len[b] = len[a];
    len[a] = 0;
    return 0;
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
    if (corrupt_write) data[f][offset] ^= 1;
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

    // A Library reached between floors reloads, token and all, and leaving
    // carries its charges onto the next floor.
    new_game(91);
    player.lost = 2;
    arrive_library();
    assert(level.token == AT(15, 17) && level.token_kind);
    checkpoint();
    assert(level.stage == LIBRARY && archive.origin == DRIFT && level.token);
    for (int i = 0; i < 7; i++)
        act(FORWARD);
    assert(!level.token && player.tokens);
    unsigned walked = player.steps;
    act(USE);
    assert(archive.page == CATALOG && archive.topic == FLOORS);
    act(BACK);
    act(USE);
    act(USE);
    unsigned charges = player.steps;
    assert(charges == walked + LOOKUP_COST);
    checkpoint();
    assert(archive.page == CATALOG && player.steps == charges && player.tokens);
    act(FORWARD);
    act(FORWARD);
    assert(archive.topic == LEAVE);
    act(USE);
    assert(rift() == RIFT_PASSAGE);
    for (unsigned t = 0; rifting() && t < 10000; t += 100)
        advance_time(100, false);
    assert(ordinary(level.stage) && player.steps == charges && player.lost == 2);
    checkpoint();
    assert(player.tokens && player.drift >= 1);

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

// Records are tag, two-byte length, value; "SHRD" leads and a digest trails.
static size_t at;
static uint32_t sum;
static void raw(const void *src, size_t n) {
    for (size_t i = 0; i < n; i++) {
        data[1][at] = ((const uint8_t *)src)[i];
        sum = sum * 33 + data[1][at++];
    }
}
static void record(uint8_t tag, const void *src, uint16_t n) {
    uint8_t head[3] = {tag, (uint8_t)n, (uint8_t)(n >> 8)};
    raw(head, 3);
    raw(src, n);
}
static void finish(void) {
    memcpy(data[1] + at, &sum, 4);
    len[1] = at + 4;
}
static void begin(void) {
    memcpy(data[1], "SHRD", 4);
    at = 4;
    sum = 0x5348520a;
}

// Values a save leaves out take their defaults; records the game does not
// know are skipped, and a short value fills what it can.
static void records_tests(void) {
    new_game(77);
    player.drift = 6;
    player.tokens = 3;
    assert(save_game());
    // Rebuild the same save in reverse order, without the drift and tokens
    // records, with an unknown record and an oversized one.
    uint8_t copy[4096];
    size_t n = len[1];
    memcpy(copy, data[1], n);
    begin();
    uint8_t junk[40] = {1, 2, 3};
    record(250, junk, sizeof junk);
    size_t ends[64], count = 0;
    for (size_t i = 4; i + 4 < n;) {
        ends[count++] = i;
        i += 3 + (copy[i + 1] | copy[i + 2] << 8);
    }
    while (count--) {
        size_t i = ends[count];
        uint16_t size = copy[i + 1] | copy[i + 2] << 8;
        if (copy[i] == 7 || copy[i] == 8) continue;
        if (copy[i] == 6) {
            // returns: a wider value keeps only its leading bytes.
            uint8_t wide[4] = {copy[i + 3], 0x55, 0x55, 0x55};
            record(6, wide, sizeof wide);
            continue;
        }
        record(copy[i], copy + i + 3, size);
    }
    record(251, junk, 0);
    finish();
    unsigned seed = player.seed;
    new_game(1);
    assert(load_game() && player.seed == seed && player.drift == 1 && !player.tokens);
    // A log shorter than the archive's leaves the rest empty.
    new_game(78);
    for (unsigned i = 0; i < 2; i++)
        archive.log[archive.count++] = i;
    assert(save_game());
    n = len[1];
    memcpy(copy, data[1], n);
    begin();
    for (size_t i = 4; i + 4 < n;) {
        uint16_t size = copy[i + 1] | copy[i + 2] << 8;
        record(copy[i], copy + i + 3, copy[i] == 63 ? 2 : size);
        i += 3 + size;
    }
    finish();
    archive.log[5] = 9;
    assert(load_game() && archive.count == 2 && archive.log[1] == 1 && !archive.log[5]);
    // A record running past the end is refused.
    data[1][len[1] - 6] = 0xff;
    assert(!load_game());
    erase_game();
    // A Mimic's disguise, and whether it has dropped it, come back as they were.
    new_game(79);
    player.lost = 2;
    enter(FIRST + 3);
    level.threat = MIMIC;
    level.guise = GUISE_SEEKER;
    level.revealed = 1;
    checkpoint();
    assert(level.threat == MIMIC && level.guise == GUISE_SEEKER && level.revealed);
    level.threat = SHADOW;
    assert(!save_game());
    level.threat = MIMIC;
    level.guise = GUISES;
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
    assert(len[1] && !len[2]);
    // A damaged save is refused rather than half loaded.
    data[1][24] ^= 1;
    assert(!load_game());
    data[1][24] ^= 1;
    assert(load_game() && player.coffee == FULL);
    // A whole spare left by an interrupted save is the newer one; a broken
    // spare falls back to the save.
    player.coffee = EMPTY;
    memcpy(data[2], data[1], len[1]);
    len[2] = len[1];
    assert(save_game() && len[1] && !len[2]);
    memcpy(data[0], data[1], len[1]);
    size_t old = len[1];
    player.coffee = FULL;
    assert(save_game());
    memcpy(data[2], data[1], len[1]);
    len[2] = len[1];
    memcpy(data[1], data[0], old);
    len[1] = old;
    assert(load_game() && player.coffee == FULL);
    data[2][30] ^= 1;
    assert(load_game() && player.coffee == EMPTY);
    len[2] = 0;
    records_tests();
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
