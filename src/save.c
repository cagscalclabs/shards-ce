#include <fileioc.h>
#include <stddef.h>
#include <string.h>
#include "camera.h"
#include "library.h"
#include "firewall.h"
#include "tasks.h"
#include "entities.h"
#include "save.h"

// One save, ShrdSav, written as tagged records: a tag byte, a two-byte
// length, then the value. Loading starts from defaults and fills in each
// record it knows, so values added later simply default in older saves,
// and records it does not know are skipped. "SHRD" leads and a digest of
// everything before it trails. A new save is written to ShrdTmp, read back,
// and only then renamed over ShrdSav, so a failed write never costs the
// last good one. Names used by earlier layouts are removed by Clear.
static const char save_name[] = "ShrdSav", spare_name[] = "ShrdTmp", magic[4] = {'S', 'H', 'R', 'D'};
static const char *const retired[] = {"ShrdGrid", "ShrdA09", "ShrdB09", "ShrdA10", "ShrdB10", "ShrdA11",
                                      "ShrdB11", "ShrdA12", "ShrdB12", "ShrdA13", "ShrdB13"};
static struct Slot {
    struct Player player;
    struct Level level;
    struct Archive archive;
    struct Firewall firewall;
} slot;

// Tags are permanent: never renumber or reuse one.
struct Field {
    uint8_t tag;
    uint16_t size, at;
};
#define FIELD(tag, member) {tag, sizeof(((struct Slot *)0)->member), offsetof(struct Slot, member)}
static const struct Field fields[] = {
    FIELD(1, player.pos),       FIELD(2, player.steps),      FIELD(3, player.facing),     FIELD(4, player.lost),
    FIELD(5, player.coffee),    FIELD(6, player.returns),    FIELD(7, player.tokens),     FIELD(8, player.drift),
    FIELD(9, player.seed),      FIELD(20, level.stage),      FIELD(21, level.map),        FIELD(22, level.shards),
    FIELD(23, level.hunter),    FIELD(24, level.budget),     FIELD(25, level.offset_x),   FIELD(26, level.offset_y),
    FIELD(27, level.layout),    FIELD(28, level.light),      FIELD(29, level.threat),     FIELD(30, level.task),
    FIELD(31, level.progress),  FIELD(32, level.spot),       FIELD(33, level.endless),    FIELD(34, level.style),
    FIELD(35, level.density),   FIELD(36, level.origin_x),   FIELD(37, level.origin_y),   FIELD(38, level.world),
    FIELD(39, level.token),     FIELD(40, level.token_kind), FIELD(60, archive.trace),    FIELD(61, archive.origin),
    FIELD(62, archive.count),   FIELD(63, archive.log),      FIELD(64, archive.verified), FIELD(65, archive.page),
    FIELD(66, archive.topic),   FIELD(67, archive.index),    FIELD(68, archive.broken),   FIELD(80, firewall.key),
    FIELD(81, firewall.code),   FIELD(82, firewall.entry),   FIELD(83, firewall.cursor),  FIELD(84, firewall.lamps),
    FIELD(85, firewall.open),   FIELD(86, firewall.unlocked), FIELD(41, level.guise),    FIELD(42, level.revealed)};
#undef FIELD
enum { FIELDS = sizeof fields / sizeof *fields };

// Values a save may leave out.
static void defaults(void) {
    memset(&slot, 0, sizeof slot);
    slot.player.drift = 1;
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
    if (!p->seed || p->facing >= TURN || l->offset_x < -64 || l->offset_x > 63 || l->offset_y < -64 ||
        l->offset_y > 63 || p->coffee > ALTERED || (l->stage != INTRO && p->coffee > REFILLED) ||
        p->lost > MAX_LOST || p->pos >= CELLS || l->stage > WON || l->hunter >= CELLS || a->trace >= CELLS ||
        p->tokens > TOKENS || !p->drift || p->drift > 10 || l->token >= CELLS || l->token_kind > SEEKER ||
        !l->token != !l->token_kind || (l->token_kind && (p->tokens & l->token_kind)) || a->count > CLUES || a->page > CIPHER || a->topic > LEAVE ||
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
    // Only a Mimic wears a disguise, and only a Mimic takes one off.
    if (l->guise >= GUISES || l->revealed > 1 || ((l->guise || l->revealed) && l->threat != MIMIC))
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
    if (l->stage == LIBRARY && a->origin != ZERO && a->origin != DRIFT) return false;
    if (l->stage == VOID) return a->page == READING || a->page == RESPONSE;
    if (p->lost >= MAX_LOST || p->steps >= l->budget || l->stage == WON) return false;
    // The ray walker relies on a closed boundary and a walkable player tile.
    return !l->map[p->pos] && closed(l->map, false);
}

// Every byte between the magic and the digest passes through here.
static uint8_t handle;
static uint32_t digest;
static bool put(const void *src, unsigned n) {
    for (unsigned i = 0; i < n; i++)
        digest = digest * 33 + ((const uint8_t *)src)[i];
    return !n || ti_Write(src, n, 1, handle) == 1;
}
static bool get(void *dst, unsigned n) {
    if (n && ti_Read(dst, n, 1, handle) != 1) return false;
    for (unsigned i = 0; i < n; i++)
        digest = digest * 33 + ((uint8_t *)dst)[i];
    return true;
}

static bool write_file(const char *name) {
    if (!(handle = ti_Open(name, "w"))) return false;
    digest = 0x5348520a;
    bool ok = ti_Write(magic, sizeof magic, 1, handle) == 1;
    for (unsigned i = 0; ok && i < FIELDS; i++) {
        const struct Field *f = &fields[i];
        uint8_t head[3] = {f->tag, (uint8_t)f->size, (uint8_t)(f->size >> 8)};
        ok = put(head, sizeof head) && put((uint8_t *)&slot + f->at, f->size);
    }
    uint32_t sum = digest;
    ok = ok && ti_Write(&sum, sizeof sum, 1, handle) == 1;
    return ti_Close(handle) && ok;
}

static const struct Field *field(uint8_t tag) {
    for (unsigned i = 0; i < FIELDS; i++)
        if (fields[i].tag == tag) return &fields[i];
    return NULL;
}

static bool read_file(const char *name) {
    if (!(handle = ti_Open(name, "r"))) return false;
    defaults();
    digest = 0x5348520a;
    unsigned size = ti_GetSize(handle);
    char lead[sizeof magic];
    bool ok = size >= sizeof magic + 4 && ti_Read(lead, sizeof lead, 1, handle) == 1 && !memcmp(lead, magic, sizeof magic);
    unsigned left = ok ? size - sizeof magic - 4 : 0;
    while (ok && left) {
        uint8_t head[3];
        if (left < sizeof head || !get(head, sizeof head)) {
            ok = false;
            break;
        }
        left -= sizeof head;
        unsigned n = head[1] | head[2] << 8;
        if (n > left) {
            ok = false;
            break;
        }
        left -= n;
        // Keep what fits; anything longer or unknown is read past.
        const struct Field *f = field(head[0]);
        unsigned keep = !f ? 0 : n < f->size ? n : f->size;
        ok = get((uint8_t *)&slot + (f ? f->at : 0), keep);
        for (n -= keep; ok && n;) {
            uint8_t skip[16];
            unsigned k = n < sizeof skip ? n : sizeof skip;
            ok = get(skip, k);
            n -= k;
        }
    }
    uint32_t want = digest, sum;
    ok = ok && ti_Read(&sum, sizeof sum, 1, handle) == 1 && sum == want;
    return ti_Close(handle) && ok && valid();
}

static void take(void) {
    player = slot.player;
    level = slot.level;
    archive = slot.archive;
    firewall = slot.firewall;
}

bool load_game(void) {
    // A spare left by an interrupted save is the newer one, if it is whole.
    if (read_file(spare_name) || read_file(save_name)) {
        take();
        return true;
    }
    return false;
}

bool save_game(void) {
    defaults();
    slot.player = player;
    slot.level = level;
    slot.archive = archive;
    slot.firewall = firewall;
    if (!valid() || !write_file(spare_name)) return false;
    // Read it back and compare before it replaces anything.
    if (!read_file(spare_name) || memcmp(&slot.player, &player, sizeof player) ||
        memcmp(&slot.level, &level, sizeof level) || memcmp(&slot.archive, &archive, sizeof archive) ||
        memcmp(&slot.firewall, &firewall, sizeof firewall)) {
        ti_Delete(spare_name);
        return false;
    }
    ti_Delete(save_name);
    return ti_Rename(spare_name, save_name) == 0;
}

void erase_game(void) {
    ti_Delete(save_name);
    ti_Delete(spare_name);
    for (unsigned i = 0; i < sizeof retired / sizeof *retired; i++)
        ti_Delete(retired[i]);
}
