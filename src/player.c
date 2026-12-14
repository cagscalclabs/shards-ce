#include "events.h"
#include "camera.h"
#include "library.h"
#include "stairs.h"

struct Player player;

void new_game(uint32_t seed) {
    archive = (struct Archive){0};
    player = (struct Player){.seed = seed ? seed : 1};
    puzzle_init();
    enter(INTRO);
}

bool distorted(void) {
    return level.stage == INTRO && (player.coffee == ALTERED || player.coffee == REFILLED);
}

static void interact(void) {
    unsigned target = player.coffee == FULL ? DESK : distorted() ? MOVED_BREWER : BREWER;
    int x = (int)(target % SIZE) * 128 + 64 - world_x();
    int y = (int)(target / SIZE) * 128 + 64 - world_y();
    int z, side;
    view(x, y, &z, &side);
    if (z <= 0 || side * 5 > 4 * z || side * 5 < -4 * z || x * x + y * y > 192 * 192) return;
    if (target == BREWER && player.coffee == EMPTY) {
        player.coffee = FULL;
        say("Back to my desk.");
    } else if (target == DESK && player.coffee == FULL) {
        begin_sighting();
    } else if (target == MOVED_BREWER && player.coffee == ALTERED) {
        player.coffee = REFILLED;
        level.map[DOOR] = 1;
        say("That door was open.");
    }
}

// A square footprint prevents squeezing through diagonal wall corners.
static bool clear_at(int x, int y) {
    int left = (x - 24) >> 7, right = (x + 24) >> 7, top = (y - 24) >> 7, bottom = (y + 24) >> 7;
    return !level.map[AT(left, top)] && !level.map[AT(right, top)] && !level.map[AT(left, bottom)] &&
           !level.map[AT(right, bottom)];
}

static bool move_player(bool reverse) {
    int dx, dy;
    direction(&dx, &dy);
    if (reverse) {
        dx = -dx;
        dy = -dy;
    }
    int x = world_x(), y = world_y();
    // Split a half-tile stride so we can slide along either wall.
    for (int i = 1; i <= 2; ++i) {
        int nx = x + dx * i / 4 - dx * (i - 1) / 4;
        int ny = y + dy * i / 4 - dy * (i - 1) / 4;
        if (level.stage == INTRO && player.coffee == REFILLED && dy > 0 &&
            AT(x >> 7, (ny + 24) >> 7) == DOOR) {
            enter(ZERO);
            return false;
        }
        if (clear_at(nx, y)) x = nx;
        if (clear_at(x, ny)) y = ny;
    }
    if (x == world_x() && y == world_y()) return false;
    player.pos = AT(x >> 7, y >> 7);
    level.offset_x = (x & 127) - 64;
    level.offset_y = (y & 127) - 64;
    return true;
}

void act(enum Action action) {
    if (level.stage == INTRO && player.coffee == SIGHTING) return;
    if (library_action(action)) return;
    if (level.stage == VOID || level.stage == WON) return;
    if (level.stage == END || level.stage == STAIRS) {
        stair_action(action);
        return;
    }
    switch (action) {
    case LEFT:
        player.facing = (player.facing + 31) & 31;
        return;
    case RIGHT:
        player.facing = (player.facing + 1) & 31;
        return;
    case USE:
        if (level.stage == INTRO) interact();
        return;
    case BACK:
    case FORWARD:
        if (!move_player(action == BACK)) return;
        if (level.stage == INTRO) {
            if (player.coffee == SPILLED && player.pos == DOOR) {
                player.coffee = ALTERED;
                // The far side of the break room has closed in.
                for (int y = 4; y <= 7; y++)
                    level.map[AT(7, y)] = 1;
            }
            return;
        }
        break;
    default:
        return;
    }
    unsigned front = player.pos;
    if (front == level.hunter) {
        fracture();
        return;
    }
    footstep();
    for (unsigned i = 0; i < player.lost; ++i) {
        if (level.shards[i] != front) continue;
        level.shards[i] = level.shards[--player.lost];
        level.shards[player.lost] = 0;
        if (!player.lost) {
            if (player.returns < 2) ++player.returns;
            enter(ZERO);
            return;
        }
        say("For a moment, I remember.");
        break;
    }
    if (front == archive.trace) read_trace();
    if (++player.steps >= level.budget) fracture();
}
