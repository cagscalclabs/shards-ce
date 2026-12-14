#include "camera.h"

// One revolution in 11.25 degree increments. All products fit in signed ADL ints.
static const int16_t sine[TURN] = {0,    25,   49,   71,   91,   106,  118, 126, 128, 126, 118,
                                   106,  91,   71,   49,   25,   0,    -25, -49, -71, -91, -106,
                                   -118, -126, -128, -126, -118, -106, -91, -71, -49, -25};

void direction(int *x, int *y) {
    *x = sine[player.facing];
    *y = -sine[(player.facing + EAST) & 31];
}

void view(int dx, int dy, int *forward, int *side) {
    int x, y;
    direction(&x, &y);
    *forward = (dx * x + dy * y) / 128;
    *side = (dy * x - dx * y) / 128;
}

// Compare boundary times by cross multiplication. Add 4096 to Y hits
// so a single return value describes both the axis and the distance.
#ifndef HOST_TEST
extern int cross_grid(const uint8_t *cell, int sx, int sy, int error, int subtract_x, int subtract_y,
                      int nx, int ny);
#endif

const uint8_t *ray_cell;

static int walk(int dx, int dy, unsigned target) {
    int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
    int sx = dx < 0 ? -1 : 1, sy = dy < 0 ? -SIZE : SIZE;
    int nx = dx < 0 ? 64 + level.offset_x : 64 - level.offset_x;
    int ny = dy < 0 ? 64 + level.offset_y : 64 - level.offset_y;
    int error = nx * ay - ny * ax;
#ifndef HOST_TEST
    if (!target)
        return cross_grid(level.map + player.pos, sx, sy, error, -ay * 128, ax * 128, nx, ny + 4096);
#endif
    int cell = player.pos;
    for (;;) {
        bool vertical = error < 0;
        cell += vertical ? sx : sy;
        if (level.map[cell]) {
            ray_cell = level.map + cell;
            return target ? 0 : vertical ? nx : 4096 + ny;
        }
        if (cell == (int)target) return 1;
        if (vertical) {
            nx += 128;
            error += ay * 128;
        } else {
            ny += 128;
            error -= ax * 128;
        }
    }
}

unsigned cast_ray(int dx, int dy, uint8_t *face) {
    int hit = walk(dx, dy, 0);
    bool vertical = hit < 4096;
    int dist = hit & 4095, speed = vertical ? dx : dy;
    if (speed < 0) speed = -speed;
    unsigned height = 100 * speed / (dist ? dist : 1);
    // Distant walls are flat shaded. Skip the texture coordinate and its division,
    // except in the small fixed rooms where fixtures are painted on the walls.
    if (height < 16 && (ordinary(level.stage) || level.stage == ZERO || level.stage == RUN)) {
        *face = vertical ? 128 : 0;
        return height;
    }
    int u = vertical ? 64 + level.offset_y + dist * dy / speed : 64 + level.offset_x + dist * dx / speed;
    *face = (vertical ? 128 : 0) | ((u >> 2) & 31);
    return height;
}

bool visible(unsigned tile) {
    if (!tile || tile == player.pos) return false;
    int dx = (int)(tile % SIZE) * 128 + 64 - world_x(), dy = (int)(tile / SIZE) * 128 + 64 - world_y();
    int f, s;
    view(dx, dy, &f, &s);
    return f > 0 && s * 5 <= 4 * f && s * 5 >= -4 * f && walk(dx, dy, tile);
}
