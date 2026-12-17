#include "materials.h"

// Column-major, so the inner eZ80 loop reads consecutive bytes.
uint8_t surface[TEXELS][TEXELS];
uint8_t ground[96][320];
uint8_t spans[256][TEXELS + 1];

void build_projection(void) {
    // Clip the nearest wall to the middle of the texture, without squash.
    for (int index = 16; index < 256; ++index) {
        int h = index <= 200 ? index : 200 + (index - 200) * 16;
        int prev = 0;
        for (int v = 0; v < TEXELS; v++) {
            int end = (v + 1) * h / 16;
            if (h > 120) {
                end -= h - 120;
                if (end < 0) end = 0;
                if (end > 240) end = 240;
            }
            spans[index][v] = end - prev;
            prev = end;
        }
        spans[index][TEXELS] = 255;
    }
}

// Cache the grain and depth bands. Grid seams are projected at draw time.
void build_ground(void) {
    uint16_t noise = 173;
    for (int h = 24; h < 120; h++) {
        int band = h >= 80 ? 0 : h >= 60 ? 1 : h >= 44 ? 2 : h >= 32 ? 3 : 4;
        for (int x = 0; x < 320; x += 2) {
            noise = (uint16_t)((noise >> 1) ^ ((noise & 1) ? 0xb400 : 0));
            int tone = (noise & 7) < 2 ? 1 : (noise & 7) == 2 ? 2 : 0;
            if ((noise & 63) == 0) tone = 7;
            ground[h - 24][x] = ground[h - 24][x + 1] = GROUND_INK + 8 * band + tone;
        }
    }
}

enum Material material_for(unsigned stage) {
    static const enum Material materials[] = {
        OFFICE,       PAPER, IVY,  PIPE,  TILE,   PIPE, BLOCK, TILE,   VENT,  BLOCK,
        OFFICE,       PIPE,  TILE, PLANK, SIGNAL, IVY,  PAPER, SIGNAL, ALARM, [LIBRARY] = BOOKS,
        [END] = PLANK, [FIREWALL] = SIGNAL, [FOREST_LOOK] = BARK};
    return materials[stage];
}

// Surface inks: shadow, recess, dark, mid, base, highlight, glint, accent.
static unsigned sample(enum Material m, unsigned x, unsigned y) {
    unsigned u = x & 7, v = y & 7;
    unsigned grain = (x * 37 + y * 17 + x * y * 7) & 31;
    if (m == BARK) {
        // One trunk to a tile, flaring at the roots, with darkness either
        // side and needles hanging across the top.
        if (y < 5 + (grain & 3)) return grain < 9 ? 2 : grain < 13 ? 1 : 0;
        unsigned left = y >= 27 ? 31 - y + 6 : 10, right = 31 - left;
        if (x < left || x > right) return 0;
        if (x == left) return 2;
        if (x == right) return 1;
        if (((x + (y >> 2) + (x >> 2)) & 3) == 0) return 1;
        if (x == left + 2 && (y & 4)) return 5;
        if (y >= 14 && y <= 16 && x >= 15 && x <= 17) return 2;
        return grain < 6 ? 3 : 4;
    }
    if (y == 0 || y >= 30) return 0;
    if (y == 1 || y == 29) return 2;
    if (y == 28) return 5;
    switch (m) {
    case PAPER: {
        unsigned fold = u < 4 ? u : 7 - u;
        unsigned leaf = v < 4 ? v : 7 - v;
        if (leaf + fold == 3) return 3;
        if (leaf + fold == 4) return 5;
        if (leaf + fold == 6) return 3;
        return grain == 1 ? 3 : 4;
    }
    case OFFICE:
        if (x == 0 || y == 21) return 1;
        if (x == 1 || y == 22) return 5;
        return y > 21 ? 2 : 4;
    case IVY: {
        unsigned d = (x + ((y / 4) & 1)) & 7;
        if (y < 6 + ((x / 8) * 11) % 22) {
            if (d == 2) return 1;
            if ((d == 1 && v < 4) || (d == 3 && v >= 4)) return 7;
            if ((d == 0 && v == 1) || (d == 4 && v == 5)) return 6;
        }
        return grain < 4 ? 2 : 3;
    }
    case PIPE:
        if (y == 8 || y == 9 || y == 23) return x % 8 == 3 ? 6 : 1;
        if (x < 7 || (x >= 16 && x < 20)) {
            static const uint8_t tube[] = {1, 4, 6, 5, 4, 2, 0};
            return tube[u];
        }
        if (y == 20 || y == 21) return 7;
        return x == 12 ? 1 : 3;
    case TILE:
        if (!u || !v) return 2;
        if (u == 1 || v == 1) return 6;
        if (y >= 17 && y < 24) return 7;
        return u == 7 || v == 7 ? 3 : 4;
    case BLOCK:
        if (!v || !((x + ((y & 8) ? 8 : 0)) & 15)) return 1;
        return v == 1 ? 5 : grain < 5 ? 3 : 4;
    case VENT:
        if (!x || x == 15) return 1;
        if (x > 2 && x < 13 && y > 4 && y < 21) return y % 3 == 0 ? 5 : 0;
        if (y == 8 && x > 19 && x < 24) return 7;
        if (x == 19 && y > 13 && y < 20) return 6;
        return 3;
    case BOOKS: {
        if (x == 0 || x == 31 || !v) return 0;
        if (v == 1) return 5;
        unsigned spine = (x + 3 * (y >> 3)) % 16;
        if (spine == 0 || spine == 4 || spine == 7 || spine == 12) return 1;
        if (v == 2 && spine < 7) return 0;
        if (v == 4 || v == 7) return spine > 7 ? 5 : 3;
        return spine < 4 ? 6 : spine < 7 ? 7 : spine < 12 ? 2 : 4;
    }
    case PLANK:
        if (!u) return 1;
        if (u == 1) return 5;
        return (x + (y / 5)) % 5 == 0 ? 3 : 4;
    case SIGNAL:
        if (y == 9 || y == 19) return 7;
        if (((x + y / 3 * 7) & 15) < 4) return 2;
        return (y & 1) ? 3 : 4;
    case BARK: // Handled above.
        break;
    case ALARM:
        if (y >= 12 && y <= 18) return ((x + (y < 15 ? 15 - y : y - 15)) & 7) < 4 ? 7 : 0;
        if (!x || y == 6 || y == 23) return 1;
        return x == 1 ? 5 : 4;
    }
    return 4;
}

void build_surface(enum Material m) {
    for (unsigned x = 0; x < TEXELS; x++)
        for (unsigned y = 0; y < TEXELS; y++)
            surface[x][y] = sample(m, x, y);
}
