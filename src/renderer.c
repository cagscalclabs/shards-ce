#include <graphx.h>
#include <sys/timers.h>
#include <time.h>
#include <string.h>
#include "renderer.h"
#include "camera.h"
#include "events.h"
#include "library.h"
#include "firewall.h"
#include "tasks.h"
#include "entities.h"
#include "sprites.h"

enum { SKY = 1, FLOOR, WALL, WHITE = 10, CYAN, RED, GOLD, BROWN, GRAY, DARK };
struct Theme {
    uint8_t r, g, b;
};
static const struct Theme themes[] = {
    {167, 181, 182},       {222, 198, 97},  {104, 160, 86},        {104, 137, 145},
    {104, 203, 215},       {191, 120, 75},  {205, 218, 179},       {160, 205, 240},
    {128, 119, 168},       {163, 146, 132}, {73, 110, 154},        {199, 78, 58},
    {68, 158, 169},        {171, 115, 69},  {183, 95, 193},        {58, 120, 129},
    {205, 160, 107},       {169, 175, 198}, [RUN] = {240, 38, 34}, [LIBRARY] = {187, 124, 78},
    [END] = {89, 138, 145}, [FIREWALL] = {120, 128, 168},
    [FOREST_LOOK] = {84, 112, 92}};
enum { LAMP = DARK + 1, HAZE };
enum { INK = PALETTE_SIZE, SLATE, GREEN, TEAL, ROSE, RUST, INDIGO, CREAM, CAPTION, EMBER, LAST_EMBER = EMBER + 3 };
static uint16_t colors[LAST_EMBER + 1] = {[WHITE] = 0x7fff, 0x37ff, 0x7d08,         0x7f40, 0x4165,
                                       0x5294,           0x1086, [INK] = 0x0421, 0x294c, 0x238a,
                                       0x01d2,           0x7854, 0x6109,         0x1950, 0x7ef1,
                                       // Embers for being caught: dark red to orange.
                                       [EMBER] = 0x2c20, 0x5041, 0x70e2, 0x7de2};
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

static void ramps(const struct Theme *t, enum Material m, unsigned loss, bool water);

static unsigned previous = 255, dim = 255;
static bool materials(unsigned id, unsigned loss) {
    if (previous == id && dim == loss) return false;
    enum Material m = material_for(id);
    if (previous != id) build_surface(m);
    previous = id;
    dim = loss;
    ramps(&themes[id], m, loss, id == FIRST + 13);
    return true;
}

// Forget the surfaces built for the last game; the Void replaces them.
void renderer_reset(void) { previous = dim = 255; }

// Wall and ground colour ramps for one theme and surface.
static void ramps(const struct Theme *t, enum Material m, unsigned loss, bool water) {
    static const uint8_t tones[] = {13, 23, 36, 53, 64, 71, 85};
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
        if (m == BOOKS) {
            static const struct Theme covers[] = {{68, 112, 93}, {134, 46, 34}, {230, 181, 98}};
            for (int j = 0; j < 3; j++)
                colors[WALL_INK + 8 * shade + 2 + 2 * j] = tint(&covers[j], k);
        }
    }
    static const uint8_t carpet[] = {32, 28, 36, 31, 32, 34, 32, 41};
    static const uint8_t hard[] = {31, 30, 32, 14, 38, 33, 35, 34};
    static const uint8_t wet[] = {30, 27, 31, 23, 35, 43, 57, 48};
    const uint8_t *floor = m == TILE || water                      ? wet
                           : m == PAPER || m == OFFICE || m == IVY ? carpet
                                                                   : hard;
    for (int band = 0; band < 5; band++)
        for (int i = 0; i < 8; i++)
            colors[GROUND_INK + 8 * band + i] = tint(t, floor[i] * (12 - 2 * band) * (6 - loss) / 72);
}

static void base_colors(const struct Theme *t, unsigned loss) {
    for (unsigned i = 1; i < 10; ++i) {
        unsigned k = i == SKY ? 12 : i == FLOOR ? 6 : 16 - 2 * (i - WALL);
        int brightness = (int)k - (int)loss * (i >= WALL + 3 ? 3 : 2);
        k = brightness > 0 ? brightness : 0;
        colors[i] = gfx_RGBTo1555(t->r * k / 16, t->g * k / 16, t->b * k / 16);
    }
    colors[LAMP] = loss >= 3 ? 0x51e5 : loss ? 0x57bc : 0x7ffa;
    // Night over the wood: the sky is barely there.
    unsigned night = forest() ? 3 : 1;
    for (unsigned i = 0; i < 6; ++i) {
        unsigned k = (6 - i) * (6 - loss) / night;
        colors[HAZE + 2 * i] = gfx_RGBTo1555(t->r * k / 48, t->g * k / 48, t->b * k / 48);
        colors[HAZE + 2 * i + 1] = gfx_RGBTo1555(t->r * k / 96, t->g * k / 96, t->b * k / 96);
    }
}

// ------------------------------------------------------------ the Void
// Three surfaces from three different floors. Each wall face flips between
// them on its own schedule and the odd strip tears into another, while the
// colours drift from floor to floor. The whole palette is scaled by the
// light that is left; captions and the poem keep their own brightness.
static uint8_t void_surface[2][TEXELS][TEXELS];
static void blackout(void);

static uint8_t mix8(unsigned a, unsigned b) {
    uint8_t h = (uint8_t)(a * 151u + b * 73u + 17u);
    h ^= h >> 3;
    h *= 29;
    return h ^ (h >> 4);
}

static uint16_t dim1555(uint16_t c, unsigned light) {
    unsigned r = (c >> 10) & 31, g = (c >> 5) & 31, b = c & 31;
    return (uint16_t)((r * light >> 5) << 10 | (g * light >> 5) << 5 | (b * light >> 5));
}

static void void_palette(void) {
    static unsigned theme_id;
    static uint16_t shown[CAPTION + 1];
    unsigned id = FIRST + mix8(void_time() / 1700, 5) % 16;
    if (id != theme_id) {
        theme_id = id;
        ramps(&themes[id], material_for(id), 0, false);
        base_colors(&themes[id], 0);
        colors[LAMP] = 0;
    }
    unsigned light = void_brightness();
    for (unsigned i = 0; i <= CAPTION; i++)
        shown[i] = dim1555(colors[i], light);
    shown[WHITE] = colors[WHITE];
    shown[INK] = colors[INK];
    shown[CREAM] = dim1555(0x7fff, void_poem());
    gfx_SetPalette(shown, sizeof shown, 0);
}

void void_entry(void) {
    // Pick three floors' surfaces. The live one doubles as the first.
    for (int k = 2; k >= 0; k--) {
        build_surface(material_for(FIRST + mix8(player.seed, k) % 16));
        if (k) memcpy(void_surface[k - 1], surface, sizeof surface);
    }
    blackout();
}

static void palette(unsigned loss) {
    if (level.stage == VOID) {
        void_palette();
        return;
    }
    unsigned id = distorted() ? ZERO : level.stage;
    if (id == WON) id = INTRO;
    if (forest()) id = FOREST_LOOK;
    if (!materials(id, loss)) return;
    base_colors(&themes[id], loss);
    gfx_SetPalette(colors, sizeof colors, 0);
}

// Clipped fill straight into the draw buffer. Most fills here are a few
// pixels, where the GraphX call and colour setup cost more than the pixels.
static void box(int x, int y, int w, int h, uint8_t color) {
    if (x < 0) {
        w += x;
        x = 0;
    }
    if (y < 0) {
        h += y;
        y = 0;
    }
    if (x + w > 320) w = 320 - x;
    if (y + h > 240) h = 240 - y;
    if (w <= 0 || h <= 0) return;
    if (w > 16 || h > 16) {
        // GraphX's block fill wins on large areas such as the haze bands.
        gfx_SetColor(color);
        gfx_FillRectangle_NoClip(x, y, w, h);
        return;
    }
    for (uint8_t *p = &gfx_vbuffer[y][x]; h--; p += 320)
        memset(p, color, w);
}

static void center(const char *text, int y) {
    gfx_PrintStringXY(text, (320 - (int)gfx_GetStringWidth(text)) / 2, y);
}

// Longer clues break once, at the space that makes the two lines most
// even while both fit. Prints from y down, centred in [x, x + width) if
// asked, and returns the number of lines used.
enum { LINE = 11 };
static unsigned break_at(const char *text, int width) {
    static char head[80];
    unsigned n = strlen(text), cut = 0;
    int whole = gfx_GetStringWidth(text), best = whole;
    if (whole <= width || n >= sizeof head) return 0;
    for (unsigned i = 1; i < n; i++) {
        if (text[i] != ' ') continue;
        memcpy(head, text, i);
        head[i] = 0;
        int left = gfx_GetStringWidth(head), right = gfx_GetStringWidth(text + i + 1);
        if (left > width) break;
        int gap = left > right ? left - right : right - left;
        if (right <= width && gap < best) {
            best = gap;
            cut = i;
        }
    }
    return cut;
}
static unsigned wrapped(const char *text, int x, int y, int width, bool centred) {
    unsigned cut = break_at(text, width);
    char head[80];
    const char *lines[2] = {text, text + cut + 1};
    if (cut) {
        memcpy(head, text, cut);
        head[cut] = 0;
        lines[0] = head;
    }
    for (unsigned i = 0; i <= (cut != 0); i++) {
        int w = gfx_GetStringWidth(lines[i]);
        gfx_PrintStringXY(lines[i], centred ? x + (width - w) / 2 : x, y + LINE * (int)i);
    }
    return 1 + (cut != 0);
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
    {"......w.", "....wct.", "...wct..", "..cctr..", ".ttrt...", "..rn....", ".ct.....", ".c......"},
    {"........", "..ssss..", "..swws..", "..smms..", "..smms..", "..ssrs..", "........", "........"},
    {"..bbbb..", ".bnccnb.", ".bcnnb..", ".bnccnb.", ".bnncnb.", ".bbbbbb.", "...bb...", "..bbbb.."},
    {"........", "...ss...", "...rr...", "...ss...", "...ss...", "...ss...", "...ss...", "..ssss.."},
    {"........", "...ss...", "...gg...", "...ss...", "...ss...", "...ss...", "...ss...", "..ssss.."},
    {"........", "...ss...", "...vv...", "...ss...", "...ss...", "...ss...", "...ss...", "..ssss.."},
    {"........", "........", ".kkkkkk.", ".k.rr.k.", "..kkkk..", "...ss...", "...ss...", "..bbbb.."},
    {"..kkkk..", "..kmmk..", "..kssk..", "..kmmk..", "..kssk..", "..kmmk..", "..kssk..", "..kkkk.."},
    {"..kkkk..", "..knnk..", "...mm...", ".kkkkkk.", "...mm...", "...mm...", ".kkkkkk.", ".k....k."},
    {"........", "..www...", "..wkww..", "..wwww..", "..wkkw..", "..wwww..", "........", "........"},
    {"dwwwwwwd", "dddddddd", "...kk...", "..skks..", ".s.kk.s.", "s..kk..s", "k..kk..k", "..k..k.."},
    {"........", "..kttk..", ".ktwwtk.", ".kwccwk.", ".kwccwk.", ".ktwwtk.", "..kttk..", "........"},
    {"...kk...", "..kgwk..", "..kggk..", ".kgggfk.", ".kbggbk.", "..kbbk..", "...kk...", "........"},
    {"........", "...w..w.", "..wc.ct.", ".ctrrrnt", "ctrkwkrn", ".nrrrrn.", "k.k..k.k", "k..kk..k"},
    {".gggg...", ".gwwwg..", ".gwddwg.", ".gwrrwg.", ".gwrkwg.", ".gwwwwg.", ".gggggg.", "........"},
    {"........", "..kttk..", ".ktwwtk.", ".kwrrwk.", ".kwrkwk.", ".ktwwtk.", "..kttk..", "........"},
    {"...kk...", "..kgwk..", "..kgrk..", ".kgrkfk.", ".kbrrbk.", "..kbbk..", "...kk...", "........"}};
_Static_assert(sizeof art / sizeof *art == SPRITE_KINDS, "one silhouette per sprite kind");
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
FRAME(keypad);
FRAME(mirror);
FRAME(switch_red);
FRAME(switch_gold);
FRAME(switch_green);
FRAME(phone);
FRAME(cabinet);
FRAME(chair);
FRAME(page);
FRAME(lamplighter);
FRAME(decoder);
FRAME(seeker);
FRAME(maw);
FRAME(trace_mimic);
FRAME(decoder_mimic);
FRAME(seeker_mimic);
FRAME(maw1);
FRAME(maw2);
#undef FRAME
static const uint8_t *const detailed[] = {
    shard_data,     shadow_data,    brewer_data,    desk_data,      door_data,    clock_data,
    trace_data,     observer_data,  listener_data,  mimic_data,     shadow1_data, shadow2_data,
    observer1_data, observer2_data, listener1_data, listener2_data, mimic1_data,  mimic2_data,
    keypad_data,    mirror_data,    switch_red_data, switch_gold_data, switch_green_data, phone_data, cabinet_data, chair_data,
    page_data, lamplighter_data, decoder_data, seeker_data, maw_data, trace_mimic_data, decoder_mimic_data,
    seeker_mimic_data, maw1_data, maw2_data};
// The Mimic's true form has its own two strides, after everything else.
enum { MAW_POSE = SPRITE_KINDS + 8 - 1 };
// Kinds past the enemies sit after the eight alternate enemy poses.
_Static_assert(sizeof detailed / sizeof *detailed == SPRITE_KINDS + 10, "one frame per sprite kind");
static const uint8_t sprite_ink[16] = {0,   WHITE, CYAN,  RED,  GOLD, BROWN, GRAY,   DARK,
                                       INK, SLATE, GREEN, TEAL, ROSE, RUST,  INDIGO, CREAM};
static const uint8_t ink[128] = {['c'] = CYAN,  ['w'] = WHITE,  ['d'] = DARK,  ['m'] = GRAY,
                                 ['r'] = RED,   ['g'] = GOLD,   ['b'] = BROWN, ['k'] = INK,
                                 ['s'] = SLATE, ['v'] = GREEN,  ['t'] = TEAL,  ['i'] = ROSE,
                                 ['p'] = RUST,  ['n'] = INDIGO, ['f'] = CREAM};

// Torn and flashing rows (a ringing phone, a glitching door, the Void's
// walls) step only every FLASH_HOLD ms. clock() ticks 32768 times a second.
static unsigned glitch_phase(void) { return clock() / (CLOCKS_PER_SEC * FLASH_HOLD / 1000); }

static bool visible_threat;
static unsigned pose;

// Sleep between changes and never wake a static view for a hidden entity.
static unsigned motion(void) {
    static const uint8_t slow[] = {0, 0, 0, 0, 0, 1, 2, 1};
    static const uint8_t gait[] = {0, 1, 0, 2};
    unsigned t = clock() >> 12;
    // A disguised Mimic only blinks; unmasked, it crawls.
    return threat() == OBSERVER || (threat() == MIMIC && !level.revealed) ? slow[t & 7] : gait[(t >> 1) & 3];
}

bool animate_threat(void) { return visible_threat && pose != motion(); }
bool threat_gliding(void) { return visible_threat && gliding(); }

struct Decoded {
    unsigned key;  // Which picture this is; 0 when empty.
    uint8_t img[16][16];
    uint8_t first[17];  // Index of each row's first run, 255 if too many runs.
    uint8_t run[128][3];  // First column, end column, colour.
};

// Expand a sprite to one byte per pixel, row-major.
static void decode(struct Decoded *d, const uint8_t *packed, const char *const *small, uint8_t size) {
    static uint8_t hi[256], lo[256];
    if (!hi[0x10]) {
        // Look the nibbles up: shifting a byte calls a slow helper on eZ80.
        for (unsigned i = 0; i < 256; i++) {
            hi[i] = sprite_ink[i / 16];
            lo[i] = sprite_ink[i % 16];
        }
    }
    uint8_t *dst = d->img[0];
    for (uint8_t row = 0; row < size; row++, dst += 16 - size) {
        if (packed) {
            for (uint8_t i = 0; i < 8; i++) {
                uint8_t pair = *packed++;
                *dst++ = hi[pair];
                *dst++ = lo[pair];
            }
        } else {
            const char *src = small[row];
            for (uint8_t i = 0; i < 8; i++)
                *dst++ = ink[(unsigned char)src[i]];
        }
    }
    d->key = 0;
}

static void find_runs(struct Decoded *d, uint8_t size) {
    uint8_t n = 0;
    for (uint8_t row = 0; row < size; row++) {
        d->first[row] = n;
        const uint8_t *src = d->img[row];
        for (uint8_t col = 0; col < size;) {
            uint8_t c = src[col], end = col + 1;
            if (!c) {
                col = end;
                continue;
            }
            while (end < size && src[end] == c)
                ++end;
            if (n == 128) {
                d->first[0] = 255;
                return;
            }
            d->run[n][0] = col;
            d->run[n][1] = end;
            d->run[n++][2] = c;
            col = end;
        }
    }
    d->first[size] = n;
}

// Draw an object standing on a tile, shifted by (gx, gy) world units.
static void project_at(unsigned tile, unsigned kind, int gx, int gy) {
    int x = (int)(tile % SIZE) - (int)(player.pos % SIZE);
    int y = (int)(tile / SIZE) - (int)(player.pos / SIZE);
    int z, side;
    view(x * 128 - level.offset_x + gx, y * 128 - level.offset_y + gy, &z, &side);
    if (z <= 0 || side > z + 64 || side < -z - 64) return;
    int h = 12800 / z, mid = 160 + 200 * side / z;
    if (mid < -128 || mid >= 448) return;
    bool small = kind == S_SHARD || kind == S_TRACE || kind == S_MIMIC || kind == S_KEYPAD || kind == S_PAGE || kind == S_DECODER || kind == S_SEEKER ||
                 (kind >= S_FAKE_TRACE && kind <= S_FAKE_SEEKER) ||
                 (kind >= S_SWITCH_RED && kind <= S_PHONE);
    // Furniture stands on the floor at half the wall's height.
    bool prop = kind == S_DESK || kind == S_CABINET || kind == S_CHAIR;
    // Screen pixels per art pixel, in 256ths, so an approaching object grows
    // smoothly rather than in whole-pixel jumps. Measured on the 8-pixel
    // silhouette; the detailed 16-pixel art uses half of it.
    int px = small ? (h / 10 + 1) * 256 : prop ? h * 32 : h * 64;
    if (px > 32 * 256) px = 32 * 256;
    if (px < 256) px = 256;
    // Retain the tiny silhouettes when a full sprite would lose its details.
    bool near = px >= 512;
    unsigned frame = kind >= S_KEYPAD ? kind + 8 : kind;
    if (near && tile == level.hunter && level.stage != RUN && kind != S_LAMPLIGHTER) {
        pose = motion();
        // Disguises other than the shard hold still; only the glint gives them away.
        if (pose && kind == S_MAW)
            frame = MAW_POSE + pose;
        else if (pose && kind < S_KEYPAD)
            frame = 9 + 2 * threat() + pose;
    }
    int size = near ? 16 : 8;
    if (near) px /= 2;
    // One screen pixel per art pixel: the plain copy below.
    if (px < 384) px = 256;
    int span = size * px >> 8, scale = px >> 8;
    int left = mid - span / 2, top = prop ? 120 + h - span : 120 - span / 2;
    // Decide the per-object effects once. Testing them per pixel row let the
    // compiler hoist two software divisions into the innermost loop.
    bool glitch = kind == S_PHONE && ringing();
    unsigned phase = glitch ? glitch_phase() : 0;
    bool hunter = near && tile == level.hunter && level.stage != RUN;
    // Decoding costs about 100k cycles a sprite on the eZ80, so keep the
    // last few decoded sprites, with each row's runs of equal colour, and
    // redo the work only when the picture itself changes.
    // The Lamplighter's tube goes out whenever the wood's light stutters.
    bool unlit = kind == S_LAMPLIGHTER && stuttering();
    unsigned key = 1 + frame + 64 * near + 128 * kind + 8192u * unlit;
    static struct Decoded cache[3], scratch;
    static uint8_t victim;
    struct Decoded *d = &scratch;
    if (!glitch) {
        for (uint8_t i = 0; i < 3; i++)
            if (cache[i].key == key) d = &cache[i];
        if (d == &scratch) {
            d = &cache[victim];
            victim = victim == 2 ? 0 : victim + 1;
            decode(d, near ? detailed[frame] : NULL, art[kind], size);
            if (unlit)
                for (uint8_t r = 0; r < 4; r++)
                    for (uint8_t c = 0; c < size; c++)
                        d->img[r][c] = d->img[r][c] == WHITE ? GRAY : d->img[r][c] == GRAY ? DARK : d->img[r][c];
            d->key = key;
            find_runs(d, size);
        }
    } else {
        decode(d, near ? detailed[frame] : NULL, art[kind], size);
    }
    uint8_t (*img)[16] = d->img;
    static int8_t nudge[16];
    memset(nudge, 0, sizeof nudge);
    if (glitch) {
        for (uint8_t row = 0; row < size; row += 3) {
            unsigned p = phase + row;
            for (uint8_t col = 0; col < size; col++)
                if (img[row][col]) img[row][col] = (p & 1) ? CYAN : RED;
            nudge[row] = ((int)(p % 5) - 2) * scale / 2;
        }
    }
    uint8_t *buf = &gfx_vbuffer[0][0];
    uint8_t cols = size;  // Columns left for the general path.
    if (px == 256 && !glitch) {
        // Distant objects: one screen pixel per sprite pixel, always on screen
        // vertically. Resolve visibility per column, then copy bytes.
        uint8_t vis[16];
        bool any = false;
        int x = left;
        for (uint8_t col = 0; col < size; col++, x++) {
            vis[col] = x >= 0 && x < 320 && depth[x >> 2] <= h;
            any |= vis[col];
        }
        if (any && hunter) visible_threat = true;
        uint8_t *line = buf + top * 320 + left;
        for (uint8_t row = 0; any && row < size; row++, line += 320) {
            const uint8_t *src = img[row];
            for (uint8_t col = 0; col < size; col++) {
                uint8_t c = src[col];
                if (c && vis[col]) line[col] = c;
            }
        }
        cols = 0;
    }
    // Scaled objects. Find the visible slice of each sprite column once:
    // objects show only where they are nearer than the wall.
    static int16_t seg_a[96], seg_b[96];
    static uint8_t seg_col[96];
    static int16_t xs[17];
    uint8_t segs = 0;
    // Every column fully shown and runs known: take the fast path.
    bool whole = !glitch && d->first[0] != 255;
    int sx = left;
    for (uint8_t col = 0; col < cols; col++) {
        sx = left + (col * px >> 8);
        int next = left + ((col + 1) * px >> 8);
        xs[col] = sx;
        if (sx >= 320) {
            whole = false;
            break;
        }
        int a = sx < 0 ? 0 : sx, b = next > 320 ? 320 : next;
        if (a != sx || b != next) whole = false;
        for (int s = a; s < b && segs < 96;) {
            while (s < b && depth[s >> 2] > h)
                ++s;
            int e = s;
            while (e < b && depth[e >> 2] <= h)
                ++e;
            if (s >= b) break;
            if (s != a || e != b) whole = false;
            seg_a[segs] = s;
            seg_b[segs] = e;
            seg_col[segs++] = col;
            s = e;
        }
    }
    xs[cols] = left + (cols * px >> 8);
    if (segs != cols) whole = false;
    if (segs && hunter) visible_threat = true;
    // Then draw each sprite row once as merged colour runs and copy its
    // opaque spans down the remaining screen lines of that row.
    static int16_t span_a[96], span_b[96];
    for (uint8_t row = 0; segs && row < size; row++) {
        int ty = top + (row * px >> 8), tn = top + ((row + 1) * px >> 8);
        int y0 = ty < 0 ? 0 : ty, y1 = tn > 240 ? 240 : tn;
        if (y0 >= 240) break;
        if (y1 <= y0) continue;
        uint8_t *line = buf + y0 * 320;
        const uint8_t *src = img[row];
        int shift = nudge[row], ra = 0, rb = 0;
        uint8_t rc = 0, spans = 0;
        if (whole) {
            // Unclipped and unhidden: one fill per run of equal sprite pixels.
            for (uint8_t i = d->first[row], end = d->first[row + 1]; i < end; i++) {
                const uint8_t *r = d->run[i];
                int a = xs[r[0]], b = xs[r[1]];
                memset(line + a, r[2], b - a);
                if (spans && span_b[spans - 1] == a) {
                    span_b[spans - 1] = b;
                } else {
                    span_a[spans] = a;
                    span_b[spans++] = b;
                }
            }
        }
        for (uint8_t i = 0; !whole && i < segs; i++) {
            uint8_t c = src[seg_col[i]];
            if (!c) continue;
            int s = seg_a[i] + shift, e = seg_b[i] + shift;
            if (s < 0) s = 0;
            if (e > 320) e = 320;
            if (s >= e) continue;
            if (s == rb && c == rc) {
                rb = e;
            } else {
                if (rb > ra) memset(line + ra, rc, rb - ra);
                ra = s;
                rb = e;
                rc = c;
            }
            if (spans && span_b[spans - 1] == s) {
                span_b[spans - 1] = e;
            } else {
                span_a[spans] = s;
                span_b[spans++] = e;
            }
        }
        if (rb > ra) memset(line + ra, rc, rb - ra);
        uint8_t *dst = line + 320;
        for (int n = y1 - y0 - 1; n > 0; --n, dst += 320)
            for (uint8_t i = 0; i < spans; i++)
                memcpy(dst + span_a[i], line + span_a[i], span_b[i] - span_a[i]);
    }
}

static void project(unsigned tile, unsigned kind) { project_at(tile, kind, 0, 0); }

// ------------------------------------------------------------ wall fixtures
// Fixtures set into walls are painted onto the face of their wall cell as
// the rays strike it, so they hold their place, shape and perspective.
// Each is a small picture laid over part of the 32 x 32 texel face; colour
// zero lets the wall show through.
struct Decal {
    uint16_t cell;
    uint8_t u0, v0, scale, width, height;
    bool glitch;
    const uint8_t *img;
};
static struct Decal decals[5];
static uint8_t decal_count;

static void unpack(uint8_t *img, const uint8_t *packed) {
    for (unsigned i = 0; i < 128; i++) {
        img[2 * i] = sprite_ink[packed[i] >> 4];
        img[2 * i + 1] = sprite_ink[packed[i] & 15];
    }
}

static void add_decal(unsigned cell, const uint8_t *img, unsigned width, unsigned height, unsigned u0,
                      unsigned v0, unsigned scale, bool glitch) {
    decals[decal_count++] = (struct Decal){cell, u0, v0, scale, width, height, glitch, img};
}

// A full face picture from a 16 x 16 sprite, decoded once.
static const uint8_t *picture(unsigned frame) {
    static uint8_t img[4][256];
    static const uint8_t frames[4] = {S_DOOR, S_BREWER, S_KEYPAD + 8, S_CLOCK};
    static bool ready[4];
    unsigned k = 0;
    while (frames[k] != frame)
        k++;
    if (!ready[k]) unpack(img[k], detailed[frame]);
    ready[k] = true;
    return img[k];
}

// The desk shows the cup as it is now, with steam while it is full.
static const uint8_t *desk_picture(void) {
    static uint8_t img[256];
    static unsigned key;
    bool hide = player.coffee == EMPTY || (player.coffee == FULL && level.stage != WON), full = cup_full();
    unsigned now = 1 + hide + 2 * full;
    if (key == now) return img;
    key = now;
    unpack(img, detailed[S_DESK]);
    for (unsigned i = 0; i < 256; i++)
        if (img[i] == WHITE) img[i] = hide ? 0 : WHITE;
    if (img[4 * 16 + 4] == WHITE) img[4 * 16 + 4] = full ? BROWN : GRAY;
    if (full) img[1 * 16 + 4] = img[2 * 16 + 3] = img[3 * 16 + 4] = CREAM;
    return img;
}

// The clock face reads the time in a small seven-segment style.
static const uint8_t *clock_picture(void) {
    static uint8_t img[256];
    static unsigned key;
    unsigned now = 1 + distorted();
    if (key == now) return img;
    key = now;
    unpack(img, detailed[S_CLOCK]);
    static const char *const glyph[] = {"111101111001111", "111101101101111", "010", "111100110100111",
                                        "110101110101101"};
    static const uint8_t time[] = {0, 2, 1, 1}, error[] = {3, 4, 4};
    const uint8_t *text = now == 2 ? error : time;
    unsigned count = now == 2 ? 3 : 4, col = now == 2 ? 3 : 2;
    for (unsigned i = 0; i < count; i++) {
        unsigned w = text[i] == 2 ? 1 : 3;
        for (unsigned r = 0; r < 5; r++)
            for (unsigned c = 0; c < w; c++)
                if (glyph[text[i]][r * w + c] == '1') img[(5 + r) * 16 + col + c] = now == 2 ? RED : WHITE;
        col += w + 1;
    }
    return img;
}

// A lit skyline behind glass, in pane units: 28 wide, 19 tall. The
// silhouette belongs to the reflection, never to the map or the pursuit.
static const uint8_t *window_picture(void) {
    static uint8_t img[19][28];
    static unsigned key;
    unsigned now = 1 + at_window();
    if (key == now) return img[0];
    key = now;
    memset(img, 0, sizeof img);
#define pane(a, b, w, h, c)                                                                                 \
    for (int py = (b); py < (b) + (h); py++)                                                               \
        for (int px = (a); px < (a) + (w); px++)                                                           \
    img[py + 1][px + 2] = (c)
    pane(-1, -1, 26, 18, DARK);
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
    if (now == 2) {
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
    return img[0];
}

static void scene_decals(void) {
    decal_count = 0;
    // The Firewall's door glitches until the right code unlocks it.
    bool glitch = level.stage == FIREWALL && !firewall.unlocked;
    if (level.stage == INTRO || level.stage == WON) {
        bool warp = distorted();
        add_decal(WINDOW, window_picture(), 28, 19, 2, 5, 1, false);
        add_decal(DESK, desk_picture(), 16, 16, 0, 0, 2, false);
        add_decal(warp ? MOVED_BREWER : BREWER, picture(S_BREWER), 16, 16, 0, 0, 2, false);
        add_decal(warp ? BREWER : CLOCK, clock_picture(), 16, 16, 0, 0, 2, false);
        if (player.coffee == REFILLED) add_decal(DOOR, picture(S_DOOR), 16, 16, 0, 0, 2, true);
    } else if (level.stage == END || level.stage == FIREWALL) {
        add_decal(EXIT_DOOR, picture(S_DOOR), 16, 16, 0, 0, 2, glitch);
        if (level.stage == FIREWALL) add_decal(KEYPAD, picture(S_KEYPAD + 8), 16, 16, 8, 8, 1, false);
    } else if (level.stage == RUN) {
        // A glitching door closes each end of the hallway.
        add_decal(RUN_START_DOOR, picture(S_DOOR), 16, 16, 0, 0, 2, true);
        add_decal(RUN_END_DOOR, picture(S_DOOR), 16, 16, 0, 0, 2, true);
    }
}

// Paint one 4-pixel strip of a fixture over the wall just drawn. Rows come
// from the same projection as the wall texture, or the flat-shade split.
// Everything here is 8-bit and incremental: shifts and divisions of wider
// values call slow helpers on the eZ80.
static void decal_strip(uint8_t *p, const uint8_t *rows, uint8_t h, uint8_t u, const struct Decal *d,
                        uint8_t phase) {
    if (u < d->u0) return;
    uint8_t wide = d->scale == 2, x = (uint8_t)(u - d->u0) >> wide;
    if (x >= d->width) return;
    const uint8_t *src = d->img + x;
    uint8_t v = d->v0, end = v + (d->height << wide), sub = 0, py = 0;
    if (end > TEXELS) end = TEXELS;
    // Skip the wall above the picture.
    unsigned prev = 0;
    if (rows) {
        for (uint8_t i = 0; i < v; i++)
            prev += rows[i];
    } else {
        prev = (uint16_t)v * h >> 4;
    }
    p += 320 * prev;
    for (; v < end; v++) {
        uint8_t n;
        if (rows) {
            n = rows[v];
        } else {
            unsigned next = (uint16_t)(v + 1) * h >> 4;
            n = next - prev;
            prev = next;
        }
        if (n) {
            uint8_t c = *src;
            if (d->glitch && py % 3 == 0) {
                // Torn rows slide sideways and flash.
                int sx = (int)x - (int)((phase + py) % 5) + 2;
                c = sx >= 0 && sx < d->width ? src[sx - (int)x] : 0;
                if (c) c = (phase + py) & 1 ? CYAN : RED;
            }
            if (c) {
                do {
                    p[0] = p[1] = p[2] = p[3] = c;
                    p += 320;
                } while (--n);
            } else {
                p += 320 * n;
            }
        }
        if (++sub > wide) {
            sub = 0;
            src += d->width;
            py++;
        }
    }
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
    // Leaf litter has no grid.
    if (forest()) return;
    gfx_SetColor(WALL + 5);
    seams(fx, -fy, level.offset_x);
    seams(fy, fx, level.offset_y);
}

// One ceiling lamp over a point (x, y) relative to the player. The fitting
// is a rectangle fixed to the ceiling, long side east to west, so it keeps
// its place and shape as the view turns. Returns the projected centre and
// size so callers can add leads, or false.
static void fill_quad(const int *x, const int *y) {
    gfx_FillTriangle(x[0], y[0], x[1], y[1], x[2], y[2]);
    gfx_FillTriangle(x[0], y[0], x[2], y[2], x[3], y[3]);
}

static void lamp(int x, int y, uint8_t light, bool slats) {
    static const int8_t corner_x[4] = {-28, 28, 28, -28}, corner_y[4] = {-18, -18, 18, 18};
    int z, s;
    view(x, y, &z, &s);
    if (z < 120) return;
    int h = 12800 / z;
    int sx[4], sy[4], lo = 320, hi = -1, top = 240, bottom = 0;
    for (unsigned k = 0; k < 4; k++) {
        int zk, sk;
        view(x + corner_x[k], y + corner_y[k], &zk, &sk);
        if (zk < 64) return;
        sx[k] = 160 + 200 * sk / zk;
        sy[k] = 120 - 12800 / zk;
        if (sx[k] < lo) lo = sx[k];
        if (sx[k] > hi) hi = sx[k];
        if (sy[k] < top) top = sy[k];
        if (sy[k] > bottom) bottom = sy[k];
    }
    if (hi < 0 || lo >= 320) return;
    // Hidden unless every wall strip across it lies beyond the fitting.
    for (int col = (lo < 0 ? 0 : lo) / 4, last = (hi > 319 ? 319 : hi) / 4; col <= last; col++)
        if (depth[col] >= h) return;
    gfx_SetColor(light ? light : WALL + 2);
    fill_quad(sx, sy);
    if (light) {
        // Slats run across the tube: blend between the long edges.
        gfx_SetColor(SKY);
        for (int k = slats ? 1 : 4; k < 8; k += slats ? 1 : 8) {
            int ax = sx[0] + (sx[1] - sx[0]) * k / 8, ay = sy[0] + (sy[1] - sy[0]) * k / 8;
            int bx = sx[3] + (sx[2] - sx[3]) * k / 8, by = sy[3] + (sy[2] - sy[3]) * k / 8;
            gfx_Line(ax, ay, bx, by);
        }
    }
    // A dark rim, once the fitting is big enough that it would not swallow it.
    gfx_SetColor(WALL + 5);
    for (unsigned k = 0; bottom - top >= 6 && k < 4; k++)
        gfx_Line(sx[k], sy[k], sx[(k + 1) & 3], sy[(k + 1) & 3]);
}

static void lamp_over(unsigned tile, uint8_t light) {
    lamp((int)(tile % SIZE) * 128 + 64 - world_x(), (int)(tile / SIZE) * 128 + 64 - world_y(), light, false);
}

// Project fixtures at tile centers near the sight line. Use the same
// depth checks as the walls so a turn carries each lamp across the screen.
// Lamps that belong to a task or to The Firewall are drawn wherever they
// can be seen, so the player can find them from any angle.
static void fixtures(unsigned loss) {
    if (level.stage == FIREWALL) {
        for (unsigned i = 0; i < FIREWALL_LAMPS; i++)
            lamp_over(firewall_lamp[i], (firewall.lamps >> i) & 1 ? LAMP : 0);
        return;
    }
    int fx, fy;
    direction(&fx, &fy);
    int last_x = 0, last_y = 0;
    for (int i = 4; i > 0; --i) {
        int x = ((level.offset_x + i * fx + 64) & ~127) - level.offset_x;
        int y = ((level.offset_y + i * fy + 64) & ~127) - level.offset_y;
        if (x == last_x && y == last_y) continue;
        last_x = x;
        last_y = y;
        unsigned tile = AT((world_x() + x) >> 7, (world_y() + y) >> 7);
        enum Lamp look = lamp_state(tile);
        if (look == LAMP_PULSE || look == LAMP_RED) continue;
        // One or two of every four stutter while something shares the floor.
        bool lit = look == LAMP_NORMAL && i + loss <= 4 && !lamp_dark(tile);
        lamp(x, y, lit ? LAMP : 0, i == 1);
    }
    if (!ordinary(level.stage)) return;
    for (unsigned k = 0; k < SPOTS; k++) {
        enum Lamp look = lamp_state(level.spot[k]);
        if ((look == LAMP_PULSE || look == LAMP_RED || (look == LAMP_OFF && !lights_out())) &&
            (visible(level.spot[k]) || player.pos == level.spot[k]))
            lamp_over(level.spot[k], look == LAMP_PULSE ? CYAN : look == LAMP_RED ? RED : 0);
    }
}

static void details(unsigned loss) {
    // No lamps in the Void, nor in the wood.
    if (level.stage == VOID || forest()) return;
    fixtures(loss);
}

// Freestanding CRT and writing desk, projected from the center of the hall.
static void terminal_model(unsigned tile, bool lit) {
    if (!visible(tile)) return;
    int z, s;
    view((int)(tile % SIZE) * 128 + 64 - world_x(), (int)(tile / SIZE) * 128 + 64 - world_y(), &z, &s);
    int mid = 160 + 200 * s / z;
    int unit = (1600 + z / 2) / z;
    if (unit > 15) unit = 15;
    if (unit < 1) unit = 1;
#define crt(x, y, w, h, c) box(mid + (x) * unit, 120 + (y) * unit, (w) * unit, (h) * unit, c)
    crt(-7, 1, 14, 7, INK);
    crt(-6, 2, 12, 6, BROWN);
    crt(-5, 3, 10, 5, DARK);
    crt(-8, 1, 16, 1, SLATE);
    crt(-5, -7, 10, 8, INK);
    crt(-4, -7, 8, 7, GRAY);
    crt(-4, -6, 8, 5, DARK);
    int stroke = unit / 5 + 1;
    if (lit) {
        crt(-3, -6, 6, 4, TEAL);
        box(mid - 2 * unit, 120 - 5 * unit, unit * 3, stroke, CYAN);
        box(mid - 2 * unit, 120 - 4 * unit, unit * 2, stroke, CYAN);
        box(mid - 2 * unit, 120 - 3 * unit, unit / 2 + 1, stroke, GREEN);
    }
    crt(3, -1, 1, 1, GOLD);
    crt(-4, 0, 7, 1, CREAM);
    if (unit >= 4) {
        for (int i = -3; i < 3; i++)
            box(mid + i * unit, 120, stroke, unit, SLATE);
        box(mid - 4 * unit, 120 + unit / 2, 7 * unit, 1, DARK);
    }
#undef crt
}

// The End's terminal: a message that will not hold still, and every clue
// recovered so far. Only clues the Library has judged show a verdict.
static void cipher_page(void) {
    static const char noise[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789#%&?";
    static uint16_t state = 0x1d3;
    char text[CIPHER_LENGTH];
    ciphertext(text);
    // Mostly steady. Now and then, for a moment, one or two characters slip.
    state = state * 25173 + 13849;
    bool burst = (state >> 8) % 16 == 0;
    for (unsigned slips = burst ? 1 + ((state >> 4) & 1) : 0; slips; slips--) {
        state = state * 25173 + 13849;
        unsigned i = (state >> 8) % (CIPHER_LENGTH - 1);
        if (text[i] != ' ') text[i] = noise[(state >> 3) % (sizeof noise - 1)];
    }
    gfx_SetTextScale(2, 2);
    gfx_SetTextFGColor(burst && (state & 8) ? RED : CYAN);
    gfx_PrintStringXY(text, (320 - (int)gfx_GetStringWidth(text)) / 2 + (burst ? (int)((state >> 5) % 3) - 1 : 0), 50);
    gfx_SetTextScale(1, 1);
    box(0, 84, 320, 1, DARK);
    if (!archive.count) {
        gfx_SetTextFGColor(GRAY);
        center("No clues recovered.", 130);
    }
    // As many clues as fit, a long one taking two lines.
    unsigned shown = 0;
    for (int y = 94; archive.index + shown < archive.count; shown++) {
        uint8_t id = archive.log[archive.index + shown];
        const char *text = trace_text(id);
        int height = break_at(text, 258) ? 2 * LINE + 5 : 16;
        if (y + height > 210) break;
        if (archive.verified[id]) {
            gfx_SetTextFGColor(truthful(id) ? GREEN : RED);
            gfx_PrintStringXY(truthful(id) ? "TRUE" : "FALSE", 8, y);
        }
        gfx_SetTextFGColor(WHITE);
        wrapped(text, 56, y, 258, false);
        y += height;
    }
    gfx_SetTextFGColor(GOLD);
    bool more = archive.index || archive.index + shown < archive.count;
    center(more ? "UP/DOWN  Scroll      ENTER  Close" : "ENTER  Close", 215);
}

static void terminal(void) {
    static const char *const titles[] = {"Level records", "Entity records", "Evaluate clue",
                                         "Disconnect"};
    gfx_SetPalette(colors, sizeof colors, 0);
    gfx_FillScreen(0);
    box(0, 0, 320, 34, DARK);
    gfx_SetTextFGColor(GOLD);
    center(archive.page == READING ? "CLUE   /   RECOVERED" : "TERMINAL", 13);
    gfx_SetTextFGColor(CYAN);
    if (archive.page == CIPHER) {
        cipher_page();
    } else if (archive.page == RELEASE) {
        center("It is a cryptogram.", 52);
        gfx_SetTextFGColor(WHITE);
        center("The first word is CODE.", 76);
        center("The key has four letters. It repeats.", 94);
        center("After Z come the digits 0 to 9.", 112);
        gfx_SetTextFGColor(GRAY);
        center("Recorded with your clues.", 160);
        gfx_SetTextFGColor(GOLD);
        center("ENTER   Exit", 202);
    } else if (archive.page == READING) {
        center("A memory surfaces.", 65);
        gfx_SetTextFGColor(WHITE);
        wrapped(entry_name(), 8, break_at(entry_name(), 304) ? 102 : 108, 304, true);
        center("ENTER  Continue", 200);
    } else {
        center(titles[archive.topic], 49);
        gfx_SetTextFGColor(WHITE);
        wrapped(entry_name(), 8, break_at(entry_name(), 304) ? 77 : 83, 304, true);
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

// ------------------------------------------------------------ tokens
// The Level Decoder: the floor drawn in a circle at the top right, turned
// so that ahead is up. It reaches two tiles for every shard still held.
enum { MAP_X = 284, MAP_Y = 48, MAP_BLOCKS = 14 };
static void decoder_map(void) {
    // Half the blocks across each two-pixel row of the circle.
    static const uint8_t half[MAP_BLOCKS] = {13, 13, 13, 13, 13, 12, 12, 12, 11, 10, 9, 8, 7, 5};
    int reach = 2 * (MAX_LOST - player.lost);
    if (reach <= 0) return;
    int fx, fy;
    direction(&fx, &fy);
    // World units per screen pixel, in 256ths, along the screen's right
    // and down directions.
    int unit = reach * 128 * 256 / (2 * MAP_BLOCKS);
    int rx = unit * -fy / 128, ry = unit * fx / 128, dx = -unit * fx / 128, dy = -unit * fy / 128;
    int cx = world_x(), cy = world_y();
    gfx_SetColor(SLATE);
    gfx_Circle(MAP_X, MAP_Y, 2 * MAP_BLOCKS + 1);
    for (int by = -MAP_BLOCKS; by < MAP_BLOCKS; by++) {
        int n = half[by < 0 ? -by - 1 : by], sy = 2 * by + 1, sx = -2 * n + 1;
        int wx = sx * rx + sy * dx, wy = sx * ry + sy * dy;
        uint8_t *line = &gfx_vbuffer[MAP_Y + 2 * by][MAP_X - 2 * n];
        for (int bx = -n; bx < n; bx++, line += 2, wx += 2 * rx, wy += 2 * ry) {
            int x = cx + (wx >> 8), y = cy + (wy >> 8);
            uint8_t c = DARK;
            if (x >= 0 && y >= 0 && x < SIZE * 128 && y < SIZE * 128) {
                uint8_t cell = level.map[AT(x >> 7, y >> 7)];
                c = cell == FOG ? DARK : cell ? GRAY : INK;
            }
            line[0] = line[1] = line[320] = line[321] = c;
        }
    }
    box(MAP_X - 1, MAP_Y - 1, 2, 2, WHITE);
    box(MAP_X - 1, MAP_Y - 4, 2, 2, GOLD);
}

// The Seeker: a mark along the top edge that leans toward the nearest thing
// worth finding. Straight toward it, not along the way there; at the edges
// and darker when it lies behind.
static void seeker_mark(void) {
    unsigned tile = seeker_target();
    if (!tile) return;
    int z, side;
    view((int)(tile % SIZE) * 128 + 64 - world_x(), (int)(tile / SIZE) * 128 + 64 - world_y(), &z, &side);
    int across = side < 0 ? -side : side, x;
    if (z > 0)
        x = 160 + 140 * side / (across + z);
    else
        x = side < 0 ? 14 : 306;
    uint8_t c = z > 0 ? GOLD : RUST;
    for (int k = 0; k < 4; k++) {
        box(x - k, 3 + k, 2 * k + 1, 1, c);
        box(x - k, 9 - k, 2 * k + 1, 1, c);
    }
}

static void tokens(void) {
    bool here = level.stage == ZERO || ordinary(level.stage) || level.stage == RUN || level.stage == LIBRARY ||
                level.stage == END || level.stage == FIREWALL;
    if (!here) return;
    if (level.token) project(level.token, level.token_kind == DECODER ? S_DECODER : S_SEEKER);
    if (player.tokens & DECODER) decoder_map();
    if (player.tokens & SEEKER) seeker_mark();
}

// Glitch lines across the view while the floor changes. cover runs from 0
// (clear) to 256 (every line taken). Bands of one to four lines are torn
// sideways, smeared into a colour, or striped; at full cover nothing of the
// floor shows, so it can change unseen.
static void rift_lines(unsigned cover) {
    if (!cover) return;
    static const uint8_t inks[] = {WHITE, CYAN, RED, DARK, INK, GRAY, WALL + 2, WALL + 5, SKY, FLOOR, INK, DARK};
    // Caught, the lines run in reds and oranges.
    static const uint8_t embers[] = {EMBER, EMBER + 1, EMBER + 2, EMBER + 3, RED, RUST, EMBER + 1, INK,
                                     EMBER + 2, BROWN, EMBER, EMBER + 3};
    _Static_assert(sizeof inks == sizeof embers, "same palette count");
    const uint8_t *set = rift() == RIFT_GRAB ? embers : inks;
    // The same pattern for RIFT_HOLD_PATTERN ms: as cover grows within it,
    // lines only join; the whole pattern changes at most twice a second.
    uint16_t state = 0x51c3 + 0x2b9 * (rift_elapsed() / RIFT_HOLD_PATTERN);
    uint8_t *buf = &gfx_vbuffer[0][0];
    for (unsigned y = 0; y < 240;) {
        state = state * 25173 + 13849;
        uint8_t r = state >> 8, band = 1 + (state & 3);
        if (y + band > 240) band = 240 - y;
        if (cover >= 256 || r < cover) {
            uint8_t mode = (state >> 4) & 3, c = set[(state >> 6) % sizeof inks];
            for (uint8_t k = 0; k < band; k++) {
                uint8_t *line = buf + (y + k) * 320;
                if (mode == 0 || cover >= 224) {
                    memset(line, c, 320);
                } else if (mode == 1) {
                    unsigned a = r % 200, w = 40 + (state & 127);
                    memset(line + a, c, a + w > 320 ? 320 - a : w);
                } else if (mode == 2) {
                    // Tear the line sideways.
                    unsigned shift = 8 + (r & 63);
                    memmove(line + shift, line, 320 - shift);
                    memset(line, c, shift);
                } else {
                    for (unsigned x = (r & 7); x < 320; x += 16)
                        memset(line + x, c, x + 8 > 320 ? 320 - x : 8);
                }
            }
        }
        y += band;
    }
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

// Four digits, three lights. The panel replaces the view while in use.
static void keypad_panel(void) {
    gfx_SetPalette(colors, sizeof colors, 0);
    gfx_FillScreen(0);
    gfx_SetTextFGColor(GOLD);
    center("FIREWALL", 20);
    gfx_SetTextScale(3, 3);
    for (unsigned i = 0; i < CODE_DIGITS; i++) {
        int x = 84 + 40 * i;
        box(x, 62, 32, 44, DARK);
        gfx_SetTextFGColor(i == firewall.cursor ? GOLD : WHITE);
        gfx_SetTextXY(x + 5, 72);
        gfx_PrintChar('0' + firewall.entry[i]);
        if (i == firewall.cursor) box(x, 110, 32, 3, GOLD);
    }
    gfx_SetTextScale(1, 1);
    for (unsigned i = 0; i < FIREWALL_LAMPS; i++)
        box(130 + 22 * i, 138, 14, 6, (firewall.lamps >> (FIREWALL_LAMPS - 1 - i)) & 1 ? GOLD : DARK);
    gfx_SetTextFGColor(WHITE);
    center("LEFT/RIGHT  Digit      UP/DOWN  Change", 182);
    center("ENTER  Submit      2nd  Step back", 204);
}

void render(void) {
    gfx_Wait();
    visible_threat = false;
    if (level.stage == FIREWALL && firewall.open) {
        keypad_panel();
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
    scene_decals();
    bool lost = level.stage == VOID, wood = forest();
    unsigned void_ms = lost ? void_time() : 0, void_light = lost ? void_brightness() : 0;
    uint8_t tear = decal_count || lost ? glitch_phase() : 0;
    for (int i = 0; i < 80; ++i, rx -= fy * 82, ry += fx * 82) {
        int dx = (rx + 2048) >> 12, dy = (ry + 2048) >> 12;
        uint8_t face;
        unsigned raw = cast_ray(dx, dy, &face);
        unsigned h = raw > 120 ? 120 : raw;
        depth[i] = raw;
        // The edge of an endless floor's window: leave the haze showing.
        // The Void's fog stands much closer, and closes in as the light goes.
        if (*ray_cell == FOG || (lost && raw < 54 - void_light)) continue;
        unsigned shade = (face >> 7) + (h < 50) + (h < 28) + (h < 19) + (h < 13) + (h < 9);
        uint8_t *p = screen + 4 * i + 320u * (120 - h);
        if (h >= 16) {
            unsigned u = face & 31;
            // Adjacent wallpaper strips drift in opposite directions.
            if (warp) u = (u + ((i & 8) ? phase : 32 - phase)) & 31;
            // Keep chase chevrons pointing down both sides of the corridor.
            if (level.stage == RUN && !(face & 128) && player.pos / SIZE >= 15) u = 31 - u;
            unsigned index = raw <= 200 ? raw : 200 + (raw - 200 + 8) / 16;
            const uint8_t *rows = spans[index > 255 ? 255 : index];
            const uint8_t (*tex)[TEXELS] = surface;
            if (lost) {
                unsigned cell = ray_cell - level.map;
                unsigned slot = (void_ms + cell * 37) >> 9;
                uint8_t pick = mix8(slot, cell) % 3;
                if (mix8(slot + i, tear) < 24) {
                    pick = (pick + 1) % 3;
                    u ^= 9;
                }
                if (pick) tex = void_surface[pick - 1];
            }
            textured(p, tex[u], rows, WALL_INK + 8 * shade);
            for (uint8_t k = 0; k < decal_count; k++)
                if (ray_cell == level.map + decals[k].cell) {
                    // Faces seen from the east or north run right to left.
                    unsigned du = face & 31;
                    if ((face & 128) ? dx < 0 : dy > 0) du = 31 - du;
                    decal_strip(p, rows, h, du, &decals[k], tear);
                }
        } else {
            strip(p, 2 * h, (WALL + shade) * 0x010101u);
            if (wood) continue;
            // Ceiling and skirting trim on distant walls, written in place.
            // Drawing these as separate fills cost about 160 calls per frame.
            p[0] = p[1] = p[2] = p[3] = WALL + 5;
            uint8_t *end = p + 640 * h;
            for (uint8_t *q = end - (h >= 10 ? 640 : 320); q < end; q += 320)
                q[0] = q[1] = q[2] = q[3] = WALL + 6;
            for (uint8_t k = 0; k < decal_count; k++)
                if (ray_cell == level.map + decals[k].cell) {
                    unsigned du = face & 31;
                    if ((face & 128) ? dx < 0 : dy > 0) du = 31 - du;
                    decal_strip(p, NULL, h, du, &decals[k], tear);
                }
        }
    }
    poll_keys();
    details(loss);
    if (level.stage == INTRO || level.stage == WON) {
        // Window, desk, machine, clock and door are painted on their walls.
    } else if (level.stage == LIBRARY || level.stage == END) {
        terminal_model(TERMINAL, true);
    } else if (level.stage == FIREWALL) {
    } else if (level.stage == VOID) {
        // Past four fifths dark, the words come through.
        if (void_poem()) {
            gfx_SetTextFGColor(CREAM);
            for (unsigned i = 0; i < sizeof poem / sizeof *poem; ++i)
                center(poem[i], 36 + 24 * i - (i > 2 ? 12 : 0));
            gfx_SetTextFGColor(WHITE);
        }
    } else {
        for (unsigned i = 0; i < player.lost; ++i)
            project(level.shards[i], S_SHARD);
        for (unsigned i = 0; wood && i < FOREST_PAGES; i++)
            if (forest_page(i)) project(forest_page(i), S_PAGE);
        if (archive.trace) project(archive.trace, S_TRACE);
        const uint16_t *props;
        for (unsigned i = 0, n = run_props(&props); i < n; i++) {
            static const uint8_t look[3] = {S_DESK, S_CABINET, S_CHAIR};
            project(props[i], look[props[i] % 3]);
        }
        for (unsigned k = 0; k < SPOTS; k++) {
            unsigned kind = spot_sprite(k);
            if (spot_console(k))
                terminal_model(level.spot[k], console_awake(k));
            else if (kind)
                project(level.spot[k], kind);
        }
        if (level.hunter) {
            static const unsigned sprite[] = {S_SHADOW, S_OBSERVER, S_LISTENER, S_MIMIC};
            static const unsigned guise[GUISES] = {S_MIMIC, S_FAKE_TRACE, S_FAKE_DECODER, S_FAKE_SEEKER};
            unsigned kind = wood ? S_LAMPLIGHTER : sprite[threat()];
            if (kind == S_MIMIC) kind = level.revealed ? S_MAW : guise[level.guise];
            int gx, gy;
            glide_offset(&gx, &gy);
            project_at(level.hunter, kind, gx, gy);
        }
    }
    tokens();
    rift_lines(rift_cover());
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

// Ease the whole palette down to black over about three seconds.
static void fade_out(void) {
    static uint16_t shown[CAPTION + 1];
    for (int k = 31; k >= 0; --k) {
        for (unsigned i = 0; i <= CAPTION; i++)
            shown[i] = dim1555(colors[i], (unsigned)k);
        gfx_SetPalette(shown, sizeof shown, 0);
        delay(100);
    }
}

void ending(void) {
    gfx_Wait();
    if (level.stage == WON) {
        // Back at the desk. Hold there, let it go dark slowly, then say it.
        say("Am I back? The coffee is still warm.");
        render();
        gfx_Wait();
        delay(3500);
        fade_out();
        gfx_FillScreen(0);
        gfx_SetPalette(colors, sizeof colors, 0);
        gfx_SetTextFGColor(WHITE);
        center("You escaped", 110);
        gfx_SwapDraw();
        gfx_Wait();
        delay(3500);
        return;
    }
    // The poem is already up, over full darkness. Hold it, then let it go.
    gfx_FillScreen(0);
    gfx_SetPalette(colors, sizeof colors, 0);
    for (unsigned i = 0; i < sizeof poem / sizeof *poem; ++i)
        center(poem[i], 36 + 24 * i - (i > 2 ? 12 : 0));
    gfx_SwapDraw();
    gfx_Wait();
    if (level.stage == VOID) {
        delay(1500);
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
        delay(3500);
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
        center("TI-84 Plus CE    /    1.0", 222);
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
