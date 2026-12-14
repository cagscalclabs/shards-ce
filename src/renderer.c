#include <graphx.h>
#include <sys/timers.h>
#include <time.h>
#include <string.h>
#include "renderer.h"
#include "camera.h"
#include "events.h"
#include "library.h"
#include "stairs.h"
#include "entities.h"
#include "sprites.h"

enum { SKY = 1, FLOOR, WALL, WHITE = 10, CYAN, RED, GOLD, BROWN, GRAY, DARK };
struct Theme {
    uint8_t r, g, b;
};
static const struct Theme themes[] = {
    {167, 181, 182}, {222, 198, 97},  {104, 160, 86},  {104, 137, 145},      {104, 203, 215},
    {191, 120, 75},  {205, 218, 179}, {160, 205, 240}, {128, 119, 168},      {163, 146, 132},
    {73, 110, 154},  {199, 78, 58},   {68, 158, 169},  {171, 115, 69},       {183, 95, 193},
    {58, 120, 129},  {205, 160, 107}, {169, 175, 198}, [RUN] = {240, 38, 34}};
enum { LAMP = DARK + 1, WIRE, PILOT, HAZE };
enum { INK = PALETTE_SIZE, SLATE, GREEN, TEAL, ROSE, RUST, INDIGO, CREAM, CAPTION };
static uint16_t colors[CAPTION + 1] = {[WHITE] = 0x7fff, 0x37ff, 0x7d08,         0x7f40, 0x4165,
                                       0x5294,           0x1086, [INK] = 0x0421, 0x294c, 0x238a,
                                       0x01d2,           0x7854, 0x6109,         0x1950, 0x7ef1};
static uint16_t depth[80];

void renderer_init(void) {
    build_projection();
    build_ground();
    gfx_SetTextBGColor(0);
    gfx_SetTextTransparentColor(0);
    gfx_SetTextFGColor(WHITE);
}

static uint16_t tint(const struct Theme *t, unsigned k) {
    unsigned r = t->r * k / 64, g = t->g * k / 64, b = t->b * k / 64;
    return gfx_RGBTo1555(r > 255 ? 255 : r, g > 255 ? 255 : g, b > 255 ? 255 : b);
}

static bool materials(unsigned id, unsigned loss) {
    static unsigned previous = 255, dim = 255;
    if (previous == id && dim == loss) return false;
    enum Material m = material_for(id);
    if (previous != id) build_surface(m);
    previous = id;
    dim = loss;
    static const uint8_t tones[] = {13, 23, 36, 53, 64, 71, 85};
    const struct Theme *t = &themes[id];
    struct Theme accent = {244, 163, 55};
    if (m == TILE || m == IVY) accent = (struct Theme){30, 102, 93};
    if (m == ALARM) accent = (struct Theme){255, 220, 140};
    if (m == SIGNAL) accent = (struct Theme){90, 233, 224};
    for (int shade = 0; shade < 7; shade++) {
        int strength = 64 - 8 * shade - loss * (shade >= 3 ? 10 : 7);
        unsigned k = strength > 2 ? strength : 2;
        for (int i = 0; i < 7; i++)
            colors[WALL_INK + 8 * shade + i] = tint(t, k * tones[i] / 64);
        colors[WALL_INK + 8 * shade + 7] = tint(&accent, k);
    }
    static const uint8_t carpet[] = {32, 28, 36, 31, 32, 34, 32, 41};
    static const uint8_t hard[] = {31, 30, 32, 14, 38, 33, 35, 34};
    static const uint8_t water[] = {30, 27, 31, 23, 35, 43, 57, 48};
    const uint8_t *floor = m == TILE || id == FIRST + 13           ? water
                           : m == PAPER || m == OFFICE || m == IVY ? carpet
                                                                   : hard;
    for (int band = 0; band < 5; band++)
        for (int i = 0; i < 8; i++)
            colors[GROUND_INK + 8 * band + i] = tint(t, floor[i] * (12 - 2 * band) * (6 - loss) / 72);
    return true;
}

static void palette(unsigned loss) {
    unsigned id = distorted() ? ZERO : level.stage;
    if (id == WON) id = INTRO;
    if (!materials(id, loss)) return;
    const struct Theme *t = &themes[id];
    for (unsigned i = 1; i < 10; ++i) {
        unsigned k = i == SKY ? 12 : i == FLOOR ? 6 : 16 - 2 * (i - WALL);
        int brightness = (int)k - (int)loss * (i >= WALL + 3 ? 3 : 2);
        k = brightness > 0 ? brightness : 0;
        colors[i] = gfx_RGBTo1555(t->r * k / 16, t->g * k / 16, t->b * k / 16);
    }
    colors[LAMP] = loss >= 3 ? 0x51e5 : loss ? 0x57bc : 0x7ffa;
    colors[WIRE] = loss > 2 ? 0x2d6a : 0x52d2;
    colors[PILOT] = 0x7043;
    for (unsigned i = 0; i < 6; ++i) {
        unsigned k = (6 - i) * (6 - loss);
        colors[HAZE + 2 * i] = gfx_RGBTo1555(t->r * k / 48, t->g * k / 48, t->b * k / 48);
        colors[HAZE + 2 * i + 1] = gfx_RGBTo1555(t->r * k / 96, t->g * k / 96, t->b * k / 96);
    }
    gfx_SetPalette(colors, sizeof colors, 0);
}

static void box(int x, int y, int w, int h, uint8_t color) {
    gfx_SetColor(color);
    gfx_FillRectangle(x, y, w, h);
}

static void center(const char *text, int y) {
    gfx_PrintStringXY(text, (320 - (int)gfx_GetStringWidth(text)) / 2, y);
}

// Original eight-pixel silhouettes. Transparent cells leave scenery intact.
static const char *const art[][8] = {
    {"......w.", "....wct.", "...wct..", "..cctw..", ".ttwt...", "..wn....", ".ct.....", ".c......"},
    {"..sk....", "..rr..s.", "...dskk.", "..ksk.k.", ".k.dk.k.", ".k.kk..k", "k..k.k.k", "..kd.ks."},
    {"..gggg..", ".mmmmmm.", ".mrrgm..", ".mmddm..", ".mdwdm..", ".mdwwm..", ".mmmmm..", "........"},
    {"........", "........", "...ww...", "...www..", "bbbbbbbb", ".b....b.", ".b....b.", ".b....b."},
    {"..bbbb..", "..bddb..", "..bddb..", "..bddb..", "..bdgb..", "..bddb..", "..bddb..", "..bddb.."},
    {"........", "..mmmm..", "..mwwm..", "..mmmm..", "........", "........", "........", "........"},
    {".gggg...", ".gwwwg..", ".gwddwg.", ".gwwwwg.", ".gwddwg.", ".gwwwwg.", ".gggggg.", "........"},
    {"..k..k..", ".kssssk.", "kkwkkwkk", "kwwrrwwk", "kmwrrwmk", ".kkmmkk.", ".k.kk.k.", "..k..k.."},
    {"wf....fw", "prf..frp", "ffmwwmff", "...ms...", "..mffm..", ".mmssmm.", ".s.mm.s.", "..m..m.."},
    {"......w.", "....wct.", "...wct..", "..cctr..", ".ttrt...", "..rn....", ".ct.....", ".c......"}};
// convimg stores two pixels per byte. Palette slot zero is transparent.
#define FRAME(name)                                                                                     \
    _Static_assert(name##_width == 16 && name##_height == 16 && name##_size == 128,                     \
                   #name " must be 16x16 at 4 bpp")
FRAME(shard);
FRAME(shadow);
FRAME(brewer);
FRAME(desk);
FRAME(door);
FRAME(clock);
FRAME(trace);
FRAME(observer);
FRAME(listener);
FRAME(mimic);
FRAME(shadow1);
FRAME(shadow2);
FRAME(observer1);
FRAME(observer2);
FRAME(listener1);
FRAME(listener2);
FRAME(mimic1);
FRAME(mimic2);
#undef FRAME
static const uint8_t *const detailed[] = {
    shard_data,     shadow_data,    brewer_data,    desk_data,      door_data,    clock_data,
    trace_data,     observer_data,  listener_data,  mimic_data,     shadow1_data, shadow2_data,
    observer1_data, observer2_data, listener1_data, listener2_data, mimic1_data,  mimic2_data};
static const uint8_t sprite_ink[16] = {0,   WHITE, CYAN,  RED,  GOLD, BROWN, GRAY,   DARK,
                                       INK, SLATE, GREEN, TEAL, ROSE, RUST,  INDIGO, CREAM};
static const uint8_t ink[128] = {['c'] = CYAN,  ['w'] = WHITE,  ['d'] = DARK,  ['m'] = GRAY,
                                 ['r'] = RED,   ['g'] = GOLD,   ['b'] = BROWN, ['k'] = INK,
                                 ['s'] = SLATE, ['v'] = GREEN,  ['t'] = TEAL,  ['i'] = ROSE,
                                 ['p'] = RUST,  ['n'] = INDIGO, ['f'] = CREAM};

static bool visible_threat;
static unsigned pose;

// Sleep between changes and never wake a static view for a hidden entity.
static unsigned motion(void) {
    static const uint8_t slow[] = {0, 0, 0, 0, 0, 1, 2, 1};
    static const uint8_t gait[] = {0, 1, 0, 2};
    unsigned t = clock() >> 12;
    return threat() == OBSERVER || threat() == MIMIC ? slow[t & 7] : gait[(t >> 1) & 3];
}

bool animate_threat(void) { return visible_threat && pose != motion(); }

static void project(unsigned tile, unsigned kind) {
    int x = (int)(tile % SIZE) - (int)(player.pos % SIZE);
    int y = (int)(tile / SIZE) - (int)(player.pos / SIZE);
    int z, side;
    view(x * 128 - level.offset_x, y * 128 - level.offset_y, &z, &side);
    if (z <= 0 || side > z + 64 || side < -z - 64) return;
    int h = 12800 / z, mid = 160 + 200 * side / z;
    if (mid < -128 || mid >= 448) return;
    int scale = kind == 0 || kind == 6 || kind == 9 ? h / 10 + 1 : h / 4;
    if (scale > 32) scale = 32;
    if (scale < 1) scale = 1;
    // Retain the tiny silhouettes when a full sprite would lose its details.
    bool near = scale >= 2;
    unsigned frame = kind;
    if (near && tile == level.hunter && level.stage != RUN) {
        pose = motion();
        if (pose) frame = 9 + 2 * threat() + pose;
    }
    int size = near ? 16 : 8;
    if (near) scale /= 2;
    int left = mid - size / 2 * scale, top = 120 - size / 2 * scale;
    unsigned phase = kind == 4 ? clock() >> 12 : 0;
    for (int col = 0; col < size; ++col) {
        // Decode each column once, even when depth clipping splits it across strips.
        uint8_t column[16];
        for (int row = 0; row < size; row++) {
            if (near) {
                uint8_t pair = detailed[frame][row * 8 + col / 2];
                column[row] = sprite_ink[col & 1 ? pair & 15 : pair >> 4];
            } else
                column[row] = ink[(unsigned char)art[kind][row][col]];
        }
        for (int px = left + col * scale; px < left + (col + 1) * scale;) {
            int w = scale - (px - left) % scale;
            if (w > 4 - (px & 3)) w = 4 - (px & 3);
            if (px >= 0 && px < 320 && ((kind >= 2 && kind <= 5) || depth[px / 4] <= h)) {
                if (near && tile == level.hunter && level.stage != RUN) visible_threat = true;
                for (int row = 0; row < size; ++row) {
                    uint8_t c = column[row];
                    int shift = 0;
                    if (kind == 4 && player.coffee == REFILLED && row % 3 == 0 && c) {
                        c = ((phase + row) & 1) ? CYAN : RED;
                        shift = ((int)((phase + row) % 5) - 2) * scale / 2;
                    }
                    if (kind == 3 && c == WHITE) {
                        if (player.coffee == EMPTY || (player.coffee == FULL && level.stage != WON))
                            c = 0;
                        else if (near && row == 4 && col == 4)
                            c = cup_full() ? BROWN : GRAY;
                    }
                    if (c) box(px + shift, top + row * scale, w, scale, c);
                }
            }
            px += w;
        }
    }
    if (kind == 3 && near && cup_full()) {
        for (int i = 0; i < 3; i++)
            box(mid - (4 + i % 2) * scale, top + (1 + i) * scale, scale / 3 + 1, scale, CREAM);
    }
    if (kind == 5 && mid >= 20 && mid < 300) {
        int label = 120 - size / 4 * scale;
        box(mid - 18, label - 2, 36, 12, DARK);
        gfx_PrintStringXY(distorted() ? "ERR" : "9:00", mid - 12, label);
    }
}

// A lit skyline behind glass. The silhouette belongs to the reflection,
// never to the map or the pursuit system.
static void office_window(void) {
    int z, s;
    view((int)(WINDOW % SIZE) * 128 + 64 - world_x(), (int)(WINDOW / SIZE) * 128 + 64 - world_y(), &z,
         &s);
    if (z <= 0 || s > z + 96 || s < -z - 96) return;
    int mid = 160 + 200 * s / z, unit = 1600 / z;
    if (unit < 1) unit = 1;
    if (unit > 11) unit = 11;
    int x = mid - 12 * unit, y = 120 - 9 * unit;
    if (x >= 320 || x + 24 * unit < 0) return;
#define pane(a, b, w, h, c) box(x + (a) * unit, y + (b) * unit, (w) * unit, (h) * unit, c)
    pane(-1, -1, 26, 19, DARK);
    pane(0, 0, 24, 16, INDIGO);
    pane(0, 4, 24, 12, SLATE);
    pane(0, 7, 24, 9, TEAL);
    static const uint8_t skyline[] = {8, 5, 9, 11, 10, 6, 9, 7};
    for (int i = 0; i < 8; i++) {
        int roof = skyline[i];
        pane(i * 3, roof, 3, 16 - roof, DARK);
        for (int j = roof + 1; j < 16; j += 3)
            if ((i + j) % 3) pane(i * 3 + 1, j, 1, 1, (i + j) % 2 ? GOLD : GRAY);
    }
    if (at_window()) {
        pane(14, 3, 4, 5, INK);
        pane(15, 2, 3, 1, INK);
        pane(15, 8, 2, 2, INK);
        pane(13, 9, 6, 7, INK);
        pane(12, 10, 8, 2, INK);
        pane(12, 12, 1, 4, INK);
        pane(20, 11, 1, 5, INK);
        pane(14, 5, 1, 1, CREAM);
        pane(17, 5, 1, 1, CREAM);
    }
    pane(0, 2, 24, 1, DARK);
    pane(10, 0, 1, 16, DARK);
    pane(-2, 16, 28, 1, GRAY);
#undef pane
}

// Draw the empty space first. Wall columns occlude the perspective grid.
static void seams(int forward, int side, int offset) {
    // Project a family of parallel tile boundaries onto both planes.
    for (int d = -576 - offset; d <= 640; d += 128) {
        if (!side) {
            if (!d) continue;
            int h = 100 * forward / d;
            if (h < 28 || h >= 120) continue;
            gfx_HorizLine(0, 120 - h, 320);
            gfx_HorizLine(0, 120 + h, 320);
            continue;
        }
        int x = 160 + (56 * d - 200 * forward) / side;
        int end = 160 + (238 * d - 200 * forward) / side;
        if ((x < 0 && end < 0) || (x >= 320 && end >= 320)) continue;
        gfx_Line(x, 92, end, 1);
        gfx_Line(x, 148, end, 239);
    }
}

static void space(int fx, int fy) {
    static const uint8_t edge[] = {120, 67, 40, 28, 20, 12, 0};
    for (int i = 0; i < 6; ++i) {
        int h = edge[i] - edge[i + 1];
        box(0, 120 - edge[i], 320, h, HAZE + 2 * i);
        if (i >= 3) box(0, 120 + edge[i + 1], 320, h, HAZE + 2 * i + 1);
    }
    memcpy(&gfx_vbuffer[144][0], ground, sizeof ground);
    gfx_SetColor(WALL + 5);
    seams(fx, -fy, level.offset_x);
    seams(fy, fx, level.offset_y);
}

// Project fixtures at tile centers near the sight line. Use the same
// depth checks as the walls so a turn carries each lamp across the screen.
static void fixtures(unsigned loss) {
    int fx, fy;
    direction(&fx, &fy);
    int last_x = 0, last_y = 0;
    for (int i = 4; i > 0; --i) {
        int x = ((level.offset_x + i * fx + 64) & ~127) - level.offset_x;
        int y = ((level.offset_y + i * fy + 64) & ~127) - level.offset_y;
        if (x == last_x && y == last_y) continue;
        last_x = x;
        last_y = y;
        int z, s;
        view(x, y, &z, &s);
        if (z < 120) continue;
        int mid = 160 + 200 * s / z, h = 12800 / z, w = h * 2 / 5, top = 120 - h;
        if (mid - w < 0 || mid + w >= 320 || depth[(mid - w) / 4] >= h || depth[(mid + w) / 4] >= h ||
            depth[mid / 4] >= h)
            continue;
        box(mid - w - 3, top - h / 10 - 2, 2 * w + 6, h / 5 + 4, WALL + 5);
        box(mid - w - 1, top - h / 10 - 1, 2 * w + 2, h / 5 + 2, WALL + 2);
        if (i + loss <= 4) {
            box(mid - w, top - h / 10, 2 * w, h / 5, LAMP);
            box(mid - 1, top - h / 10, 2, h / 5, SKY);
            if (i == 1) {
                for (int col = mid - w + 4; col < mid + w; col += 8)
                    box(col, top - h / 10, 1, h / 5, SKY);
            }
        } else if (level.hunter)
            box(mid + w - 3, top, 2, 2, PILOT);
        if (i != 2 || !level.hunter) continue;
        // Exposed leads hang from the second fixture.
        unsigned tile = AT((world_x() + x) >> 7, (world_y() + y) >> 7);
        for (int j = 0; j < 3; ++j) {
            int col = mid - w + j * 6;
            int len = 17 + ((tile * 13 + j * 23) % 45);
            gfx_SetColor(WIRE);
            gfx_Line(col, top, col - 3, top + len / 2);
            gfx_Line(col - 3, top + len / 2, col + 2, top + len);
            box(col, top + len - 1, 4, 5, PILOT);
        }
    }
}

static void details(unsigned loss) {
    for (int i = 0; i < 80;) {
        int h = depth[i], x = i * 4;
        int start = i++;
        while (i < 80 && depth[i] == h)
            ++i;
        if (h >= 16) continue;
        int w = (i - start) * 4;
        int trim = 1 + h / 10;
        box(x, 120 + h - trim, w, trim, WALL + 6);
        box(x, 120 - h, w, 1 + h / 22, WALL + 5);
    }
    fixtures(loss);
}

static void terminal(void) {
    static const char *const titles[] = {"Level records", "Entity records", "Evaluate Trace",
                                         "Disconnect"};
    gfx_SetPalette(colors, sizeof colors, 0);
    gfx_FillScreen(0);
    box(0, 0, 320, 34, DARK);
    gfx_SetTextFGColor(GOLD);
    center(archive.page == READING ? "TRACE   /   RECOVERED" : "TERMINAL", 13);
    gfx_SetTextFGColor(CYAN);
    if (archive.page == READING) {
        center("A note in your handwriting.", 65);
        gfx_SetTextFGColor(WHITE);
        center(entry_name(), 108);
        center(level.stage < FIRST || level.stage > LAST || archive.trace
                   ? "ENTER  Continue"
                   : "ENTER  Library     DOWN  Keep walking",
               200);
    } else {
        center(titles[archive.topic], 49);
        gfx_SetTextFGColor(WHITE);
        center(entry_name(), 83);
        if (archive.page == RESPONSE) {
            gfx_SetTextFGColor(CYAN);
            center(entry_text(), 117);
            if (archive.broken) {
                gfx_SetTextFGColor(RED);
                center("Sanity fractured. One shard lost.", 153);
            }
            center("ENTER  Continue", 211);
        } else {
            bool verify = archive.topic == VERIFY;
            unsigned fee = archive.topic == LEAVE ? 0 : verify ? VERIFY_COST : LOOKUP_COST;
            if (verify && archive.verified[archive.log[archive.index]]) center(entry_text(), 100);
            if (fee) {
                gfx_SetTextXY(104, 124);
                gfx_PrintString("Cost ");
                gfx_PrintUInt(fee, 2);
                gfx_PrintString(" steps");
            }
            gfx_SetTextFGColor(GOLD);
            if (player.steps + fee >= level.budget)
                center("This query will fracture your sanity.", 151);
            else if (verify)
                center("1 in 4 chance of losing a shard.", 151);
            gfx_SetTextFGColor(CYAN);
            center("UP/DOWN  Category    LEFT/RIGHT  Entry", 194);
            center("ENTER  Confirm", 215);
        }
    }
    gfx_SetTextFGColor(WHITE);
}

static void caption(void) {
    const char *text = notice();
    if (!*text) return;
    int width = gfx_GetStringWidth(text);
    box((320 - width) / 2 - 6, 212, width + 12, 18, INK);
    static const uint16_t tones[] = {0, 0x2108, 0x4210, 0x6318, 0x7fff};
    colors[CAPTION] = tones[caption_light()];
    gfx_SetPalette(&colors[CAPTION], sizeof colors[CAPTION], CAPTION);
    gfx_SetTextFGColor(CAPTION);
    center(text, 217);
    gfx_SetTextFGColor(WHITE);
}

static void landing(void) {
    gfx_SetPalette(colors, sizeof colors, 0);
    gfx_FillScreen(0);
    gfx_SetTextFGColor(WHITE);
    if (level.stage == END) {
        center("The lights go out.", 80);
        gfx_SetTextFGColor(GOLD);
        center("You hear a door unlock.", 113);
        center("ENTER   Take the stairs", 177);
        return;
    }
    if (stairs.panel == DECODE) {
        char cipher[32], plain[32];
        cryptogram(cipher, plain);
        gfx_SetTextFGColor(GOLD);
        center("STAIRWELL   /   CIPHER PLATE", 12);
        gfx_SetTextFGColor(WHITE);
        center(cipher, 36);
        box(0, 57, 320, 49, DARK);
        for (int i = 0; i < 4; ++i) {
            int x = 110 + 26 * i;
            gfx_SetTextXY(x + 7, 74);
            gfx_PrintChar(stairs.guess[i]);
            if (i == stairs.cursor) box(x, 91, 22, 2, GOLD);
        }
        gfx_SetTextFGColor(CYAN);
        center(plain, 118);
        gfx_SetTextFGColor(WHITE);
        if (!stairs.note)
            center("First word: EXIT. The key repeats.", 149);
        else {
            unsigned id = archive.log[stairs.note - 1];
            center(trace_text(id), 149);
            if (archive.verified[id]) center(truthful(id) ? "TRUE" : "FALSE", 162);
        }
        gfx_SetTextFGColor(GOLD);
        center("LEFT/RIGHT   Slot     UP/DOWN   Letter", 193);
        center("ENTER   Next note      2nd   Return", 216);
        return;
    }
    if (stairs.panel == CONFIRM) {
        gfx_SetTextFGColor(RED);
        center("THERE IS NO WAY BACK", 56);
        gfx_SetTextFGColor(WHITE);
        center("Leave the stairwell on this floor?", 95);
        gfx_SetTextXY(150, 120);
        gfx_PrintUInt(stairs.floor, 3);
        center("ENTER   Exit       DOWN   Cancel", 187);
        return;
    }
    // A landing between two opposing flights. The same room repeats forever.
    box(0, 0, 320, 172, DARK);
    box(0, 131, 320, 41, GRAY);
    box(12, 39, 89, 112, 0);
    box(219, 12, 89, 139, 0);
    for (int i = 0; i < 10; ++i) {
        box(14 + i * 3, 149 - i * 6, 85 - i * 6, 2, GRAY);
        box(221 + i * 3, 146 - i * 12, 85 - i * 6, 4, GRAY);
    }
    box(125, 30, 70, 123, 0);
    box(130, 35, 60, 113, BROWN);
    box(135, 40, 50, 103, DARK);
    box(175, 92, 6, 4, GOLD);
    box(136, 7, 48, 14, 0);
    gfx_SetTextFGColor(GOLD);
    gfx_SetTextXY(148, 10);
    gfx_PrintUInt(stairs.floor, 3);
    gfx_PrintStringXY("EXIT", 145, 56);
    gfx_SetTextFGColor(WHITE);
    gfx_PrintStringXY("DOWN", 37, 65);
    gfx_PrintStringXY("UP", 256, 18);
    caption();
}

void render(void) {
    gfx_Wait();
    visible_threat = false;
    if (level.stage == END || level.stage == STAIRS) {
        landing();
        gfx_SwapDraw();
        return;
    }
    if (archive.page != CLOSED) {
        terminal();
        gfx_SwapDraw();
        return;
    }
    unsigned loss = light_loss();
    palette(loss);
    int fx, fy;
    direction(&fx, &fy);
    space(fx, fy);
    uint8_t *screen = &gfx_vbuffer[0][0];
    // Advance across the camera plane with two additions per strip.
    bool warp = distorted();
    unsigned phase = warp ? ripple() : 0;
    int rx = fx * 4096 + fy * 3236, ry = fy * 4096 - fx * 3236;
    for (int i = 0; i < 80; ++i, rx -= fy * 82, ry += fx * 82) {
        int dx = (rx + 2048) >> 12, dy = (ry + 2048) >> 12;
        uint8_t face;
        unsigned raw = cast_ray(dx, dy, &face);
        unsigned h = raw > 120 ? 120 : raw;
        depth[i] = raw;
        unsigned shade = (face >> 7) + (h < 50) + (h < 28) + (h < 19) + (h < 13) + (h < 9);
        uint8_t *p = screen + 4 * i + 320u * (120 - h);
        if (h >= 16) {
            unsigned u = face & 31;
            // Adjacent wallpaper strips drift in opposite directions.
            if (warp) u = (u + ((i & 8) ? phase : 32 - phase)) & 31;
            // Keep chase chevrons pointing down both sides of the corridor.
            if (level.stage == RUN && !(face & 128) && player.pos / SIZE == 16) u = 31 - u;
            unsigned index = raw <= 200 ? raw : 200 + (raw - 200 + 8) / 16;
            textured(p, surface[u], spans[index > 255 ? 255 : index], WALL_INK + 8 * shade);
        } else
            strip(p, 2 * h, (WALL + shade) * 0x010101u);
    }
    details(loss);
    if (level.stage == INTRO || level.stage == WON) {
        unsigned row = player.pos / SIZE;
        if (row >= 8) office_window();
        if (row >= 8 || visible(DESK - SIZE)) project(DESK, 3);
        unsigned machine = warp ? MOVED_BREWER : BREWER;
        if (row <= 8 || visible(machine + SIZE)) project(machine, 2);
        if (row <= 8) {
            project(warp ? BREWER : CLOCK, 5);
            if (player.coffee == REFILLED) project(DOOR, 4);
        }
    } else {
        for (unsigned i = 0; i < player.lost; ++i)
            project(level.shards[i], 0);
        if (archive.trace) project(archive.trace, 6);
        if (level.hunter) {
            static const unsigned sprite[] = {1, 7, 8, 9};
            project(level.hunter, sprite[threat()]);
        }
    }
    caption();
    gfx_SwapDraw();
}

// The office clock is the last familiar object left after the room disappears.
static void blackout(void) {
    for (int remaining = 3; remaining >= 0; --remaining) {
        gfx_FillScreen(0);
        for (int i = 0; i < remaining; ++i) {
            int w = 32 >> i;
            box(160 - w, 104 - 3 * w, 2 * w, w / 3, LAMP);
            box(159, 104 - 3 * w, 2, w / 3, DARK);
        }
        box(142, 103, 36, 12, DARK);
        center("ERR", 105);
        if (remaining) center("Access log: badge returned.", 218);
        gfx_SwapDraw();
        gfx_Wait();
        delay(remaining ? 520 : 1300);
    }
    gfx_FillScreen(0);
    gfx_SwapDraw();
    gfx_Wait();
    delay(900);
}

void ending(void) {
    gfx_Wait();
    if (level.stage == WON) {
        render();
        gfx_Wait();
        return;
    }
    blackout();
    gfx_FillScreen(0);
    gfx_SetPalette(colors, sizeof colors, 0);
    for (unsigned i = 0; i < sizeof poem / sizeof *poem; ++i)
        center(poem[i], 36 + 24 * i - (i > 2 ? 12 : 0));
    gfx_SwapDraw();
    gfx_Wait();
    if (level.stage == VOID) {
        delay(8000);
        for (int i = 31; i >= 0; --i) {
            colors[WHITE] = i * 1057;
            gfx_SetPalette(colors, sizeof colors, 0);
            delay(45);
        }
        gfx_FillScreen(0);
        colors[WHITE] = 0x7fff;
        gfx_SetPalette(colors, sizeof colors, 0);
        center("Game over", 110);
        gfx_SwapDraw();
        gfx_Wait();
    }
}

void menu_draw(enum MenuPage page, unsigned choice, bool saved) {
    static const char *const options[] = {"Continue", "New game", "Controls", "Credits", "Quit"};
    gfx_Wait();
    gfx_SetPalette(colors, sizeof colors, 0);
    gfx_FillScreen(0);
    gfx_SetTextFGColor(WHITE);
    if (page == TITLE) {
        // Nested door frames and a single light beyond the lettering.
        for (int i = 0; i < 6; i++) {
            int x = 43 + i * 18, y = 6 + i * 6;
            gfx_SetColor(i == 0 ? BROWN : DARK);
            gfx_Rectangle(x, y, 320 - 2 * x, 111 - 2 * y);
        }
        box(146, 17, 28, 2, GOLD);
        box(0, 32, 320, 43, 0);
        gfx_SetTextScale(4, 4);
        for (int i = 0; i < 6; i++) {
            gfx_SetTextXY(54 + i * 37, 38);
            gfx_PrintChar("SHARDS"[i]);
        }
        gfx_SetTextScale(1, 1);
        box(64, 53, 192, 1, 0);
        for (unsigned i = 0; i < 5; i++) {
            int y = 111 + 19 * i;
            if (i == choice) {
                box(95, y - 5, 130, 17, DARK);
                box(95, y - 5, 2, 17, GOLD);
            }
            gfx_SetTextFGColor(i == choice ? GOLD : (!i && !saved) ? GRAY : WHITE);
            center(options[i], y);
        }
        gfx_SetTextFGColor(GRAY);
        center("TI-84 Plus CE    /    0.9.0 beta", 222);
    } else if (page == RESTART || page == WRITE_ERROR) {
        center(page == RESTART ? "Replace this run with a new game?"
                               : "Save failed. Game still in memory.",
               95);
        center(page == RESTART ? "ENTER  New game     CLEAR  Cancel" : "ENTER  Retry     CLEAR  Resume",
               136);
    } else {
        gfx_SetTextFGColor(GOLD);
        center(page == CONTROLS ? "CONTROLS" : "CREDITS", 36);
        gfx_SetTextFGColor(WHITE);
        if (page == CONTROLS) {
            center("UP / DOWN     Walk forward or back", 76);
            center("LEFT / RIGHT     Hold to turn", 98);
            center("ENTER     Use what you face", 120);
            center("CLEAR     Save and quit", 142);
            center("Watch for brief messages.", 173);
        } else {
            center("Anthony Cagliano   /   CagsCalcLabs", 77);
            center("Design, story and development", 94);
            center("Original BSP work: Adam Beckingham", 128);
            center("Built with CEdev", 153);
            center("Development assistance: OpenAI Codex", 174);
        }
        gfx_SetTextFGColor(GRAY);
        center("ENTER   Return", 210);
    }
    gfx_SetTextFGColor(WHITE);
    gfx_SwapDraw();
}
