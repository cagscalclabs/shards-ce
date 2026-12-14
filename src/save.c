#include <fileioc.h>
#include <string.h>
#include <stddef.h>
#include "camera.h"
#include "library.h"
#include "stairs.h"
#include "save.h"

enum { OLD_LEVEL = offsetof(struct Level, budget), EXTRA = sizeof(struct Level) - OLD_LEVEL };

static bool upgrade(struct Player *p, struct Level *l) {
    if (p->facing >= 4 || p->lost > MAX_LOST) return false;
    p->facing *= EAST;
    l->offset_x = l->offset_y = 0;
    l->budget = step_budget(p->lost);
    return true;
}

#define SAVE "ShrdGrid"
enum { OLD_ARCHIVE = sizeof(struct Archive) - 2 * (CLUES - 16) };
static uint32_t digest(unsigned archive_size) {
    uint32_t hash = 0x53485201;
    const uint8_t *bytes = (const uint8_t *)&player;
    for (unsigned i = 0; i < sizeof player; ++i)
        hash = hash * 33 + bytes[i];
    bytes = (const uint8_t *)&level;
    for (unsigned i = 0; i < OLD_LEVEL; ++i)
        hash = hash * 33 + bytes[i];
    if (archive_size) {
        bytes = (const uint8_t *)&archive;
        for (unsigned i = 0; i < archive_size; ++i)
            hash = hash * 33 + bytes[i];
        if (archive_size == sizeof archive) {
            bytes = (const uint8_t *)&stairs;
            for (unsigned i = 0; i < sizeof stairs; ++i)
                hash = hash * 33 + bytes[i];
        }
    }
    return hash;
}

static bool import_old(void) {
    uint8_t f = ti_Open(SAVE, "r");
    if (!f) return false;
    uint32_t hash;
    bool ok;
    unsigned extra = ti_GetSize(f) - sizeof player - OLD_LEVEL - sizeof hash;
    unsigned size = extra == 0 ? 0 : extra == OLD_ARCHIVE ? OLD_ARCHIVE : sizeof archive;
    ok = ti_Read(&player, sizeof player, 1, f) && ti_Read(&level, OLD_LEVEL, 1, f) &&
         (!size || ti_Read(&archive, size, 1, f)) &&
         (size != sizeof archive || ti_Read(&stairs, sizeof stairs, 1, f)) &&
         ti_Read(&hash, sizeof hash, 1, f) && hash == digest(size);
    if (ok && size != sizeof archive) puzzle_init();
    if (ok && size == OLD_ARCHIVE) {
        // Expand the old 16-slot journal from the end, after checking its original bytes.
        uint8_t *raw = (uint8_t *)&archive;
        memmove(raw + sizeof archive - 4, raw + OLD_ARCHIVE - 4, 4);
        memmove(archive.verified, raw + OLD_ARCHIVE - 20, 16);
        memset(archive.log + 16, 0, CLUES - 16);
        memset(archive.verified + 16, 0, CLUES - 16);
    }
    if (ok && !size && level.stage >= FIRST && level.stage <= LAST) {
        // The original spawn room is clear of shard placements.
        for (unsigned x = 2; x <= 4; ++x) {
            unsigned tile = AT(x, 3);
            if (tile != player.pos && tile != level.hunter) archive.trace = tile;
        }
    }
    ti_Close(f);
    return ok && upgrade(&player, &level);
}

// A complete slot has a sequence number and a trailing digest. Never write
// to the selected slot. The commit point is a successful read-back.
static const char *const slots[] = {"ShrdA09", "ShrdB09"};
static int selected = -1;
static uint32_t generation;
struct Record {
    uint32_t number;
    struct Player player;
    struct Level level;
    struct Archive archive;
    struct Staircase stairs;
};
static struct Record record;

static uint32_t checksum(unsigned size) {
    uint32_t hash = 0x53485209;
    const uint8_t *bytes = (const uint8_t *)&record;
    for (unsigned i = 0; i < size; ++i)
        hash = hash * 33 + bytes[i];
    return hash;
}

static bool valid(void) {
    const struct Level *l = &record.level;
    const struct Player *p = &record.player;
    const struct Archive *a = &record.archive;
    const struct Staircase *s = &record.stairs;
    if (!p->seed || p->facing >= TURN || l->offset_x < -64 || l->offset_x > 63 || l->offset_y < -64 ||
        l->offset_y > 63 || p->coffee > ALTERED || (l->stage != INTRO && p->coffee > REFILLED) ||
        p->lost > 8 || p->pos >= CELLS || l->stage > STAIRS || l->hunter >= CELLS || a->trace >= CELLS ||
        a->paused_hunter >= CELLS || a->count > CLUES || a->page > RESPONSE || a->topic > LEAVE ||
        s->panel > CONFIRM || s->cursor >= 4 || s->note > a->count || s->key >= 8 || !s->target)
        return false;
    if (a->index >= CLUES || (a->page != CLOSED && a->topic == VERIFY && a->index >= a->count))
        return false;
    for (unsigned i = 0; i < a->count; ++i)
        if (a->log[i] >= CLUES) return false;
    for (unsigned i = 0; i < MAX_LOST - 1; ++i)
        if (l->shards[i] >= CELLS) return false;
    if (l->stage == LIBRARY && (a->page == CLOSED || a->origin < FIRST || a->origin > LAST))
        return false;
    if (l->stage == VOID) return a->page == READING || a->page == RESPONSE;
    if (p->lost >= 8 || p->steps >= l->budget) return false;
    if (l->stage == END || l->stage == STAIRS) return true;
    if (l->map[p->pos]) return false;
    // The ray walker relies on a closed boundary.
    for (unsigned i = 0; i < SIZE; i++)
        if (!l->map[AT(i, 0)] || !l->map[AT(i, SIZE - 1)] || !l->map[AT(0, i)] ||
            !l->map[AT(SIZE - 1, i)])
            return false;
    return true;
}

static bool read_slot(int index) {
    uint8_t f = ti_Open(slots[index], "r");
    if (!f) return false;
    uint32_t hash;
    unsigned size = ti_GetSize(f) - sizeof hash;
    bool legacy = size == sizeof record - EXTRA;
    bool ok = (legacy || size == sizeof record) && ti_Read(&record, size, 1, f) == 1 &&
              ti_Read(&hash, sizeof hash, 1, f) == 1 && hash == checksum(size);
    if (ok && legacy) {
        // Verify the old bytes first, then make room for the extended level.
        uint8_t *tail = (uint8_t *)&record + offsetof(struct Record, archive);
        memmove(tail, tail - EXTRA, sizeof record - offsetof(struct Record, archive));
        ok = upgrade(&record.player, &record.level);
    }
    ok = ok && valid();
    return ti_Close(f) && ok;
}

bool load_game(void) {
    selected = -1;
    generation = 0;
    for (int i = 0; i < 2; ++i) {
        if (!read_slot(i) || (selected >= 0 && (int32_t)(record.number - generation) <= 0)) continue;
        selected = i;
        generation = record.number;
        player = record.player;
        level = record.level;
        archive = record.archive;
        stairs = record.stairs;
    }
    if (selected >= 0) return true;
    if (!import_old()) return false;
    record.player = player;
    record.level = level;
    record.archive = archive;
    record.stairs = stairs;
    return valid();
}

bool save_game(void) {
    int next = selected == 0 ? 1 : 0;
    record.number = generation + 1;
    record.player = player;
    record.level = level;
    record.archive = archive;
    record.stairs = stairs;
    if (!valid()) return false;
    uint32_t hash = checksum(sizeof record);
    uint8_t f = ti_Open(slots[next], "w");
    if (!f) return false;
    bool ok = ti_Write(&record, sizeof record, 1, f) == 1 && ti_Write(&hash, sizeof hash, 1, f) == 1;
    if (!ti_Close(f) || !ok || !read_slot(next) || checksum(sizeof record) != hash) return false;
    selected = next;
    generation = record.number;
    return true;
}

void erase_game(void) {
    ti_Delete(SAVE);
    ti_Delete(slots[0]);
    ti_Delete(slots[1]);
}
