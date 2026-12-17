#include <fileioc.h>
#include <string.h>
#include "camera.h"
#include "library.h"
#include "firewall.h"
#include "tasks.h"
#include "save.h"

// A complete slot has a sequence number and a trailing digest. Never write
// to the selected slot. The commit point is a successful read-back.
// Checkpoints from before The Firewall cannot describe the new ending, so
// this layout uses new names and older files are simply not offered.
static const char *const slots[] = {"ShrdA12", "ShrdB12"};
static const char *const retired[] = {"ShrdGrid", "ShrdA09", "ShrdB09", "ShrdA10", "ShrdB10", "ShrdA11", "ShrdB11"};
static int selected = -1;
static uint32_t generation;
static struct {
    uint32_t number;
    struct Player player;
    struct Level level;
    struct Archive archive;
    struct Firewall firewall;
    struct Journey route;
} slot;

static uint32_t checksum(void) {
    uint32_t hash = 0x5348520a;
    const uint8_t *bytes = (const uint8_t *)&slot;
    for (unsigned i = 0; i < sizeof slot; ++i)
        hash = hash * 33 + bytes[i];
    return hash;
}

static bool closed(const uint8_t *map, bool bits) {
    for (unsigned i = 0; i < CELLS; i++) {
        if (i >= SIZE && i < CELLS - SIZE && i % SIZE && i % SIZE != SIZE - 1) continue;
        if (!(bits ? (map[i >> 3] >> (i & 7)) & 1 : map[i])) return false;
    }
    return true;
}

static bool valid(void) {
    const struct Level *l = &slot.level;
    const struct Player *p = &slot.player;
    const struct Archive *a = &slot.archive;
    const struct Firewall *f = &slot.firewall;
    const struct Journey *j = &slot.route;
    if (!p->seed || p->facing >= TURN || l->offset_x < -64 || l->offset_x > 63 || l->offset_y < -64 ||
        l->offset_y > 63 || p->coffee > ALTERED || (l->stage != INTRO && p->coffee > REFILLED) ||
        p->lost > MAX_LOST || p->pos >= CELLS || l->stage > WON || l->hunter >= CELLS || a->trace >= CELLS ||
        a->paused_hunter >= CELLS || a->count > CLUES || a->page > CIPHER || a->topic > LEAVE ||
        a->index >= CLUES || l->layout > FOREST || l->threat > 3 || l->task > FOREST_TASK ||
        f->key >= 16 || f->cursor >= CODE_DIGITS || f->lamps >= 8 || (f->open && l->stage != FIREWALL) ||
        f->unlocked > 1 || (f->unlocked && (l->stage != FIREWALL || f->open)))
        return false;
    // Endless floors: only the layouts built tile by tile, with sane settings.
    if (l->endless > 1 || (l->endless && !(ordinary(l->stage) || l->stage == ZERO || l->stage == LIBRARY || l->stage == VOID)) ||
        (l->endless && l->layout != MODULES && l->layout != HALL && l->layout != ATRIUM && l->layout != FOREST) ||
        (l->endless && l->layout == ATRIUM && (l->density < 3 || l->density > 5)) ||
        (l->endless && l->layout == HALL && (l->density < 1 || l->density > 8)) || l->style > 31)
        return false;
    // The wood: endless, watched, and always set its pages.
    if ((l->layout == FOREST) != (l->task == FOREST_TASK) ||
        (l->layout == FOREST && (!l->endless || l->threat != 1 || !(ordinary(l->stage) || l->stage == LIBRARY))))
        return false;
    for (unsigned i = 0; i < CODE_DIGITS; i++)
        if (f->code[i] > 9 || f->entry[i] > 9) return false;
    if (a->page != CLOSED && a->page != RELEASE && a->page != CIPHER && a->topic == VERIFY &&
        a->index >= a->count)
        return false;
    if (a->page == CIPHER && (l->stage != END || (a->count && a->index >= a->count))) return false;
    for (unsigned i = 0; i < a->count; ++i)
        if (a->log[i] >= CLUES) return false;
    for (unsigned i = 0; i < MAX_LOST - 1; ++i)
        if (l->shards[i] >= CELLS) return false;
    for (unsigned i = 0; i < SPOTS; ++i)
        if (l->spot[i] >= CELLS) return false;
    if (a->page == RELEASE && (l->stage != LIBRARY || a->origin != ZERO)) return false;
    if (l->stage == LIBRARY && a->origin != ZERO) {
        if (!ordinary(a->origin) || !j->pos || j->pos >= CELLS || j->facing >= TURN || j->x < -64 ||
            j->x > 63 || j->y < -64 || j->y > 63 || ((j->walls[j->pos >> 3] >> (j->pos & 7)) & 1) ||
            !closed(j->walls, true))
            return false;
    }
    if (l->stage == VOID) return a->page == READING || a->page == RESPONSE;
    if (p->lost >= MAX_LOST || p->steps >= l->budget || l->stage == WON) return false;
    // The ray walker relies on a closed boundary and a walkable player tile.
    return !l->map[p->pos] && closed(l->map, false);
}

static bool read_slot(int index) {
    uint8_t f = ti_Open(slots[index], "r");
    if (!f) return false;
    uint32_t hash;
    bool ok = ti_GetSize(f) == sizeof slot + sizeof hash && ti_Read(&slot, sizeof slot, 1, f) == 1 &&
              ti_Read(&hash, sizeof hash, 1, f) == 1 && hash == checksum() && valid();
    return ti_Close(f) && ok;
}

bool load_game(void) {
    selected = -1;
    generation = 0;
    for (int i = 0; i < 2; ++i) {
        if (!read_slot(i) || (selected >= 0 && (int32_t)(slot.number - generation) <= 0)) continue;
        selected = i;
        generation = slot.number;
        player = slot.player;
        level = slot.level;
        archive = slot.archive;
        firewall = slot.firewall;
        journey = slot.route;
    }
    return selected >= 0;
}

bool save_game(void) {
    int next = selected == 0 ? 1 : 0;
    memset(&slot, 0, sizeof slot);
    slot.number = generation + 1;
    slot.player = player;
    slot.level = level;
    slot.archive = archive;
    slot.firewall = firewall;
    slot.route = journey;
    if (!valid()) return false;
    uint32_t hash = checksum();
    uint8_t f = ti_Open(slots[next], "w");
    if (!f) return false;
    bool ok = ti_Write(&slot, sizeof slot, 1, f) == 1 && ti_Write(&hash, sizeof hash, 1, f) == 1;
    if (!ti_Close(f) || !ok || !read_slot(next) || checksum() != hash) return false;
    selected = next;
    generation = slot.number;
    return true;
}

void erase_game(void) {
    ti_Delete(slots[0]);
    ti_Delete(slots[1]);
    for (unsigned i = 0; i < sizeof retired / sizeof *retired; i++)
        ti_Delete(retired[i]);
}
