#include <stddef.h>
#include <string.h>
#include "tasks.h"
#include "camera.h"
#include "events.h"
#include "library.h"
#include "firewall.h"

// Timers restart whenever a floor is entered or a game is resumed.
static unsigned cycle_ms, still_ms, aux_ms, turned, moved;

static unsigned family(void) { return level.task / VARIANTS; }
static unsigned variant(void) { return level.task % VARIANTS; }
static bool active(void) { return ordinary(level.stage) && level.progress != DONE; }

// Within two and a quarter tiles, in any direction.
static bool near(unsigned tile) {
    int x = (int)(tile % SIZE) * 128 + 64 - world_x(), y = (int)(tile / SIZE) * 128 + 64 - world_y();
    return x * x + y * y <= 288 * 288;
}

// ------------------------------------------------------------ placement
static bool spot_next_to(unsigned tile) {
    for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++)
            for (unsigned i = 0; i < SPOTS; i++)
                if (level.spot[i] && level.spot[i] == tile + dy * SIZE + dx) return true;
    return false;
}
static bool roomy(unsigned tile) {
    for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++)
            if (level.map[tile + dy * SIZE + dx]) return false;
    return !spot_next_to(tile);
}
// Solid objects never cut a route: either open on all sides or a dead end.
static bool safe(unsigned tile) {
    unsigned exits = 0;
    for (unsigned d = 0; d < 4; d++)
        exits += !level.map[tile + delta[d]];
    return (exits == 1 && !spot_next_to(tile)) || roomy(tile);
}
static bool walled(unsigned tile) {
    for (unsigned d = 0; d < 4; d++)
        if (level.map[tile + delta[d]]) return true;
    return false;
}
static uint8_t line_direction;
static bool line(unsigned tile) {
    for (uint8_t d = 0; d < 4; d++) {
        unsigned k = 1;
        while (k < 4 && !level.map[tile + k * delta[d]] && !taken(tile + k * delta[d]))
            ++k;
        if (k == 4) {
            line_direction = d;
            return true;
        }
    }
    return false;
}

static bool arrange(void) {
    unsigned v = variant();
    switch (family()) {
    case PULSE: {
        unsigned t = far_tile(6, line);
        if (!t) return false;
        line(t);
        for (unsigned k = 0; k < 4; k++)
            level.spot[k] = t + k * delta[line_direction];
        return true;
    }
    case STILL:
        // Facing the wall needs a wall beside the lamp.
        return (level.spot[0] = far_tile(8, v == 1 ? walled : NULL)) != 0;
    case SWITCHES:
        for (unsigned i = 0; i < 3; i++)
            if (!(level.spot[i] = far_tile(6, safe))) return false;
        return true;
    case CONSOLE:
        if (v == 3 && !(level.spot[1] = far_tile(6, safe))) return false;
        return (level.spot[0] = far_tile(8, safe)) != 0;
    case BLACKOUT:
        return true;
    case LONE_DOOR:
        if (!(level.spot[0] = far_tile(8, roomy))) return false;
        if (v == 2) level.spot[1] = level.spot[0] + delta[roll(4)];
        return true;
    default: // MIRROR, PHONE
        return (level.spot[0] = far_tile(8, safe)) != 0;
    }
}

bool task_choose(unsigned task) {
    memset(level.spot, 0, sizeof level.spot);
    level.progress = 0;
    level.task = task;
    if (arrange()) return true;
    memset(level.spot, 0, sizeof level.spot);
    return false;
}

// On endless floors the task's objects can fall out of view. A finished
// task's objects are simply gone. An unfinished one starts over elsewhere.
void task_relocate(bool scattered) {
    // The wood's pages keep their places in the world.
    if (level.task == FOREST_TASK) return;
    // A task that could not be placed last time tries again.
    if (!scattered && (level.progress == DONE || family() == BLACKOUT || level.spot[0])) return;
    if (level.progress == DONE) {
        memset(level.spot, 0, sizeof level.spot);
        return;
    }
    task_choose(level.task);
    task_reset_timers();
}

void task_setup(void) {
    for (unsigned attempt = 0; attempt < 12; attempt++)
        if (task_choose(roll(TASKS))) return;
    task_choose(BLACKOUT * VARIANTS + roll(VARIANTS));
}

const char *task_hint(void) {
    static const char *const hints[TASKS] = {
        "Three lights pulse. The first listens.",
        "Three lights pulse. The second answers.",
        "Three lights pulse. Wait for the last.",
        "Four lamps. Stand where light never is.",
        "A mirror waits. Look into it.",
        "The mirror speaks to the patient.",
        "Never face the mirror. Back into it.",
        "Look twice. Look away between.",
        "Under the red lamp, wait for a sign.",
        "Under the red lamp, face the wall.",
        "Under the red lamp, turn around twice.",
        "Count to twenty under the red lamp.",
        "Red, then gold, then green.",
        "Green wakes first. Red sleeps last.",
        "Gold, then blood, then grass.",
        "Leave red alone. Green, then gold.",
        "Answer the phone while it rings.",
        "Let it ring three times. Then answer.",
        "Lift the receiver when it is silent.",
        "Don't answer. Stay until it stops.",
        "A terminal is waiting for you.",
        "Wake the terminal. Stay beside it.",
        "Touch the terminal when its screen dies.",
        "Two terminals. Wake both together.",
        "When the lights die, stand still.",
        "When the lights die, walk.",
        "When the lights die, turn around.",
        "When the lights die, press ENTER.",
        "A door stands alone. Knock three times.",
        "A door stands alone. Wait for it.",
        "Knock where the red lamp can't see.",
        "Circle the lone door, then knock.",
    };
    if (level.task == FOREST_TASK) return active() ? "Eight pages, somewhere in the trees." : "";
    return active() ? hints[level.task] : "";
}

// ------------------------------------------------------------ outcomes
static void succeed(void) {
    level.progress = DONE;
    if (family() == CONSOLE) {
        archive.trace = far_tile(10, NULL);
        say("Something printed elsewhere.");
    } else
        read_trace();
}

unsigned pages_taken(void) {
    unsigned n = 0;
    for (unsigned i = 0; i < FOREST_PAGES; i++)
        n += (level.progress >> i) & 1;
    return n;
}

bool take_page(unsigned tile) {
    if (!active() || level.task != FOREST_TASK || !tile) return false;
    static const char *const scrawl[FOREST_PAGES] = {
        "Page 1 of 8. The trees were here first.",
        "Page 2 of 8. Don't count the trunks.",
        "Page 3 of 8. It is taller every time.",
        "Page 4 of 8. Keep it where you can see it.",
        "Page 5 of 8. The pages tell it where I am.",
        "Page 6 of 8. Nobody planted this wood.",
        "Page 7 of 8. I wrote these to remember.",
        "Page 8 of 8. Now it knows the way out too.",
    };
    for (unsigned i = 0; i < FOREST_PAGES; i++) {
        if (forest_page(i) != tile) continue;
        unsigned n = pages_taken();
        level.progress |= 1u << i;
        say(scrawl[n]);
        if (level.progress == DONE) succeed();
        return true;
    }
    return false;
}

static void closer(unsigned tile, unsigned *best, unsigned *far) {
    if (!tile) return;
    int x = (int)(tile % SIZE) - (int)(player.pos % SIZE), y = (int)(tile / SIZE) - (int)(player.pos / SIZE);
    unsigned d = x * x + y * y;
    if (d < *far) {
        *far = d;
        *best = tile;
    }
}

unsigned seeker_target(void) {
    if (level.stage == LIBRARY || level.stage == END) return level.token ? level.token : TERMINAL;
    if (level.stage == FIREWALL) return firewall.unlocked ? FIREWALL_DOOR : KEYPAD;
    if (!ordinary(level.stage) && level.stage != RUN) return 0;
    unsigned best = 0, far = ~0u;
    for (unsigned i = 0; i < player.lost && i < MAX_LOST - 1; i++)
        closer(level.shards[i], &best, &far);
    closer(archive.trace, &best, &far);
    closer(level.token, &best, &far);
    for (unsigned i = 0; i < FOREST_PAGES; i++)
        closer(forest_page(i), &best, &far);
    if (active() && level.task != FOREST_TASK)
        for (unsigned i = 0; i < SPOTS; i++)
            closer(level.spot[i], &best, &far);
    return best;
}

static int switch_at(void) {
    for (unsigned i = 0; i < 3; i++)
        if (in_reach(level.spot[i])) return i;
    return -1;
}

static void press_switch(unsigned which) {
    // Switch 0 is red, 1 gold, 2 green.
    static const uint8_t order[VARIANTS][4] = {{0, 1, 2, 9}, {2, 1, 0, 9}, {1, 0, 2, 9}, {2, 1, 9, 9}};
    const uint8_t *want = order[variant()];
    if (want[level.progress] == which) {
        if (want[++level.progress] == 9)
            succeed();
        else
            say("Click.");
    } else {
        level.progress = 0;
        say("The switches click back.");
    }
}

// Is the player on the far side of the lone door from its red lamp?
static bool behind_door(void) {
    int fx = (int)(level.spot[1] % SIZE) - (int)(level.spot[0] % SIZE);
    int fy = (int)(level.spot[1] / SIZE) - (int)(level.spot[0] / SIZE);
    int px = world_x() - ((int)(level.spot[0] % SIZE) * 128 + 64);
    int py = world_y() - ((int)(level.spot[0] / SIZE) * 128 + 64);
    return px * fx + py * fy < 0;
}

bool task_use(void) {
    if (!active()) return false;
    unsigned v = variant();
    switch (family()) {
    case MIRROR:
        if (!in_reach(level.spot[0])) return false;
        if (v == 0)
            succeed();
        else if (v == 3 && level.progress == 0) {
            level.progress = 1;
            say("My reflection is a moment late.");
        } else if (v == 3 && level.progress == 2)
            succeed();
        else
            say("Only my reflection.");
        return true;
    case SWITCHES: {
        int which = switch_at();
        if (which < 0) return false;
        press_switch(which);
        return true;
    }
    case PHONE:
        if (!in_reach(level.spot[0])) return false;
        // "Three times" counts whole rings heard, so the fourth ring, or the
        // silence after the third, are both the time to answer.
        if ((v == 0 && ringing()) || (v == 1 && level.progress >= 3) || (v == 2 && !ringing()))
            succeed();
        else {
            if (v == 1 || v == 3) level.progress = 0;
            say(ringing() ? "The line goes dead." : "Dial tone.");
        }
        return true;
    case CONSOLE: {
        unsigned which = in_reach(level.spot[0]) ? 0 : v == 3 && in_reach(level.spot[1]) ? 1 : 2;
        if (which == 2) return false;
        if (v == 0 || (v == 2 && !console_awake(0)))
            succeed();
        else if (v == 1) {
            level.progress = 1;
            still_ms = 0;
            say("The screen wakes. It is waiting.");
        } else if (v == 2)
            say("ACCESS DENIED");
        else {
            level.progress |= 1u << which;
            aux_ms = 0;
            if (level.progress == 3)
                succeed();
            else
                say("One screen wakes.");
        }
        return true;
    }
    case BLACKOUT:
        if (v != 3 || !lights_out()) return false;
        succeed();
        return true;
    case LONE_DOOR:
        if (!in_reach(level.spot[0])) return false;
        if (v == 0) {
            aux_ms = 0;
            if (++level.progress == 3)
                succeed();
            else
                say("Knock.");
        } else if ((v == 2 && behind_door()) || (v == 3 && level.progress == 15))
            succeed();
        else
            say(v == 1 ? "Locked." : "Nothing answers.");
        return true;
    default:
        return false;
    }
}

const char *task_prompt(void) {
    if (!active()) return NULL;
    switch (family()) {
    case MIRROR:
        return in_reach(level.spot[0]) ? "ENTER   Look into the mirror" : NULL;
    case SWITCHES:
        return switch_at() >= 0 ? "ENTER   Flip the switch" : NULL;
    case PHONE:
        return in_reach(level.spot[0]) ? "ENTER   Lift the receiver" : NULL;
    case CONSOLE:
        return in_reach(level.spot[0]) || (variant() == 3 && in_reach(level.spot[1])) ? "ENTER   Use the terminal"
                                                                                      : NULL;
    case LONE_DOOR:
        return in_reach(level.spot[0]) ? "ENTER   Knock" : NULL;
    default:
        return NULL;
    }
}

void task_turned(void) {
    if (!active()) return;
    if ((family() == STILL && player.pos == level.spot[0]) || (family() == BLACKOUT && lights_out())) ++turned;
}

// Backing into the mirror: it sits close behind the player.
void task_step(bool reverse) {
    if (!active() || family() != MIRROR || variant() != 2 || !reverse) return;
    int x = (int)(level.spot[0] % SIZE) * 128 + 64 - world_x();
    int y = (int)(level.spot[0] / SIZE) * 128 + 64 - world_y();
    int z, side;
    view(x, y, &z, &side);
    if (z < 0 && side <= -z && side >= z && x * x + y * y <= 224 * 224) succeed();
}

void task_moved(unsigned units) {
    if (active() && family() == BLACKOUT && lights_out()) moved += units;
}

void task_reset_timers(void) { cycle_ms = still_ms = aux_ms = turned = moved = 0; }

// ------------------------------------------------------------ time
static bool wall_ahead(void) {
    unsigned d = ((player.facing + 4) / 8) & 3;
    return level.map[player.pos + delta[d]];
}

bool task_tick(unsigned ms, bool input) {
    still_ms = input ? 0 : still_ms + ms;
    if (!active()) return false;
    unsigned v = variant(), before = cycle_ms;
    bool refresh = false;
    switch (family()) {
    case PULSE: {
        cycle_ms = (cycle_ms + ms) % 4000;
        unsigned phase = cycle_ms / 1000;
        refresh = phase != before / 1000;
        if (player.pos == level.spot[v] && phase == (v < 3 ? v : 3)) succeed();
        break;
    }
    case MIRROR:
        if (v == 1 && in_reach(level.spot[0]) && still_ms >= 5000) succeed();
        if (v == 3 && level.progress == 1 && !visible(level.spot[0])) level.progress = 2;
        break;
    case STILL: {
        bool on = player.pos == level.spot[0];
        if (!on) turned = 0;
        static const uint16_t wait[] = {6000, 4000, 0, 20000};
        if (on && (v == 2 ? turned >= 32 : still_ms >= wait[v] && (v != 1 || wall_ahead()))) succeed();
        break;
    }
    case PHONE: {
        cycle_ms = (cycle_ms + ms) % 14000;
        bool start = cycle_ms < before, stop = before < 4000 && cycle_ms >= 4000;
        int x = (int)(level.spot[0] % SIZE) - (int)(player.pos % SIZE);
        int y = (int)(level.spot[0] / SIZE) - (int)(player.pos / SIZE);
        bool earshot = x * x + y * y <= 144;
        if (start && earshot && !*notice()) say("A phone is ringing.");
        if (v == 1 && stop && earshot && level.progress < 3) ++level.progress;
        if (v == 3) {
            if (start) level.progress = near(level.spot[0]);
            if (ringing() && !near(level.spot[0])) level.progress = 0;
            if (stop && level.progress == 1) succeed();
        }
        refresh = ringing() && cycle_ms / 150 != before / 150 && visible(level.spot[0]);
        refresh |= start || stop;
        break;
    }
    case CONSOLE:
        cycle_ms = (cycle_ms + ms) % 5000;
        if (v == 1 && level.progress == 1 && near(level.spot[0]) && still_ms >= 6000) succeed();
        if (v == 2) refresh = (before < 3000) != (cycle_ms < 3000);
        if (v == 3 && level.progress && (aux_ms += ms) > 20000) {
            level.progress = 0;
            say("The screens go dark.");
            refresh = true;
        }
        break;
    case BLACKOUT: {
        bool was = lights_out();
        cycle_ms = (cycle_ms + ms) % 16000;
        bool now = lights_out();
        if (now && !was) {
            level.progress = 1;
            moved = turned = 0;
        }
        if (now && v == 0 && input) level.progress = 0;
        if ((v == 1 && moved >= 128) || (v == 2 && turned >= 12)) succeed();
        if (was && !now && active()) {
            if (v == 0 && level.progress == 1)
                succeed();
            else
                level.progress = 0;
        }
        refresh = was != now;
        break;
    }
    case LONE_DOOR:
        if (v == 0 && level.progress && (aux_ms += ms) > 4000) level.progress = 0;
        if (v == 1 && in_reach(level.spot[0]) && still_ms >= 8000) succeed();
        if (v == 3 && near(level.spot[0])) {
            int x = world_x() - ((int)(level.spot[0] % SIZE) * 128 + 64);
            int y = world_y() - ((int)(level.spot[0] / SIZE) * 128 + 64);
            int ax = x < 0 ? -x : x, ay = y < 0 ? -y : y;
            unsigned side = ay >= ax ? (y < 0 ? 0 : 2) : (x < 0 ? 3 : 1);
            level.progress |= 1u << side;
        }
        break;
    }
    // A finished task may have opened a page or changed the floor.
    return refresh || !active();
}

// ------------------------------------------------------------ appearance
enum Lamp lamp_state(unsigned tile) {
    if (level.stage == FIREWALL) {
        for (unsigned i = 0; i < FIREWALL_LAMPS; i++)
            if (firewall_lamp[i] == tile) return (firewall.lamps >> i) & 1 ? LAMP_NORMAL : LAMP_OFF;
        return LAMP_NONE;
    }
    if (!ordinary(level.stage)) return LAMP_NORMAL;
    if (lights_out()) return LAMP_OFF;
    if (!active()) return LAMP_NORMAL;
    switch (family()) {
    case PULSE:
        for (unsigned k = 0; k < 4; k++)
            if (level.spot[k] == tile) return k < 3 && cycle_ms / 1000 == k ? LAMP_PULSE : LAMP_OFF;
        break;
    case STILL:
        if (tile == level.spot[0]) return LAMP_RED;
        break;
    case LONE_DOOR:
        if (variant() == 2 && tile == level.spot[1]) return LAMP_RED;
        break;
    }
    return LAMP_NORMAL;
}

bool lights_out(void) { return active() && family() == BLACKOUT && cycle_ms >= 13000; }
bool ringing(void) { return active() && family() == PHONE && cycle_ms < 4000; }

bool console_awake(unsigned index) {
    if (!active()) return true;
    switch (variant()) {
    case 1:
        return level.progress;
    case 2:
        return cycle_ms < 3000;
    case 3:
        return (level.progress >> index) & 1;
    default:
        return true;
    }
}

bool spot_console(unsigned index) {
    return ordinary(level.stage) && family() == CONSOLE && level.spot[index] && (index == 0 || variant() == 3);
}

unsigned spot_sprite(unsigned index) {
    if (!ordinary(level.stage) || !level.spot[index]) return 0;
    switch (family()) {
    case MIRROR:
        return index ? 0 : S_MIRROR;
    case SWITCHES:
        return index < 3 ? S_SWITCH_RED + index : 0;
    case PHONE:
        return index ? 0 : S_PHONE;
    case LONE_DOOR:
        return index ? 0 : S_DOOR;
    default:
        return 0;
    }
}

bool solid_spot(unsigned tile) {
    if (level.stage == RUN) return tile && run_prop(tile);
    if (!ordinary(level.stage) || !tile) return false;
    for (unsigned i = 0; i < SPOTS; i++)
        if (level.spot[i] == tile && (spot_sprite(i) || spot_console(i))) return true;
    return false;
}
