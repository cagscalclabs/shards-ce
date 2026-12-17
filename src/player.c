#include "events.h"
#include "camera.h"
#include "library.h"
#include "firewall.h"
#include "tasks.h"
#include <stddef.h>

struct Player player;

void new_game(uint32_t seed) {
    archive = (struct Archive){0};
    player = (struct Player){.seed = seed ? seed : 1, .drift = 1};
    firewall_init();
    enter(INTRO);
}

bool distorted(void) {
    return level.stage == INTRO && (player.coffee == ALTERED || player.coffee == REFILLED);
}

// Generous on purpose: within two and a quarter tiles and a 45 degree cone.
// Fixtures sit inside solid tiles, so the old 1.5 tile radius left almost no
// room to stand, and players read "facing it" far more loosely than the ray does.
bool in_reach(unsigned target) {
    int x = (int)(target % SIZE) * 128 + 64 - world_x();
    int y = (int)(target / SIZE) * 128 + 64 - world_y();
    int z, side;
    view(x, y, &z, &side);
    return z > 0 && side <= z && side >= -z && x * x + y * y <= 288 * 288;
}

// A quiet prompt when the next useful object is in reach. Story captions win.
static void prompt(bool insist) {
    const char *text = NULL;
    if (level.stage == INTRO) {
        if (player.coffee == EMPTY && in_reach(BREWER))
            text = "ENTER   Pour a coffee";
        else if (player.coffee == FULL && in_reach(DESK))
            text = "ENTER   Set the mug down";
        else if (player.coffee == ALTERED && in_reach(MOVED_BREWER))
            text = "ENTER   Try the machine again";
    } else if (level.stage == LIBRARY && in_reach(TERMINAL))
        text = "ENTER   Use terminal";
    else if (level.stage == END && in_reach(TERMINAL))
        text = "ENTER   Read the terminal";
    else if (level.stage == END && in_reach(EXIT_DOOR))
        text = "ENTER   Leave through the door";
    else if (level.stage == FIREWALL && in_reach(KEYPAD))
        text = "ENTER   Use the keypad";
    else if (ordinary(level.stage))
        text = task_prompt();
    if (text && (insist || !*notice())) say(text);
}

static void interact(void) {
    unsigned target = player.coffee == FULL ? DESK : distorted() ? MOVED_BREWER : BREWER;
    if (!in_reach(target)) return;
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

// Freestanding objects block walking, but rays pass over them.
static bool blocked(unsigned tile) {
    return level.map[tile] || ((level.stage == LIBRARY || level.stage == END) && tile == TERMINAL) ||
           solid_spot(tile);
}

// A square footprint prevents squeezing through diagonal wall corners.
static bool clear_at(int x, int y) {
    int left = (x - 24) >> 7, right = (x + 24) >> 7, top = (y - 24) >> 7, bottom = (y + 24) >> 7;
    return !blocked(AT(left, top)) && !blocked(AT(right, top)) && !blocked(AT(left, bottom)) &&
           !blocked(AT(right, bottom));
}

// When the main axis of travel is blocked only by the edge of an opening,
// ease sideways toward it instead of stopping dead on the door jamb.
static int round_corner(int x, int y, int ax, int ay) {
    for (int k = 8; k <= 48; k += 8) {
        for (int s = -1; s <= 1; s += 2) {
            int sx = ax ? 0 : s * k, sy = ay ? 0 : s * k;
            if (clear_at(x + sx, y + sy) && clear_at(x + sx + ax, y + sy + ay)) return s * 8;
        }
    }
    return 0;
}

// Move up to 64 units along the facing. Sub-steps of at most 32 units keep
// the 24 unit footprint from passing through a wall, and each axis is tried
// separately so the player slides along walls.
static bool move_player(bool reverse, unsigned units) {
    int dx, dy;
    direction(&dx, &dy);
    if (reverse) {
        dx = -dx;
        dy = -dy;
    }
    int x0 = world_x(), y0 = world_y(), x = x0, y = y0;
    bool major_y = (dy < 0 ? -dy : dy) >= (dx < 0 ? -dx : dx);
    for (unsigned done = 0; done < units;) {
        unsigned next = units - done > 32 ? done + 32 : units;
        int ix = dx * (int)next / 128 - dx * (int)done / 128;
        int iy = dy * (int)next / 128 - dy * (int)done / 128;
        done = next;
        if (level.stage == INTRO && player.coffee == REFILLED && dy > 0 &&
            AT(x >> 7, (y + iy + 24) >> 7) == DOOR) {
            enter(ZERO);
            return false;
        }
        bool moved_x = clear_at(x + ix, y), moved_y;
        if (moved_x) x += ix;
        moved_y = clear_at(x, y + iy);
        if (moved_y) y += iy;
        if (major_y && !moved_y && iy)
            x += round_corner(x, y, 0, iy);
        else if (!major_y && !moved_x && ix)
            y += round_corner(x, y, ix, 0);
    }
    if (x == x0 && y == y0) return false;
    player.pos = AT(x >> 7, y >> 7);
    level.offset_x = (x & 127) - 64;
    level.offset_y = (y & 127) - 64;
    return true;
}

// Distance walked since the last counted step. A step is still half a tile.
static unsigned stride;

bool stride_on(bool reverse, unsigned units) {
    if (level.stage == INTRO && player.coffee == SIGHTING) return false;
    if (archive.page != CLOSED || level.stage == WON || firewall.open || rifting()) return false;
    uint8_t stage = level.stage;
    task_step(reverse);
    if (level.stage != stage || archive.page != CLOSED) return true;
    unsigned from = player.pos;
    int8_t from_x = level.offset_x, from_y = level.offset_y;
    if (!move_player(reverse, units)) return false;
    task_moved(units);
    if (level.stage != stage) {
        stride = 0;
        return true;
    }
    if (level.token && player.pos == level.token) {
        player.tokens |= level.token_kind;
        say(level.token_kind == DECODER ? "The Level Decoder. The floor draws itself around you."
                                        : "The Seeker. It leans toward what you need.");
        level.token = level.token_kind = 0;
    }
    if (level.stage == LIBRARY || level.stage == END || level.stage == FIREWALL) {
        prompt(true);
        return true;
    }
    if (level.stage == VOID) {
        // Nothing to find. Steps are not counted. The floor just goes on.
        recentre();
        return true;
    }
    if (level.stage == INTRO) {
        if (player.coffee == SPILLED && player.pos == DOOR) {
            player.coffee = ALTERED;
            // The far side of the break room has closed in.
            for (int y = 4; y <= 7; y++)
                level.map[AT(7, y)] = 1;
        }
        prompt(false);
        return true;
    }
    unsigned front = player.pos;
    if (front == level.hunter) {
        // Walking into it is the same as being caught. Stop short of it.
        player.pos = from;
        level.offset_x = from_x;
        level.offset_y = from_y;
        stride = 0;
        begin_rift(RIFT_GRAB);
        return true;
    }
    footstep();
    for (unsigned i = 0; i < player.lost; ++i) {
        if (level.shards[i] != front) continue;
        level.shards[i] = level.shards[--player.lost];
        level.shards[player.lost] = 0;
        if (!player.lost) {
            if (player.returns < 2) ++player.returns;
            stride = 0;
            enter(level.stage == RUN ? END : ZERO);
            return true;
        }
        say("For a moment, I remember.");
        break;
    }
    if (front == archive.trace) read_trace();
    if (forest()) take_page(front);
    recentre();
    stride += units;
    if (stride < 64) return true;
    stride -= 64;
    if (++player.steps >= level.budget) {
        // Freeze, then the glitch carries you to the next floor.
        stride = 0;
        begin_rift(RIFT_FRACTURE);
        return true;
    }
    // One warning per floor before the allowance runs out.
    if (player.steps == level.budget - level.budget / 4 && level.stage != RUN)
        say("The fluorescent hum grows louder.");
    return true;
}

void act(enum Action action) {
    if (level.stage == INTRO && player.coffee == SIGHTING) return;
    // Pages still answer mid-rift; the floor itself does not.
    if (library_action(action) || rifting()) return;
    if (level.stage == WON || (level.stage == VOID && action != LEFT && action != RIGHT)) return;
    if (level.stage == FIREWALL && firewall.open) {
        firewall_action(action);
        return;
    }
    switch (action) {
    case LEFT:
    case RIGHT:
        player.facing = (player.facing + (action == LEFT ? 31 : 1)) & 31;
        task_turned();
        prompt(false);
        return;
    case USE:
        if (level.stage == INTRO) interact();
        if (level.stage == LIBRARY && in_reach(TERMINAL))
            archive.page = archive.origin == ZERO ? RELEASE : CATALOG;
        else if (level.stage == END && in_reach(TERMINAL)) {
            archive.page = CIPHER;
            archive.index = 0;
        } else if (level.stage == END && in_reach(EXIT_DOOR))
            enter(FIREWALL);
        else if (level.stage == FIREWALL && in_reach(KEYPAD)) {
            if (firewall.unlocked)
                say("ACCESS GRANTED. The door is open.");
            else
                firewall.open = 1;
        }
        else if (level.stage == FIREWALL && in_reach(FIREWALL_DOOR)) {
            if (firewall.unlocked)
                begin_rift(RIFT_ESCAPE);
            else
                say("It will not open. The keypad blinks.");
        }
        else if (ordinary(level.stage))
            task_use();
        return;
    case BACK:
    case FORWARD:
        stride_on(action == BACK, 64);
        return;
    default:
        return;
    }
}
