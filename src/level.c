#include <string.h>
#include <stddef.h>
#include "camera.h"
#include "library.h"
#include "tasks.h"
#include "entities.h"

struct Level level;
const int delta[4] = {-SIZE, 1, SIZE, -1};
// Shared breadth-first search space, also used by the pursuit.
uint16_t queue[CELLS];
uint8_t mark[CELLS];

#ifdef HOST_TEST
static void carve(uint8_t *p, unsigned w, unsigned h) {
    while (h--) {
        memset(p, 0, w);
        p += SIZE;
    }
}
#else
extern void carve(uint8_t *p, unsigned w, unsigned h);
#endif

uint8_t random_byte(void) {
    uint32_t x = player.seed;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    player.seed = x;
    return (uint8_t)x;
}

uint8_t roll(uint8_t limit) { return ((uint16_t)random_byte() * limit) >> 8; }

static unsigned roll_wide(unsigned limit) {
    unsigned r = random_byte() << 8 | random_byte();
    return r % limit;
}

static void seed_cell(int cx, int cy);
static uint8_t cell_roll(uint8_t limit);

// Level !: one continuous hallway, three tiles wide, between two glitching
// doors. Turn right at both corners. The chaser starts well back and waits
// until you run or look at it, and furniture stands in the way.
static void run_hall(void) {
    carve(level.map + AT(1, 2), 29, 3);
    carve(level.map + AT(27, 2), 3, 16);
    carve(level.map + AT(1, 15), 29, 3);
    player.pos = AT(16, 3);
    player.facing = EAST;
    level.hunter = AT(2, 3);
    const uint16_t route[] = {AT(19, 3),  AT(24, 3),  AT(28, 6), AT(28, 12),
                              AT(23, 16), AT(13, 16), AT(3, 16)};
    memcpy(level.shards, route, sizeof route);
    // The furniture is drawn from this run's own seed.
    do
        level.world = (uint32_t)random_byte() << 24 | (uint32_t)random_byte() << 16 | random_byte() << 8 | random_byte();
    while (!level.world);
}

// The furniture weaves across the hall: two pieces in the first stretch,
// two down the side, four along the last, each in a different lane from the
// one before, so you must keep crossing the hall. One per cross-section, a
// few tiles apart, so a lane is always open.
uint16_t run_furniture[RUN_PROPS];
unsigned run_props(const uint16_t **out) {
    static uint32_t built;
    uint16_t *props = run_furniture;
    *out = props;
    if (level.stage != RUN || !level.world) return 0;
    if (built == level.world) return RUN_PROPS;
    built = level.world;
    seed_cell(7, 11);
    unsigned lane = cell_roll(3);
    for (unsigned i = 0; i < RUN_PROPS; i++) {
        if (i) lane = (lane + 1 + cell_roll(2)) % 3;
        unsigned along = cell_roll(2), tile;
        for (;;) {
            if (i < 2)
                tile = AT(20 + 4 * i + along, 2 + lane);
            else if (i < 4)
                tile = AT(27 + lane, 7 + 4 * (i - 2) + along);
            else
                tile = AT(22 - 5 * (i - 4) - along, 15 + lane);
            bool shard = false;
            for (unsigned k = 0; k < MAX_LOST - 1; k++)
                shard |= level.shards[k] == tile;
            if (!shard) break;
            lane = lane == 1 ? 0 : 1; // Off the shard's centre lane.
        }
        props[i] = tile;
    }
    return RUN_PROPS;
}

bool run_prop(unsigned tile) {
    const uint16_t *props;
    for (unsigned i = 0, n = run_props(&props); i < n; i++)
        if (props[i] == tile) return true;
    return false;
}

// Standing back from the desk: close enough that it fills most of the view,
// far enough to see the office around it.
void desk_view(void) {
    player.pos = AT(5, 11);
    level.offset_x = 0;
    level.offset_y = 32;
    player.facing = 16;
}

// Open reading room with paired stacks and three short browsing aisles.
void library_room(void) {
    memset(level.map, 1, CELLS);
    carve(level.map + AT(10, 10), 11, 10);
    carve(level.map + AT(13, 6), 5, 4);
    carve(level.map + AT(6, 12), 4, 5);
    carve(level.map + AT(21, 12), 4, 5);
    for (unsigned x = 12; x <= 18; x += 6)
        for (unsigned y = 11; y <= 18; y++)
            if (y != 14 && y != 15) level.map[AT(x, y)] = 1;
    for (unsigned x = 7; x <= 21; x += 14)
        for (unsigned i = 0; i < 3; i++)
            level.map[AT(x + i, 14)] = 1;
    player.pos = AT(15, 18);
    player.facing = 0;
    level.offset_x = level.offset_y = 0;
}

// A quiet reading hall. The terminal stands in the middle of the main
// passage and the exit door waits at its far end.
static void end_room(void) {
    carve(level.map + AT(14, 8), 3, 15);
    carve(level.map + AT(8, 10), 15, 2);
    carve(level.map + AT(8, 18), 15, 2);
    carve(level.map + AT(7, 9), 4, 12);
    carve(level.map + AT(20, 9), 4, 12);
    carve(level.map + AT(10, 14), 11, 2);
    player.pos = AT(15, 21);
}

static void firewall_room(void) {
    carve(level.map + AT(13, 8), 5, 7);
    player.pos = AT(15, 14);
}

const char *floor_name(unsigned stage) {
    if (stage == level.stage && forest()) return "Dark Forest";
    static const char *const names[] = {"Overgrowth",  "Pump Room",   "Still Water", "Service Tunnels",
                                        "The Atrium",  "Cold Storage", "Power Plant", "The Quarry",
                                        "Night Shift", "Boiler Room", "Pool Rooms",  "Old Timber",
                                        "Signal Lost", "Sea Floor",   "The Annex",   "Afterimage"};
    return names[stage - FIRST];
}

// Weights for MODULES, MAZE, HALL, CAVE, ATRIUM, WARREN; then the light,
// the chance of each occupant (Shadow, Observer, Listener, Mimic) and
// whether the floor goes on forever. As in the Backrooms accounts, the
// lobby, office, warehouse, pool and tunnel levels are endless; caves,
// mazes, plants, hotels and the sea are places with walls at their ends.
// Endless floors use only the layouts that can be built tile by tile:
// modules, halls and atria.
struct Profile {
    uint8_t layouts[LAYOUTS], light, threats[4], endless;
};
static const struct Profile profiles[16] = {
    {{0, 0, 1, 3, 0, 0}, DIM, {0, 0, 1, 2}, 0},             // Overgrowth
    {{2, 0, 1, 0, 0, 0}, DIM | FLICKER, {1, 0, 2, 0}, 1},   // Pump Room
    {{0, 0, 2, 0, 1, 0}, LIT, {0, 2, 0, 1}, 1},             // Still Water
    {{0, 3, 0, 0, 0, 0}, GLOOM, {2, 0, 1, 0}, 0},           // Service Tunnels
    {{0, 0, 1, 0, 3, 0}, LIT, {0, 3, 0, 0}, 1},             // The Atrium
    {{2, 0, 0, 0, 0, 1}, DIM, {0, 1, 0, 2}, 0},             // Cold Storage
    {{0, 2, 0, 0, 0, 1}, GLOOM | FLICKER, {2, 0, 1, 0}, 0}, // Power Plant
    {{0, 0, 0, 3, 0, 0}, GLOOM, {1, 0, 0, 2}, 0},           // The Quarry
    {{3, 0, 0, 0, 0, 0}, DIM, {0, 2, 1, 0}, 1},             // Night Shift
    {{0, 1, 0, 0, 0, 2}, LIT | FLICKER, {1, 0, 2, 0}, 0},   // Boiler Room
    {{1, 0, 2, 0, 0, 0}, LIT, {0, 1, 0, 2}, 1},             // Pool Rooms
    {{1, 0, 0, 0, 0, 2}, DIM, {0, 0, 2, 1}, 0},             // Old Timber
    {{0, 2, 0, 1, 0, 0}, DIM | FLICKER, {1, 2, 0, 0}, 0},   // Signal Lost
    {{0, 0, 1, 2, 0, 0}, GLOOM, {0, 0, 1, 2}, 0},           // Sea Floor
    {{2, 0, 0, 0, 1, 0}, LIT, {1, 1, 1, 1}, 1},             // The Annex
    {{0, 1, 0, 1, 1, 1}, DIM | FLICKER, {1, 1, 1, 1}, 0},   // Afterimage
};

static unsigned weighted(const uint8_t *weights, unsigned n) {
    unsigned total = 0;
    for (unsigned i = 0; i < n; i++)
        total += weights[i];
    unsigned r = roll(total);
    for (unsigned i = 0; i < n; i++) {
        if (r < weights[i]) return i;
        r -= weights[i];
    }
    return 0;
}

// Every 6x6 module has a clear 5x5 interior. One opening always leads
// toward the origin. Additional openings turn corridors into open suites.
static void modules(unsigned interior, unsigned openness) {
    for (unsigned y = 1; y < 31; y += 6) {
        for (unsigned x = 1; x < 31; x += 6) {
            uint8_t *room = level.map + AT(x, y);
            carve(room, 5, 5);
            if (x == 1 && y == 1) continue;
            bool west = y == 1 || (x > 1 && roll(2));
            if (x > 1 && (west || roll(100) < openness)) {
                unsigned width = roll(100) < openness ? 5 : 1;
                carve(room - 1 + SIZE * roll(6 - width), 1, width);
            }
            if (y > 1 && (!west || roll(100) < openness)) {
                unsigned width = roll(100) < openness ? 5 : 1;
                carve(room - SIZE + roll(6 - width), width, 1);
            }
            switch (interior) {
            case 1: // colonnade
                room[AT(1, 1)] = room[AT(3, 1)] = 1;
                room[AT(1, 3)] = room[AT(3, 3)] = 1;
                break;
            case 2: // parallel aisles
                for (unsigned j = 1; j < 4; ++j)
                    room[AT(1, j)] = room[AT(3, j)] = 1;
                break;
            case 3: // staggered partitions
                for (unsigned j = 1; j < 4; ++j)
                    room[AT(j, 1 + ((x + y) / 6 % 2) * 2)] = 1;
                break;
            }
            if (roll(100) < 15 + player.lost * 10) {
                unsigned col = 1 + 2 * roll(2);
                unsigned row = 1 + roll(3);
                room[AT(col, row)] = interior == 2 ? 0 : 1;
            }
        }
    }
    level.map[AT(6, 3)] = 0;
}

// One-tile corridors from a randomized depth-first walk over odd cells.
// Some dead ends are knocked through so the maze has a few loops.
static void maze(unsigned loops) {
    unsigned top = 0;
    queue[top++] = AT(1, 1);
    level.map[AT(1, 1)] = 0;
    while (top) {
        unsigned c = queue[top - 1];
        unsigned x = c % SIZE, y = c / SIZE;
        uint8_t options[4], n = 0;
        for (uint8_t d = 0; d < 4; d++) {
            int nx = (int)x + (d == 1 ? 2 : d == 3 ? -2 : 0), ny = (int)y + (d == 2 ? 2 : d == 0 ? -2 : 0);
            if (nx >= 1 && nx <= 29 && ny >= 1 && ny <= 29 && level.map[AT(nx, ny)]) options[n++] = d;
        }
        if (!n) {
            --top;
            continue;
        }
        uint8_t d = options[roll(n)];
        level.map[c + delta[d]] = 0;
        level.map[c + 2 * delta[d]] = 0;
        queue[top++] = c + 2 * delta[d];
    }
    for (unsigned y = 2; y < 30; y++)
        for (unsigned x = 2; x < 30; x++) {
            unsigned c = AT(x, y);
            if (!level.map[c] || (x + y) % 2 == 0) continue;
            bool across = !level.map[c - 1] && !level.map[c + 1], along = !level.map[c - SIZE] && !level.map[c + SIZE];
            if ((across || along) && roll(100) < loops) level.map[c] = 0;
        }
    // A few small chambers break up the corridors.
    for (unsigned i = 0; i < 3; i++)
        carve(level.map + AT(3 + 2 * roll(12), 3 + 2 * roll(12)), 3, 3);
}

// A wide space broken by scattered pillars and the odd wall stub.
static void hall(unsigned clutter) {
    carve(level.map + AT(1, 1), 30, 30);
    for (unsigned i = 0; i < clutter; i++) {
        unsigned x = 2 + roll(27), y = 2 + roll(27);
        unsigned w = 1 + roll(2), h = roll(3) ? 1 + roll(2) : 3 + roll(4);
        if (roll(2)) {
            unsigned t = w;
            w = h;
            h = t;
        }
        for (unsigned j = 0; j < h && y + j < 30; j++)
            for (unsigned k = 0; k < w && x + k < 30; k++)
                level.map[AT(x + k, y + j)] = 1;
    }
}

// Cellular caverns. Organic walls, pockets and the occasional narrow neck.
static void cave(unsigned fill) {
    for (unsigned y = 1; y < 31; y++)
        for (unsigned x = 1; x < 31; x++)
            level.map[AT(x, y)] = roll(100) < fill;
    for (unsigned pass = 0; pass < 4; pass++) {
        for (unsigned y = 1; y < 31; y++)
            for (unsigned x = 1; x < 31; x++) {
                unsigned c = AT(x, y), walls = 0;
                for (int dy = -1; dy <= 1; dy++)
                    for (int dx = -1; dx <= 1; dx++)
                        if (dx || dy) walls += level.map[c + dy * SIZE + dx];
                mark[c] = walls >= 5 || (pass < 2 && walls == 0);
            }
        for (unsigned y = 1; y < 31; y++)
            for (unsigned x = 1; x < 31; x++)
                level.map[AT(x, y)] = mark[AT(x, y)];
    }
}

// A grand space on a regular grid of square columns.
static void atrium(unsigned spacing) {
    carve(level.map + AT(1, 1), 30, 30);
    for (unsigned y = 3; y + 1 < 30; y += spacing)
        for (unsigned x = 3; x + 1 < 30; x += spacing) {
            level.map[AT(x, y)] = 1;
            if (spacing > 3) level.map[AT(x + 1, y)] = level.map[AT(x, y + 1)] = level.map[AT(x + 1, y + 1)] = 1;
        }
}

// Separate rooms joined by long, narrow halls.
static void warren(unsigned rooms) {
    unsigned px = 3, py = 3;
    for (unsigned i = 0; i < rooms; i++) {
        unsigned w = 3 + roll(5), h = 3 + roll(5);
        unsigned x = 1 + roll(30 - w), y = 1 + roll(30 - h);
        carve(level.map + AT(x, y), w, h);
        unsigned cx = x + w / 2, cy = y + h / 2;
        if (i) {
            // An L-shaped hall from the previous room's centre.
            for (unsigned a = px < cx ? px : cx, b = px < cx ? cx : px; a <= b; a++)
                level.map[AT(a, py)] = 0;
            for (unsigned a = py < cy ? py : cy, b = py < cy ? cy : py; a <= b; a++)
                level.map[AT(cx, a)] = 0;
        }
        px = cx;
        py = cy;
    }
}

// Keep only the largest connected area so every tile can be reached.
// Returns its size and moves the player to its tile nearest the start corner.
static unsigned prune(void) {
    memset(mark, 0, CELLS);
    unsigned best = 0, best_label = 0, label = 0;
    for (unsigned c = SIZE; c < CELLS - SIZE; c++) {
        if (level.map[c] || mark[c]) continue;
        if (++label == 255) break;
        unsigned end = 0;
        queue[end++] = c;
        mark[c] = label;
        for (unsigned head = 0; head < end; head++)
            for (unsigned d = 0; d < 4; d++) {
                unsigned n = queue[head] + delta[d];
                if (level.map[n] || mark[n]) continue;
                mark[n] = label;
                queue[end++] = n;
            }
        if (end > best) {
            best = end;
            best_label = label;
        }
    }
    unsigned start = 0, closest = ~0u;
    for (unsigned c = 0; c < CELLS; c++) {
        if (level.map[c]) continue;
        if (mark[c] != best_label) {
            level.map[c] = 1;
            continue;
        }
        unsigned x = c % SIZE, y = c / SIZE, d = x * x + y * y;
        if (d < closest) {
            closest = d;
            start = c;
        }
    }
    player.pos = start;
    return best;
}

// Face the longest clear line of sight from the start.
static void face_open(void) {
    unsigned best = 0;
    for (unsigned d = 0; d < 4; d++) {
        unsigned run = 0;
        for (unsigned c = player.pos + delta[d]; !level.map[c]; c += delta[d])
            ++run;
        if (run > best) {
            best = run;
            player.facing = d * EAST;
        }
    }
}

bool taken(unsigned tile) {
    if (tile == player.pos || tile == level.hunter || tile == archive.trace || tile == level.token) return true;
    for (unsigned i = 0; i < MAX_LOST - 1; i++)
        if (level.shards[i] == tile) return true;
    for (unsigned i = 0; i < SPOTS; i++)
        if (level.spot[i] == tile) return true;
    return false;
}

unsigned near_tile(unsigned lo, unsigned hi) {
    memset(mark, 0, CELLS);
    unsigned end = 0, count = 0;
    queue[end++] = player.pos;
    mark[player.pos] = 1;
    for (unsigned head = 0; head < end; head++) {
        unsigned c = queue[head];
        if (mark[c] > hi + 1) break;
        if (mark[c] > lo && !taken(c) && !solid_spot(c)) ++count;
        for (unsigned d = 0; d < 4; d++) {
            unsigned n = c + delta[d];
            if (level.map[n] || mark[n]) continue;
            mark[n] = mark[c] + 1;
            queue[end++] = n;
        }
    }
    if (!count) return 0;
    unsigned pick = roll_wide(count);
    for (unsigned i = 0; i < end; i++) {
        unsigned c = queue[i];
        if (mark[c] > lo && mark[c] <= hi + 1 && !taken(c) && !solid_spot(c) && !pick--) return c;
    }
    return 0;
}

unsigned far_tile(unsigned min_distance, bool (*fits)(unsigned tile)) {
    memset(mark, 0, CELLS);
    unsigned end = 0;
    queue[end++] = player.pos;
    mark[player.pos] = 1;
    for (unsigned head = 0; head < end; head++)
        for (unsigned d = 0; d < 4; d++) {
            unsigned n = queue[head] + delta[d];
            if (level.map[n] || mark[n]) continue;
            mark[n] = mark[queue[head]] < 255 ? mark[queue[head]] + 1 : 255;
            queue[end++] = n;
        }
    // Keep the distances in queue order: the tests below may reuse mark.
    for (unsigned i = 0; i < end; i++)
        queue[i] = queue[i] | (unsigned)(mark[queue[i]] < 63 ? mark[queue[i]] : 63) << 10;
    for (;; min_distance /= 2) {
        unsigned count = 0;
        for (unsigned i = 0; i < end; i++) {
            unsigned t = queue[i] & 1023;
            if (queue[i] >> 10 > min_distance && !taken(t) && (!fits || fits(t))) ++count;
        }
        if (!count) {
            if (!min_distance) return 0;
            continue;
        }
        unsigned pick = roll_wide(count);
        for (unsigned i = 0; i < end; i++) {
            unsigned t = queue[i] & 1023;
            if (queue[i] >> 10 > min_distance && !taken(t) && (!fits || fits(t)) && !pick--) return t;
        }
    }
}

// ------------------------------------------------------------ endless floors
// Every world tile is a pure function of the world seed and its position,
// so walking back the way you came finds the same rooms. Each layout is cut
// into cells; a cell owns a square block of tiles and draws all of them from
// its own random stream.
static uint32_t cell_state;
static int paint_x0, paint_y0, paint_x1, paint_y1; // World rectangle, half open.

static void seed_cell(int cx, int cy) {
    uint32_t h = level.world ^ (uint32_t)(int32_t)cx * 0x9E3779B1u ^ (uint32_t)(int32_t)cy * 0x85EBCA77u;
    h ^= h >> 15;
    h *= 0x2C1B3C6Du;
    h ^= h >> 12;
    cell_state = h | 1;
}

static uint8_t cell_roll(uint8_t limit) {
    uint32_t x = cell_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    cell_state = x;
    return ((uint16_t)(uint8_t)x * limit) >> 8;
}

static int floor_div(int a, int b) { return a >= 0 ? a / b : -((b - 1 - a) / b); }

static void put(int wx, int wy, uint8_t wall) {
    if (wx < paint_x0 || wx >= paint_x1 || wy < paint_y0 || wy >= paint_y1) return;
    level.map[AT(wx - level.origin_x, wy - level.origin_y)] = wall;
}

// The endless form of modules(): a 5 x 5 room with walls to the west and
// north. One of those two always opens, so every room has a way onward.
static void module_cell(int cx, int cy) {
    int bx = cx * 6, by = cy * 6;
    unsigned openness = level.density, interior = level.style & 3, extra = 15 + 10 * (level.style >> 2);
    seed_cell(cx, cy);
    for (int y = 1; y < 6; y++)
        for (int x = 1; x < 6; x++)
            put(bx + x, by + y, 0);
    put(bx, by, 1);
    bool west = cell_roll(2);
    for (unsigned side = 0; side < 2; side++) {
        bool open = (side ? !west : west) || cell_roll(100) < openness;
        unsigned width = cell_roll(100) < openness ? 5 : 1, at = cell_roll(6 - width);
        for (unsigned i = 0; i < 5; i++) {
            bool gap = open && i >= at && i < at + width;
            if (side)
                put(bx + 1 + (int)i, by, !gap);
            else
                put(bx, by + 1 + (int)i, !gap);
        }
    }
    int rx = bx + 1, ry = by + 1;
    switch (interior) {
    case 1: // colonnade
        put(rx + 1, ry + 1, 1), put(rx + 3, ry + 1, 1), put(rx + 1, ry + 3, 1), put(rx + 3, ry + 3, 1);
        break;
    case 2: // parallel aisles
        for (int j = 1; j < 4; ++j)
            put(rx + 1, ry + j, 1), put(rx + 3, ry + j, 1);
        break;
    case 3: // staggered partitions
        for (int j = 1; j < 4; ++j)
            put(rx + j, ry + 1 + ((cx + cy) & 1) * 2, 1);
        break;
    }
    if (cell_roll(100) < extra) {
        int col = 1 + 2 * cell_roll(2), row = 1 + cell_roll(3);
        put(rx + col, ry + row, interior != 2);
    }
}

// The endless form of hall(): open ground with a few pillars and wall stubs.
static void hall_cell(int cx, int cy) {
    int bx = cx * 8, by = cy * 8;
    seed_cell(cx, cy);
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++)
            put(bx + x, by + y, 0);
    for (unsigned n = level.density - 1 + cell_roll(3); n; n--) {
        int x = cell_roll(8), y = cell_roll(8);
        int w = 1 + cell_roll(2), h = cell_roll(3) ? 1 + cell_roll(2) : 3 + cell_roll(4);
        if (cell_roll(2)) {
            int t = w;
            w = h;
            h = t;
        }
        for (int j = 0; j < h && y + j < 8; j++)
            for (int k = 0; k < w && x + k < 8; k++)
                put(bx + x + k, by + y + j, 1);
    }
}

// The wood: scattered trunks, thicker in some stretches than others, with
// a clearing at the middle and around each page. Past its edge the trees
// close up completely.
static int16_t page_x[FOREST_PAGES], page_y[FOREST_PAGES];
static uint32_t pages_built;
static void forest_pages(void) {
    if (pages_built == level.world) return;
    pages_built = level.world;
    // One page in each of the eight regions around the middle.
    enum { REGION = FOREST_SIZE / 3 };
    for (unsigned i = 0, r = 0; i < FOREST_PAGES; i++, r++) {
        if (r == 4) ++r;
        seed_cell(-1000 - (int)i, -1000);
        page_x[i] = (int16_t)((r % 3) * REGION + 6 + cell_roll(REGION - 12));
        page_y[i] = (int16_t)((r / 3) * REGION + 6 + cell_roll(REGION - 12));
    }
}

static uint8_t forest_tile(int wx, int wy) {
    if (wx < 0 || wy < 0 || wx >= FOREST_SIZE || wy >= FOREST_SIZE) return 1;
    int cx = wx - FOREST_SIZE / 2, cy = wy - FOREST_SIZE / 2;
    if (cx >= -2 && cx <= 2 && cy >= -2 && cy <= 2) return 0;
    for (unsigned i = 0; i < FOREST_PAGES; i++) {
        int dx = wx - page_x[i], dy = wy - page_y[i];
        if (dx >= -1 && dx <= 1 && dy >= -1 && dy <= 1) return 0;
    }
    seed_cell(wx >> 3, (wy >> 3) + 1000);
    uint8_t thick = 10 + cell_roll(22);
    seed_cell(wx, wy);
    return cell_roll(100) < thick;
}

#ifdef HOST_TEST
// The tests walk the whole wood.
uint8_t forest_at(int wx, int wy) {
    forest_pages();
    return forest_tile(wx, wy);
}
void forest_page_at(unsigned i, int *x, int *y) {
    forest_pages();
    *x = page_x[i];
    *y = page_y[i];
}
#endif

unsigned forest_page(unsigned i) {
    if (!forest() || (level.progress >> i) & 1) return 0;
    forest_pages();
    int x = page_x[i] - level.origin_x, y = page_y[i] - level.origin_y;
    return x < 1 || x >= SIZE - 1 || y < 1 || y >= SIZE - 1 ? 0 : AT(x, y);
}

static void cells(int period, void (*cell)(int, int)) {
    for (int cy = floor_div(paint_y0, period); cy <= floor_div(paint_y1 - 1, period); cy++)
        for (int cx = floor_div(paint_x0, period); cx <= floor_div(paint_x1 - 1, period); cx++)
            cell(cx, cy);
}

// Generate window cells [x0, x1) x [y0, y1) from the world.
static void paint(int x0, int y0, int x1, int y1) {
    paint_x0 = level.origin_x + x0;
    paint_y0 = level.origin_y + y0;
    paint_x1 = level.origin_x + x1;
    paint_y1 = level.origin_y + y1;
    if (level.layout == FOREST) {
        forest_pages();
        for (int wy = paint_y0; wy < paint_y1; wy++)
            for (int wx = paint_x0; wx < paint_x1; wx++)
                put(wx, wy, forest_tile(wx, wy));
    } else if (level.layout == MODULES) {
        cells(6, module_cell);
    } else if (level.layout == HALL) {
        cells(8, hall_cell);
    } else {
        // Atrium: square columns on a regular grid, one or two tiles wide.
        int s = level.density;
        for (int wy = paint_y0; wy < paint_y1; wy++)
            for (int wx = paint_x0; wx < paint_x1; wx++) {
                int mx = wx - floor_div(wx, s) * s, my = wy - floor_div(wy, s) * s;
                put(wx, wy, mx <= (s > 3) && my <= (s > 3));
            }
    }
}

void fog_edges(void) {
    if (!level.endless) return;
    for (unsigned i = 0; i < SIZE; i++)
        level.map[i] = level.map[CELLS - SIZE + i] = level.map[i * SIZE] = level.map[i * SIZE + SIZE - 1] = FOG;
}

// Tiles reachable from start, counting up to limit.
static unsigned reach(unsigned start, unsigned limit) {
    memset(mark, 0, CELLS);
    unsigned end = 1;
    queue[0] = start;
    mark[start] = 1;
    for (unsigned head = 0; head < end && end < limit; head++)
        for (unsigned d = 0; d < 4; d++) {
            unsigned n = queue[head] + delta[d];
            if (level.map[n] || mark[n]) continue;
            mark[n] = 1;
            queue[end++] = n;
        }
    return end;
}

// Fill the window and start near its centre, somewhere with room to roam.
static void endless_floor(void) {
    level.endless = 1;
    for (;;) {
        level.world = (uint32_t)random_byte() << 24 | (uint32_t)random_byte() << 16 | random_byte() << 8 | random_byte();
        // The wood is entered at its middle.
        level.origin_x = level.origin_y = level.layout == FOREST ? FOREST_SIZE / 2 - SIZE / 2 : 0;
        paint(0, 0, SIZE, SIZE);
        fog_edges();
        for (unsigned r = 0; r < SIZE / 2 - MARGIN; r++)
            for (unsigned y = SIZE / 2 - r; y <= SIZE / 2 + r; y++)
                for (unsigned x = SIZE / 2 - r; x <= SIZE / 2 + r; x++) {
                    unsigned c = AT(x, y);
                    if (level.map[c] || reach(c, 300) < 300) continue;
                    player.pos = c;
                    face_open();
                    return;
                }
    }
}

static unsigned shifted(unsigned tile, int dx, int dy) {
    if (!tile) return 0;
    int x = (int)(tile % SIZE) - dx, y = (int)(tile / SIZE) - dy;
    return x < 1 || x >= SIZE - 1 || y < 1 || y >= SIZE - 1 ? 0 : AT(x, y);
}

// Somewhere the player can walk to if possible; else any free open tile in
// view, which the world beyond the window may still connect.
static unsigned place_again(unsigned min_distance) {
    unsigned t = far_tile(min_distance, NULL);
    for (unsigned start = roll_wide(CELLS), i = 0; !t && i < CELLS; i++) {
        unsigned c = (start + i) % CELLS;
        if (!level.map[c] && !taken(c)) t = c;
    }
    return t;
}

bool recentre(void) {
    if (!level.endless || !(ordinary(level.stage) || level.stage == ZERO || level.stage == VOID)) return false;
    int x = player.pos % SIZE, y = player.pos / SIZE;
    int dx = x < MARGIN ? -MARGIN : x >= SIZE - MARGIN ? MARGIN : 0;
    int dy = y < MARGIN ? -MARGIN : y >= SIZE - MARGIN ? MARGIN : 0;
    if (!dx && !dy) return false;
    int shift = dy * SIZE + dx;
    if (shift > 0)
        memmove(level.map, level.map + shift, CELLS - shift);
    else
        memmove(level.map - shift, level.map, CELLS + shift);
    level.origin_x += dx;
    level.origin_y += dy;
    // The new strip, and the old fog ring that slid inward. Each strip is
    // painted from bounds computed up front: ez80-clang miscompiled the
    // earlier form (one guarded call per direction), clobbering the carry
    // between the compare and "call c", so northward strips were never
    // painted and the old fog row stayed behind as an invisible wall.
    int lo = SIZE - MARGIN - 1, hi = MARGIN + 1;
    if (dx) paint(dx > 0 ? lo : 0, 0, dx > 0 ? SIZE : hi, SIZE);
    if (dy) paint(0, dy > 0 ? lo : 0, SIZE, dy > 0 ? SIZE : hi);
    fog_edges();
    player.pos -= shift;
    // Things left behind do not wait. They turn up again somewhere ahead.
    bool hunted = level.hunter, traced = archive.trace;
    unsigned held = level.stage == VOID ? 0 : player.lost;
    level.hunter = shifted(level.hunter, dx, dy);
    archive.trace = shifted(archive.trace, dx, dy);
    // A token left behind turns up near you again.
    if (level.token && !(level.token = shifted(level.token, dx, dy))) level.token = near_tile(3, 6);
    if (!level.token) level.token_kind = 0;
    for (unsigned i = 0; i < held; i++)
        level.shards[i] = shifted(level.shards[i], dx, dy);
    bool scattered = false;
    for (unsigned i = 0; i < SPOTS; i++) {
        unsigned was = level.spot[i];
        level.spot[i] = shifted(was, dx, dy);
        scattered |= was && !level.spot[i];
    }
    if (hunted && !level.hunter) level.hunter = place_again(10);
    for (unsigned i = 0; i < held; i++)
        if (!level.shards[i]) level.shards[i] = place_again(6);
    task_relocate(scattered);
    if (traced && !archive.trace) archive.trace = place_again(8);
    return true;
}

// Now and then a fracture lands somewhere no record mentions.
static void forest_floor(void) {
    level.layout = FOREST;
    level.light = GLOOM;
    level.threat = 1; // OBSERVER
    level.budget = FOREST_BUDGET;
    endless_floor();
    level.hunter = far_tile(12, NULL);
    for (unsigned i = 0; i < player.lost; ++i)
        level.shards[i] = far_tile(6, NULL);
    level.task = FOREST_TASK;
    level.progress = 0;
}

// A Mimic passes for something worth picking up on this floor: a shard, a
// printout, or a token you have not found yet.
static void disguise(void) {
    uint8_t options[GUISES], n = 0;
    options[n++] = GUISE_SHARD;
    options[n++] = GUISE_TRACE;
    if (!(player.tokens & DECODER)) options[n++] = GUISE_DECODER;
    if (!(player.tokens & SEEKER)) options[n++] = GUISE_SEEKER;
    level.guise = options[roll(n)];
}

static void ordinary_floor(void) {
    if (player.lost && roll(16) == 0) {
        forest_floor();
        return;
    }
    const struct Profile *p = &profiles[level.stage - FIRST];
    level.layout = weighted(p->layouts, LAYOUTS);
    level.light = p->light;
    level.threat = weighted(p->threats, 4);
    unsigned tight = player.lost * 5;
    if (p->endless) {
        if (level.layout == MODULES) {
            level.style = roll(4) | player.lost << 2;
            level.density = 85 - roll(4) * 13 - tight;
        } else if (level.layout == HALL) {
            level.density = 3 + roll(2) + player.lost / 2;
        } else {
            level.density = 3 + roll(3);
        }
        endless_floor();
    } else do {
        memset(level.map, 1, CELLS);
        switch (level.layout) {
        case MODULES:
            modules(roll(4), 85 - roll(4) * 13 - tight);
            break;
        case MAZE:
            maze(30 - tight / 2 + roll(20));
            break;
        case HALL:
            hall(40 + roll(30) + tight * 2);
            break;
        case CAVE:
            cave(42 + roll(6) + tight / 5);
            break;
        case ATRIUM:
            atrium(3 + roll(3));
            break;
        default:
            warren(7 + roll(5));
            break;
        }
    } while (prune() < 260);
    if (!p->endless) face_open();
    if (player.lost) level.hunter = far_tile(12, NULL);
    if (level.hunter && level.threat == MIMIC) disguise();
    for (unsigned i = 0; i < player.lost; ++i)
        level.shards[i] = far_tile(6, NULL);
    task_setup();
}

void generate(void) {
    archive.trace = 0;
    level.budget = step_budget(player.lost);
    level.offset_x = level.offset_y = 0;
    memset(level.map, 1, CELLS);
    memset(level.shards, 0, sizeof level.shards);
    memset(level.spot, 0, sizeof level.spot);
    level.hunter = level.token = level.token_kind = 0;
    level.guise = level.revealed = 0;
    level.layout = level.light = level.threat = level.task = level.progress = 0;
    level.endless = level.style = level.density = 0;
    level.origin_x = level.origin_y = 0;
    level.world = 0;
    player.steps = player.facing = 0;
    player.pos = AT(3, 3);
    if (level.stage == INTRO || level.stage == WON) {
        carve(level.map + AT(2, 4), 7, 4);
        carve(level.map + AT(3, 9), 5, 4);
        level.map[DOOR] = 0;
        player.pos = AT(5, 11);
        if (level.stage == WON) desk_view();
        return;
    }
    if (level.stage == LIBRARY) {
        archive.origin = ZERO;
        library_room();
        // A token you lack waits on the way to the terminal.
        if (player.tokens != TOKENS) {
            uint8_t missing = TOKENS & ~player.tokens;
            level.token_kind = missing == TOKENS ? (roll(2) ? DECODER : SEEKER) : missing;
            level.token = AT(15, 17);
        }
        return;
    }
    if (level.stage == END) {
        end_room();
        return;
    }
    if (level.stage == FIREWALL) {
        firewall_room();
        return;
    }
    if (level.stage == VOID) {
        // Rooms of every size and kind, with no lights and no end.
        level.layout = MODULES;
        level.style = roll(4) | 3 << 2;
        level.density = 45 + roll(40);
        level.progress = DONE;
        endless_floor();
        return;
    }
    if (level.stage == RUN) {
        run_hall();
        return;
    }
    if (level.stage == ZERO) {
        // The familiar office floor, and it never ends.
        level.layout = MODULES;
        level.density = 85;
        endless_floor();
        return;
    }
    ordinary_floor();
}
