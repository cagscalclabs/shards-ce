#include <assert.h>
#include <stddef.h>
#include <string.h>
#include <fileioc.h>
#include "save.h"
#include "events.h"
#include "library.h"
#include "stairs.h"

static uint8_t data[3][2048];
static size_t len[3], offset;
static bool truncate_write, corrupt_write;

static int slot(const char *name) {
    return !strcmp(name, "ShrdA09") ? 1 : !strcmp(name, "ShrdB09") ? 2 : 0;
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

void storage_tests(void) {
    assert(!load_game());
    // Recreate a checksummed cardinal checkpoint with the old level prefix.
    new_game(23);
    enter(ZERO);
    player.facing = 3;
    player.steps = 25;
    level.legacy_budget = 32;
    uint32_t sequence = 1, hash = 0x53485209;
    ti_Open("ShrdA09", "w");
    ti_Write(&sequence, sizeof sequence, 1, 1);
    ti_Write(&player, sizeof player, 1, 1);
    ti_Write(&level, offsetof(struct Level, budget), 1, 1);
    ti_Write(&archive, sizeof archive, 1, 1);
    ti_Write(&stairs, sizeof stairs, 1, 1);
    // Host records have trailing alignment padding.
    uint8_t zero = 0;
    while (len[1] % _Alignof(uint32_t))
        ti_Write(&zero, 1, 1, 1);
    for (unsigned i = 0; i < len[1]; i++)
        hash = hash * 33 + data[1][i];
    ti_Write(&hash, sizeof hash, 1, 1);
    assert(load_game() && player.facing == 24 && player.steps == 25 && level.budget == 1024);
    act(RIGHT);
    act(FORWARD);
    player.steps = 900;
    int x = level.offset_x, y = level.offset_y;
    assert(save_game());
    new_game(1);
    assert(load_game() && player.facing == 25 && player.steps == 900 && level.offset_x == x &&
           level.offset_y == y && level.budget == 1024);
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
