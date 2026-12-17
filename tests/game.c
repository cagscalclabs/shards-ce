#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "events.h"
#include "entities.h"
#include "library.h"
#include "firewall.h"
#include "tasks.h"
#include "camera.h"
#include "events.h"

// Every walkable tile is reachable, also with freestanding objects in place,
// and placements never collide.
static unsigned check_map(void) {
    unsigned queue[CELLS], end = 1;
    bool seen[CELLS] = {0};
    seen[player.pos] = true;
    queue[0] = player.pos;
    for (unsigned i = 0; i < end; i++) {
        unsigned p = queue[i];
        assert(p % SIZE && p % SIZE < SIZE - 1 && p >= SIZE && p < CELLS - SIZE);
        for (unsigned j = 0; j < 4; j++) {
            unsigned n = p + delta[j];
            bool object = solid_spot(n) || ((level.stage == LIBRARY || level.stage == END) && n == TERMINAL);
            if (!level.map[n] && !seen[n] && !object) {
                queue[end++] = n;
                seen[n] = true;
            }
        }
    }
    for (unsigned i = 0; i < CELLS; i++) {
        bool object = solid_spot(i) || ((level.stage == LIBRARY || level.stage == END) && i == TERMINAL);
        // Endless floors may hold pockets that connect beyond the window.
        assert(level.endless ? !seen[i] || (!level.map[i] && !object) : seen[i] == (!level.map[i] && !object));
    }
    if (level.stage == END) {
        assert(seen[EXIT_DOOR + SIZE] && level.map[EXIT_DOOR] && seen[TERMINAL + SIZE]);
        return end;
    }
    if (level.stage == FIREWALL) {
        assert(seen[KEYPAD + SIZE] && level.map[KEYPAD] && level.map[FIREWALL_DOOR]);
        for (unsigned i = 0; i < FIREWALL_LAMPS; i++)
            assert(seen[firewall_lamp[i]]);
        return end;
    }
    if (level.stage == LIBRARY) {
        assert(seen[TERMINAL + SIZE]);
        return end;
    }
    assert(level.endless || end >= 200);
    if (level.endless) {
        for (unsigned i = 0; i < SIZE; i++)
            assert(level.map[i] == FOG && level.map[CELLS - 1 - i] == FOG && level.map[i * SIZE] == FOG &&
                   level.map[i * SIZE + SIZE - 1] == FOG);
        unsigned x = player.pos % SIZE, y = player.pos / SIZE;
        assert(x >= MARGIN && x < SIZE - MARGIN && y >= MARGIN && y < SIZE - MARGIN);
        // Fog is only ever the ring: inside it, every tile is world.
        for (unsigned j = SIZE + 1; j < CELLS - SIZE - 1; j++)
            assert(j % SIZE == 0 || j % SIZE == SIZE - 1 || level.map[j] <= 1);
    }
    if (level.hunter) assert(!level.map[level.hunter] && level.hunter != player.pos);
    if (level.hunter && !level.endless) assert(seen[level.hunter]);
    for (unsigned i = 0; level.stage != VOID && i < player.lost; i++) {
        unsigned p = level.shards[i];
        assert(p && !level.map[p] && p != level.hunter && p != player.pos);
        if (!level.endless) assert(seen[p]);
        seen[p] = false;
    }
    for (unsigned i = 0; i < SPOTS; i++)
        if (level.spot[i]) assert(!level.map[level.spot[i]]);
    return end;
}

// Stand on a free tile beside the target, facing it.
static void face(unsigned tile) {
    for (unsigned d = 0; d < 4; d++) {
        unsigned from = tile - delta[d];
        if (level.map[from] || solid_spot(from)) continue;
        player.pos = from;
        player.facing = d * EAST;
        level.offset_x = level.offset_y = 0;
        return;
    }
    assert(false);
}

static void stand(unsigned tile) {
    player.pos = tile;
    level.offset_x = level.offset_y = 0;
}

// Fracture onto an ordinary floor: the Library's odds are nil this once.
static void floor_fracture(void) {
    player.drift = 0;
    fracture();
}

// Let a rift between floors play out.
// Photosensitive safety: a light that changes must hold each state at least
// FLASH_HOLD ms. Feed it a sample every step of ms.
struct Hold {
    int last;
    unsigned since, changes;
    const char *name;
};
static void hold(struct Hold *h, int value, unsigned ms) {
    h->since += ms;
    if (h->last == value) return;
    // The first state was already under way when watching began.
    if (h->last != -1 && h->changes++) {
        if (h->since < FLASH_HOLD) fprintf(stderr, "%s: %d -> %d after %u ms\n", h->name, h->last, value, h->since);
        assert(h->since >= FLASH_HOLD);
    }
    h->last = value;
    h->since = 0;
}

static void finish_rift(void) {
    for (unsigned t = 0; rifting() && t < 10000; t += 100)
        advance_time(100, false);
    assert(!rifting());
}

static void wait(unsigned ms) {
    for (; ms >= 100; ms -= 100)
        advance_time(100, false);
    if (ms) advance_time(ms, false);
}

static void repeat(enum Action key, unsigned n) {
    while (n--)
        act(key);
}

static bool solved(void) { return level.progress == DONE; }

static void collect(void) {
    for (unsigned i = 0; i < 4; ++i) {
        player.pos = level.shards[0] - delta[i];
        if (level.map[player.pos] || solid_spot(player.pos)) continue;
        player.facing = i * 8;
        // Just short of the edge we walk across, so one step enters the shard.
        level.offset_x = level.offset_y = i == 1 || i == 2 ? 1 : -1;
        act(FORWARD);
        return;
    }
    assert(false);
}

static void use_terminal(void) {
    assert(level.stage == LIBRARY && !level.hunter && archive.page == CLOSED);
    check_map();
    act(USE);
    assert(archive.page == CLOSED);
    for (int i = 0; i < 7; i++)
        act(FORWARD);
    act(USE);
}

// ------------------------------------------------------------ tasks
static void solve(unsigned task) {
    unsigned v = task % VARIANTS;
    const uint16_t *spot = level.spot;
    switch (task / VARIANTS) {
    case PULSE:
        // The wrong lamp never answers.
        stand(spot[(v + 1) % 4]);
        wait(4200);
        assert(!solved());
        stand(spot[v]);
        wait(4200);
        break;
    case MIRROR:
        if (v == 2) {
            face(spot[0]);
            act(USE);
            assert(!solved());
            player.facing = (player.facing + 16) & 31;
            act(BACK);
        } else {
            face(spot[0]);
            if (v == 1) {
                // Looking is not enough. Waiting is.
                act(USE);
                assert(!solved());
                wait(4900);
                assert(!solved());
                wait(200);
                break;
            }
            act(USE);
            if (v == 3) {
                assert(!solved() && level.progress == 1);
                act(USE);
                assert(!solved());
                player.facing = (player.facing + 16) & 31;
                wait(100);
                face(spot[0]);
                act(USE);
            }
        }
        break;
    case STILL:
        stand(spot[0]);
        if (v == 1) {
            // Facing open floor does not count.
            for (unsigned d = 0; d < 4; d++)
                if (!level.map[spot[0] + delta[d]]) player.facing = d * EAST;
            wait(4100);
            assert(!solved());
            for (unsigned d = 0; d < 4; d++)
                if (level.map[spot[0] + delta[d]]) player.facing = d * EAST;
            wait(4100);
        } else if (v == 2) {
            repeat(RIGHT, 31);
            wait(10);
            assert(!solved());
            act(RIGHT);
            wait(10);
        } else {
            wait(v == 0 ? 5800 : 19800);
            assert(!solved());
            wait(400);
        }
        break;
    case SWITCHES: {
        static const uint8_t order[VARIANTS][3] = {{0, 1, 2}, {2, 1, 0}, {1, 0, 2}, {2, 1, 9}};
        // A wrong first switch resets the sequence.
        face(spot[order[v][1]]);
        act(USE);
        assert(level.progress == 0);
        for (unsigned i = 0; i < 3 && order[v][i] != 9; i++) {
            assert(!solved());
            face(spot[order[v][i]]);
            act(USE);
        }
        break;
    }
    case PHONE:
        face(spot[0]);
        if (v == 0) {
            wait(500);
            act(USE);
        } else if (v == 1) {
            // Answering early hangs up and the count starts over.
            wait(1000);
            act(USE);
            assert(!solved() && level.progress == 0);
            for (unsigned t = 0; t < 40000 && level.progress < 2; t += 100)
                wait(100);
            assert(level.progress == 2 && !ringing());
            act(USE);
            assert(!solved() && level.progress == 0);
            // Three whole rings, then answer once the fourth begins.
            for (unsigned t = 0; t < 60000 && level.progress < 3; t += 100)
                wait(100);
            assert(level.progress == 3 && !ringing());
            for (unsigned t = 0; t < 15000 && !ringing(); t += 100)
                wait(100);
            assert(ringing());
            // (The silence straight after the third passes the same count.)
            act(USE);
        } else if (v == 2) {
            wait(500);
            act(USE);
            assert(!solved());
            wait(4600);
            act(USE);
        } else {
            wait(14000 + 3000);
            assert(!solved());
            wait(1100);
        }
        break;
    case CONSOLE:
        face(spot[0]);
        if (v == 2) {
            wait(1000);
            act(USE);
            assert(!solved());
            wait(2100);
        }
        act(USE);
        if (v == 1) {
            assert(!solved());
            wait(6100);
        }
        if (v == 3) {
            assert(!solved());
            face(spot[1]);
            act(USE);
        }
        // The clue is printed elsewhere on the floor. Walk onto it.
        assert(solved() && archive.trace && archive.page == CLOSED);
        face(archive.trace);
        repeat(FORWARD, 2);
        break;
    case BLACKOUT:
        if (v == 3) {
            wait(1000);
            act(USE);
            assert(!solved());
        }
        wait(13100 - (v == 3 ? 1000 : 0));
        assert(lights_out() && light_loss() == 4);
        if (v == 0) {
            wait(3000);
        } else if (v == 1) {
            // Walk along the longest open line.
            unsigned best = 0;
            for (unsigned d = 0; d < 4; d++) {
                unsigned run = 0;
                for (unsigned c = player.pos + delta[d]; !level.map[c] && !solid_spot(c); c += delta[d])
                    ++run;
                if (run > best) {
                    best = run;
                    player.facing = d * EAST;
                }
            }
            assert(best >= 2);
            act(FORWARD);
            wait(10);
            assert(!solved());
            act(FORWARD);
            wait(10);
        } else if (v == 2) {
            repeat(RIGHT, 12);
            wait(10);
        } else
            act(USE);
        break;
    case LONE_DOOR:
        if (v == 0) {
            face(spot[0]);
            act(USE);
            act(USE);
            wait(4100);
            act(USE);
            assert(!solved());
            act(USE);
            act(USE);
        } else if (v == 1) {
            face(spot[0]);
            wait(7900);
            assert(!solved());
            wait(200);
        } else if (v == 2) {
            // From the lamp's side nothing answers. From behind, it does.
            int front = (int)spot[1] - (int)spot[0];
            unsigned from = spot[0] - front;
            for (unsigned d = 0; d < 4; d++)
                if ((int)delta[d] == front) player.facing = d * EAST;
            stand(from);
            act(USE);
            assert(solved());
            break;
        } else {
            face(spot[0]);
            act(USE);
            assert(!solved());
            for (unsigned d = 0; d < 4; d++) {
                stand(spot[0] + delta[d]);
                wait(10);
            }
            face(spot[0]);
            act(USE);
        }
        break;
    }
}

static void task_tests(void) {
    for (unsigned task = 0; task < TASKS; task++) {
        bool placed = false;
        for (unsigned seed = 400 + task; !placed; seed += 97) {
            new_game(seed);
            player.lost = 1;
            do
                enter(FIRST + task % 16);
            while (forest());
            level.hunter = 0;
            placed = task_choose(task);
        }
        check_map();
        assert(*task_hint() && !solved());
        solve(task);
        assert(solved() && archive.page == READING && archive.count == 1 && !archive.trace);
        assert(!*task_hint() && !lights_out() && !ringing());
        // The clue page closes; the Library is not reached from here.
        act(USE);
        assert(level.stage == FIRST + task % 16 && archive.page == CLOSED);
    }
    // Every floor can host every family somewhere, and generation varies.
    unsigned layouts = 0, threats = 0, tasks = 0, woods = 0;
    for (unsigned seed = 1; seed <= 640; seed++) {
        new_game(seed);
        player.lost = 1 + seed % 7;
        enter(FIRST + seed % 16);
        check_map();
        if (forest()) {
            // Now and then, and only ever with its own task and watcher.
            assert(level.task == FOREST_TASK && level.threat == OBSERVER && level.budget == FOREST_BUDGET);
            ++woods;
            continue;
        }
        layouts |= 1u << level.layout;
        threats |= 1u << level.threat;
        tasks |= 1u << (level.task / VARIANTS);
    }
    assert(layouts == (1u << LAYOUTS) - 1 && threats == 15 && tasks == (1u << FAMILIES) - 1);
    assert(woods >= 20 && woods <= 70);
}

// ------------------------------------------------------------ library
static void library_tests(void) {
    new_game(170);
    assert(!archive.trace);
    enter(ZERO);
    assert(!archive.trace);
    for (unsigned lost = 1; lost <= 7; ++lost) {
        player.lost = lost;
        assert(truth_sixths() == 7 - lost);
        unsigned correct = 0;
        for (unsigned j = 0; j < 6000; ++j) {
            read_trace();
            correct += truthful(archive.log[archive.index]);
        }
        int diff = (int)correct - 1000 * (7 - (int)lost);
        assert(diff > -160 && diff < 160);
        if (lost == 1 || lost == 7) assert(diff == 0);
    }
    assert(archive.count == CLUES);
    // A clue page only closes. Nothing leads to the Library from a floor.
    new_game(77);
    player.lost = 1;
    enter(FIRST);
    level.progress = DONE;
    read_trace();
    assert(archive.page == READING && archive.count == 1);
    act(USE);
    assert(level.stage == FIRST && archive.page == CLOSED);
    act(USE);
    assert(level.stage == FIRST && archive.page == CLOSED);
    // Between floors it comes on its own: a tenth likelier each time, and
    // back to a tenth after a visit. Never more than ten floors apart.
    unsigned gaps[11] = {0}, gap = 0;
    for (unsigned i = 0; i < 6000; i++) {
        ++gap;
        if (!drifted()) continue;
        assert(gap <= 10 && player.drift == 1);
        ++gaps[gap];
        gap = 0;
    }
    assert(gaps[1] > 40 && gaps[3] > gaps[1] && gaps[10] < gaps[4]);
    // Arriving that way: the terminal, a token on the way to it, and the
    // newest clue ready to judge.
    player.drift = 10;
    fracture();
    assert(level.stage == LIBRARY && archive.origin == DRIFT && player.drift == 1 && player.lost == 2);
    assert(!strcmp(notice(), "The Library. Consult the terminal in the center."));
    assert(level.token == AT(15, 17) && level.token_kind && !player.tokens);
    uint8_t kind = level.token_kind;
    use_terminal();
    assert(player.tokens == kind && !level.token && archive.page == CATALOG && archive.topic == VERIFY);
    assert(!advance_time(60000, false));
    unsigned walked = player.steps;
    act(FORWARD);
    act(USE);
    assert(archive.page == RESPONSE && player.steps == walked + LOOKUP_COST);
    act(USE);
    act(FORWARD);
    act(USE);
    assert(player.steps == walked + 2 * LOOKUP_COST && player.lost == 2);
    act(USE);
    act(BACK);
    act(BACK);
    assert(archive.topic == VERIFY);
    player.seed = 2; // next xorshift byte is 66, no fracture
    act(USE);
    assert(!archive.broken && !strcmp(entry_text(), "TRUE"));
    assert(player.steps == walked + 2 * LOOKUP_COST + VERIFY_COST && archive.verified[archive.log[0]]);
    act(USE);
    player.seed = 1; // next byte is 33, triggers the risk
    act(USE);
    // Broken: straight onto a new floor, never the Library again.
    assert(archive.broken && player.lost == 3 && ordinary(level.stage) && !strcmp(entry_text(), "TRUE"));
    act(USE);
    assert(archive.page == CLOSED);
    // Spending the last step breaks it too.
    player.drift = 10;
    fracture();
    assert(level.stage == LIBRARY && player.lost == 4);
    assert(level.token_kind == (TOKENS & ~kind));
    use_terminal();
    assert(player.tokens == TOKENS);
    player.steps = level.budget - VERIFY_COST;
    player.seed = 2;
    act(USE);
    assert(archive.broken && player.lost == 5);
    act(USE);
    // Leaving: through the glitch onto another floor, charges and all.
    player.drift = 10;
    fracture();
    assert(level.stage == LIBRARY && !level.token);
    use_terminal();
    act(FORWARD);
    act(USE);
    act(USE);
    unsigned charges = player.steps;
    act(FORWARD);
    act(FORWARD);
    assert(archive.topic == LEAVE);
    act(USE);
    assert(archive.page == CLOSED && rift() == RIFT_PASSAGE);
    finish_rift();
    assert(ordinary(level.stage) && player.steps == charges && player.lost == 6);
    assert(!strcmp(notice(), floor_name(level.stage)));
    // Into the Void from the Library.
    player.lost = 7;
    read_trace();
    act(USE);
    arrive_library();
    use_terminal();
    player.steps = level.budget - 1;
    player.seed = 1;
    act(USE);
    assert(level.stage == VOID && player.lost == 8 && !archive.trace);
    assert(archive.page == RESPONSE && !strcmp(entry_text(), "FALSE"));
    act(USE);
    assert(archive.page == CLOSED);
}

// ------------------------------------------------------------ the ending
static void decrypt(const char *in, const char *key, char *out) {
    static const char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
    unsigned k = 0;
    for (; *in; in++, out++) {
        const char *s = strchr(alphabet, *in);
        *out = s ? alphabet[(s - alphabet + 36 - (key[k++ & 3] - 'A')) % 36] : *in;
    }
    *out = 0;
}

static void open_keypad(void) {
    stand(KEYPAD + SIZE);
    player.facing = 0;
    act(USE);
    assert(firewall.open);
}

static void enter_code(const uint8_t *digits) {
    for (unsigned i = 0; i < CODE_DIGITS; i++) {
        repeat(FORWARD, (digits[i] + 10 - firewall.entry[i]) % 10);
        act(RIGHT);
    }
    assert(!memcmp(firewall.entry, digits, CODE_DIGITS) && firewall.cursor == 0);
    act(USE);
}

static void ending_tests(void) {
    char cipher[CIPHER_LENGTH], plain[CIPHER_LENGTH], read[CIPHER_LENGTH];
    new_game(123);
    firewall.key = 0;
    memcpy(firewall.code, (uint8_t[]){1, 2, 3, 4}, 4);
    ciphertext(cipher);
    assert(!strcmp(cipher, "F8VO LC JC6O"));
    for (unsigned seed = 1; seed <= 200; seed++) {
        new_game(seed);
        ciphertext(cipher);
        plaintext(plain);
        assert(!strncmp(plain, "CODE IS ", 8) && strcmp(cipher, plain));
        decrypt(cipher, cipher_key(true), read);
        assert(!strcmp(read, plain));
        decrypt(cipher, cipher_key(false), read);
        assert(strcmp(read, plain));
        assert(strstr(trace_text(5), cipher_key(true)) && strstr(trace_text(5 + CLUE_PAIRS), cipher_key(false)));
        assert(truthful(5) && !truthful(5 + CLUE_PAIRS));
    }

    // The End: a terminal with the message and every clue, then a door.
    new_game(123);
    enter(END);
    check_map();
    assert(strstr(notice(), "terminal"));
    stand(TERMINAL + SIZE);
    player.facing = 0;
    act(USE);
    assert(archive.page == CIPHER && archive.index == 0);
    assert(advance_time(150, false));
    act(BACK);
    assert(archive.index == 0);
    act(USE);
    assert(archive.page == CLOSED);
    stand(EXIT_DOOR + SIZE);
    act(USE);
    assert(level.stage == FIREWALL && firewall.lamps == 7 && !firewall.open);
    check_map();
    assert(light_loss() == 0);

    // Three wrong codes. The lamp furthest from the keypad dies first.
    uint8_t wrong[CODE_DIGITS];
    memcpy(wrong, firewall.code, CODE_DIGITS);
    wrong[3] = (wrong[3] + 1) % 10;
    open_keypad();
    act(SECOND);
    assert(!firewall.open && level.stage == FIREWALL);
    stand(FIREWALL_DOOR + SIZE);
    act(USE);
    assert(!firewall.open && strstr(notice(), "keypad"));
    open_keypad();
    enter_code(wrong);
    assert(level.stage == FIREWALL && firewall.lamps == 3 && !firewall.open && light_loss() == 1);
    open_keypad();
    act(USE);
    assert(firewall.lamps == 1 && strstr(notice(), "One light"));
    open_keypad();
    act(USE);
    assert(level.stage == VOID);

    // The right code goes home.
    new_game(321);
    enter(FIREWALL);
    open_keypad();
    enter_code(firewall.code);
    // The code unlocks the door; walking through it is the way home.
    assert(level.stage == FIREWALL && firewall.unlocked && !firewall.open && strstr(notice(), "GRANTED"));
    act(USE);
    assert(!firewall.open && strstr(notice(), "open"));
    stand(FIREWALL_DOOR + SIZE);
    player.facing = 0;
    act(USE);
    assert(rifting() && level.stage == FIREWALL);
    for (unsigned t = 0; level.stage == FIREWALL && t < 3000; t += 100)
        advance_time(100, false);
    assert(level.stage == WON && player.coffee == FULL && rifting());
    assert(!strcmp(notice(), "Am I back? The coffee is still warm."));
    finish_rift();
}

void storage_tests(void);
void material_tests(void);

static void threat_tests(void) {
    new_game(2026);
    for (int i = 0; i < 4; i++) {
        player.lost = 1;
        enter(FIRST + i);
        level.threat = i;
        // A straight corridor, looking along it.
        memset(level.map, 1, CELLS);
        for (unsigned x = 3; x <= 20; x++)
            level.map[AT(x, 5)] = 0;
        stand(AT(5, 5));
        player.facing = EAST;
        assert((int)threat() == i);
        unsigned slow = pursuit_interval();
        player.lost = 6;
        assert(pursuit_interval() < slow);
        level.hunter = player.pos + 2;
        if (threat() == OBSERVER) {
            assert(!hunter_moves(3000));
            level.map[player.pos + 1] = 1;
            assert(hunter_moves(3000));
            level.map[player.pos + 1] = 0;
            for (int j = 0; j < 4; j++)
                act(RIGHT);
            assert(hunter_moves(3000));
        } else if (threat() == LISTENER) {
            assert(!hunter_moves(3000));
            assert(hunter_moves(1500));
            player.lost = 1;
            assert(!hunter_moves(1500));
            footstep();
            advance_time(900, false);
            assert(level.hunter == player.pos + 1);
        } else if (threat() == MIMIC) {
            level.hunter = player.pos + 6;
            assert(hunter_moves(3000));
            player.lost = 1;
            assert(!hunter_moves(3000));
        } else
            assert(hunter_moves(3000));
    }
    player.lost = 6;
    enter(FIRST);
    level.hunter = 0;
    archive.trace = player.pos + delta[player.facing / EAST];
    player.steps = level.budget - 1;
    act(FORWARD);
    // The clue is read first; the floor holds still until the page closes.
    assert(archive.page == READING && level.stage == FIRST && rifting());
    unsigned held = player.pos;
    act(FORWARD);
    assert(player.pos == held);
    act(USE);
    assert(archive.page == CLOSED && rifting() && rift_cover() == 0);
    act(FORWARD);
    assert(player.pos == held && level.stage == FIRST);
    // The lines build to cover everything; the floor changes behind them.
    bool covered = false;
    for (unsigned t = 0; level.stage == FIRST && t < 5000; t += 100) {
        advance_time(100, false);
        covered |= rift_cover() >= 250;
    }
    assert(covered && level.stage == RUN && rift_cover() >= 240);
    finish_rift();
    assert(level.stage == RUN && player.lost == 7 && !archive.trace);
    // The chaser starts well back and waits: standing still, facing away,
    // nothing comes.
    assert(level.hunter == AT(2, 3) && player.pos == AT(16, 3) && player.facing == EAST);
    for (unsigned t = 0; t < 10000; t += 100) {
        advance_time(100, false);
        assert(level.stage == RUN && level.hunter == AT(2, 3) && !level.progress);
    }
    // Turn to look at it, and it comes.
    for (unsigned i = 0; i < 16; i++)
        act(RIGHT);
    assert(can_see_hunter());
    advance_time(100, false);
    assert(level.progress);
    // Caught: the lines run red, and the last shard is gone.
    for (unsigned t = 0; level.stage == RUN && !rifting() && t < 8000; t += 100)
        advance_time(100, false);
    assert(rift() == RIFT_GRAB && level.stage == RUN);
    for (unsigned t = 0; level.stage == RUN && t < 3000; t += 100)
        advance_time(100, false);
    assert(level.stage == VOID && !rifting());
    // Running wakes it too: four tiles from the start.
    new_game(22);
    player.lost = 6;
    floor_fracture();
    level.world = 0; // No furniture in the way for this one.
    for (unsigned i = 0; i < RUN_WAKE_STEPS - 1; i++) {
        assert(stride_on(false, 64));
        advance_time(100, false);
        assert(!level.progress && level.hunter == AT(2, 3));
    }
    assert(stride_on(false, 64));
    advance_time(100, false);
    assert(level.progress);
    // The hallway: three wide, glitching doors at both ends, and furniture
    // woven across it, one piece per cross-section, never every lane.
    for (unsigned seed = 1; seed <= 40; seed++) {
        new_game(seed);
        player.lost = 6;
        floor_fracture();
        assert(level.stage == RUN && level.map[RUN_START_DOOR] && level.map[RUN_END_DOOR]);
        assert(!level.map[RUN_START_DOOR + 1] && !level.map[RUN_END_DOOR + 1]);
        const uint16_t *props;
        assert(run_props(&props) == RUN_PROPS);
        unsigned lanes = 0;
        for (unsigned k = 0; k < RUN_PROPS; k++) {
            unsigned t = props[k];
            assert(!level.map[t] && solid_spot(t) && t != player.pos && t != level.hunter);
            for (unsigned i = 0; i < 7; i++)
                assert(level.shards[i] != t);
            // Neighbours along the route sit in different lanes, mostly.
            unsigned lane = k < 2 ? t / SIZE - 2 : k < 4 ? t % SIZE - 27 : t / SIZE - 15;
            assert(lane < 3);
            lanes |= 1u << lane;
            for (unsigned j = 0; j < k; j++) {
                int dx = (int)(props[j] % SIZE) - (int)(t % SIZE), dy = (int)(props[j] / SIZE) - (int)(t / SIZE);
                assert(dx * dx + dy * dy >= 9);
            }
        }
        assert(lanes != 1 && lanes != 2 && lanes != 4);
        // Every shard, and so the far door, can still be reached.
        unsigned queue[CELLS], end = 1;
        bool seen[CELLS] = {0};
        queue[0] = player.pos;
        seen[player.pos] = true;
        for (unsigned i = 0; i < end; i++)
            for (unsigned d = 0; d < 4; d++) {
                unsigned n = queue[i] + delta[d];
                if (!level.map[n] && !seen[n] && !solid_spot(n)) {
                    seen[n] = true;
                    queue[end++] = n;
                }
            }
        for (unsigned i = 0; i < 7; i++)
            assert(seen[level.shards[i]]);
    }
    new_game(21);
    player.lost = 6;
    floor_fracture();
    // Walk the centre of the hall, passing through the furniture (tested
    // above): the world's seed of zero builds none.
    level.world = 0;
    const int lengths[] = {12, 13, 25};
    for (int leg = 0; leg < 3; leg++) {
        if (leg) {
            for (int j = 0; j < 8; j++) {
                act(RIGHT);
                advance_time(110, true);
            }
        }
        for (int i = 0; i < lengths[leg] * 2; i++) {
            advance_time(110, true);
            act(FORWARD);
        }
    }
    assert(level.stage == END && !player.lost && !level.hunter);
}

// Endless floors: the window slides, the world stays put.
static unsigned open_near_edge(int dx, int dy) {
    for (unsigned y = 1; y < SIZE - 1; y++)
        for (unsigned x = 1; x < SIZE - 1; x++) {
            bool fits_x = dx < 0 ? x < MARGIN : dx > 0 ? x >= SIZE - MARGIN : x >= MARGIN && x < SIZE - MARGIN;
            bool fits_y = dy < 0 ? y < MARGIN : dy > 0 ? y >= SIZE - MARGIN : y >= MARGIN && y < SIZE - MARGIN;
            if (fits_x && fits_y && !level.map[AT(x, y)] && !taken(AT(x, y))) return AT(x, y);
        }
    return 0;
}

static void slide(int dx, int dy) {
    int ox = level.origin_x, oy = level.origin_y;
    unsigned p = open_near_edge(dx, dy);
    assert(p);
    stand(p);
    assert(recentre());
    assert(level.origin_x == ox + dx * MARGIN && level.origin_y == oy + dy * MARGIN);
    assert(!recentre());
    check_map();
}

static void endless_tests(void) {
    static const uint8_t endless[] = {ZERO, FIRST + 1, FIRST + 2, FIRST + 4, FIRST + 8, FIRST + 10, FIRST + 14};
    static uint8_t before[CELLS];
    unsigned layouts = 0;
    for (unsigned seed = 1; seed <= 70; seed++) {
        new_game(seed);
        player.lost = seed % 10 == 0 ? 0 : 1 + seed % 7;
        unsigned stage = endless[seed % 7];
        if (stage == ZERO) player.lost = 0;
        // The wood is tested on its own.
        do
            enter(stage);
        while (forest());
        assert(level.endless);
        layouts |= 1u << level.layout;
        assert(check_map() >= 300);
        unsigned task = level.task;
        memcpy(before, level.map, CELLS);
        // Twelve windows west, then back. Every room is where it was.
        for (int i = 0; i < 12; i++)
            slide(-1, 0);
        assert(level.origin_x == -12 * MARGIN);
        for (int i = 0; i < 12; i++)
            slide(1, 0);
        for (int i = 0; i < 6; i++)
            slide(0, 1);
        for (int i = 0; i < 6; i++)
            slide(0, -1);
        assert(level.origin_x == 0 && level.origin_y == 0 && !memcmp(before, level.map, CELLS));
        // Diagonally across negative and positive coordinates.
        for (int i = 0; i < 5; i++) {
            unsigned p = open_near_edge(-1, -1);
            if (!p) break;
            stand(p);
            assert(recentre());
            check_map();
        }
        // Whatever fell behind was found again ahead.
        if (player.lost) assert(level.hunter);
        assert(level.task == task && (level.progress == DONE || level.task / VARIANTS == BLACKOUT || level.spot[0]));
        // A clue page only closes: the floor and its world stay put.
        if (ordinary(stage)) {
            int ox = level.origin_x;
            level.progress = DONE;
            read_trace();
            act(USE);
            assert(level.stage == stage && archive.page == CLOSED && level.origin_x == ox && level.map[0] == FOG);
            check_map();
        }
    }
    assert(layouts == (1u << MODULES | 1u << HALL | 1u << ATRIUM));
    // Bounded places stay bounded.
    static const uint8_t bounded[] = {INTRO, LIBRARY, END, FIREWALL, RUN, FIRST, FIRST + 3, FIRST + 7, FIRST + 9};
    for (unsigned i = 0; i < sizeof bounded; i++) {
        new_game(9);
        player.lost = 2;
        enter(bounded[i]);
        assert(!level.endless && !recentre());
        if (bounded[i] != INTRO && bounded[i] != RUN) check_map();
    }
    // Walking off the edge recentres the window under the player.
    new_game(44);
    enter(ZERO);
    level.hunter = 0;
    int ox = level.origin_x;
    for (unsigned i = 0; i < 400 && level.origin_x == ox; i++) {
        unsigned best = 0;
        for (unsigned d = 0; d < 4; d++)
            if (!level.map[player.pos + delta[d]] && (d == 3 || !best)) best = d + 1;
        if (!best) break;
        player.facing = (best - 1) * EAST;
        act(FORWARD);
    }
    check_map();
}

static void movement_tests(void) {
    new_game(5);
    enter(ZERO);
    level.endless = 0;
    memset(level.map, 1, sizeof level.map);
    for (unsigned x = 5; x <= 15; x++)
        level.map[AT(x, 14)] = 0;
    for (unsigned y = 5; y < 14; y++)
        level.map[AT(10, y)] = 0;
    // Half strides add up to one counted step.
    player.pos = AT(10, 12);
    level.offset_x = level.offset_y = 0;
    player.facing = 0;
    unsigned steps = player.steps;
    int y = world_y();
    assert(stride_on(false, 32) && player.steps == steps && world_y() == y - 32);
    assert(stride_on(false, 32) && player.steps == steps + 1 && world_y() == y - 64);
    assert(stride_on(true, 64) && player.steps == steps + 2 && world_y() == y);
    // Off-centre in a corridor, walking into a side opening eases past the jamb.
    player.pos = AT(10, 14);
    level.offset_x = 40;
    for (int i = 0; i < 6; i++)
        stride_on(false, 64);
    assert(player.pos % SIZE == 10 && player.pos / SIZE < 13);
    // A flat wall still stops the player.
    player.pos = AT(6, 14);
    level.offset_x = level.offset_y = 0;
    stride_on(false, 64);
    y = world_y();
    assert(!stride_on(false, 64) && player.pos == AT(6, 14) && world_y() == y && world_x() == 6 * 128 + 64);
}

// The Void is a place: walk it, watch it go dark, read the poem, then out.
static void void_tests(void) {
    assert(level.endless && level.progress == DONE && check_map() >= 300);
    assert(void_brightness() == 32 && !void_poem() && !void_over());
    act(USE);
    assert(level.stage == VOID && archive.page == CLOSED);
    unsigned facing = player.facing;
    act(RIGHT);
    assert(player.facing == ((facing + 1) & 31));
    // Wander far enough to slide the window, and never fracture.
    int ox = level.origin_x, oy = level.origin_y;
    for (unsigned i = 0; i < 3000 && ox == level.origin_x && oy == level.origin_y; i++) {
        if (!stride_on(false, 64)) {
            player.facing = (player.facing + 8 + (i % 3 ? 0 : 8)) & 31;
            level.offset_x = level.offset_y = 0;
        }
    }
    assert(level.origin_x != ox || level.origin_y != oy);
    assert(level.stage == VOID && player.lost == 8);
    check_map();
    // Darkness creeps in steps; the poem comes past four fifths.
    unsigned last = 32, steps = 0;
    bool poem_seen = false;
    struct Hold dark = {-1, 0, 0, "void"};
    for (unsigned t = 0; t < 60000 && !void_over(); t += 100) {
        bool drew = false;
        for (unsigned k = 0; k < 10; k++) {
            drew |= advance_time(10, false);
            hold(&dark, void_brightness(), 10);
        }
        assert(drew || t % 80);
        unsigned light = void_brightness();
        if (void_poem()) {
            if (!poem_seen) assert(light <= 32 / 5 + 1 && light > 0);
            poem_seen = true;
        }
        if (light < last && light) ++steps;
        last = light < last ? light : last;
    }
    assert(poem_seen && void_over() && !void_brightness() && void_poem() == 32 && steps >= 8);
    assert(void_time() >= 42000 && void_time() < 47000);
}

// Lamps tell what shares the floor: none stutter when it is empty, one in
// four while the occupant waits, two in four while it hunts. Which ones
// varies, and the room dims with them: one step while it waits, two while
// it hunts.
static unsigned dark_lamps(unsigned row) {
    unsigned n = 0;
    for (unsigned x = 4; x < 8; x++)
        n += lamp_dark(AT(x, row));
    return n;
}

// A flickering floor with something on it: the room's flicker and the
// lamps' stutter together never change the view twice within FLASH_HOLD.
static void flash_tests(void) {
    new_game(6);
    player.lost = 1;
    for (unsigned f = 0; !(level.light & FLICKER) || forest() || level.endless; f++)
        enter(FIRST + f % 16);
    level.progress = DONE;
    level.threat = MIMIC;
    unsigned far = far_tile(10, NULL);
    assert(far);
    struct Hold view = {-1, 0, 0, "view"}, lamps = {-1, 0, 0, "lamps"};
    for (unsigned t = 0; t < 120000; t += 10) {
        level.hunter = far;
        advance_time(10, false);
        level.hunter = far;
        hold(&view, light_loss(), 10);
        hold(&lamps, dark_lamps(5), 10);
    }
    // It still flickers, often.
    assert(view.changes > 100 && lamps.changes > 50);
    level.hunter = 0;
}

static void flicker_tests(void) {
    new_game(5);
    player.lost = 1;
    enter(FIRST); // Overgrowth: a steady floor of its own.
    assert(!(level.light & FLICKER));
    unsigned far = far_tile(10, NULL);
    assert(far);
    level.hunter = 0;
    for (unsigned t = 0; t < 8000; t += 50) {
        advance_time(50, false);
        level.hunter = 0;
        assert(!stirring() && !dark_lamps(5) && !dark_lamps(9));
    }
    for (unsigned waiting = 1; waiting <= 2; waiting++) {
        // A mimic out of range waits; a shadow always hunts.
        level.threat = waiting == 1 ? MIMIC : SHADOW;
        unsigned most = 0, seen = 0, loss = 99;
        bool dims = true, dimmed = false;
        for (unsigned t = 0; t < 90000; t += 20) {
            level.hunter = far;
            advance_time(20, false);
            level.hunter = far;
            assert(stirring() == waiting);
            unsigned n = dark_lamps(5);
            assert(n == 0 || n == waiting);
            assert(stuttering() == (n != 0));
            most = n > most ? n : most;
            for (unsigned x = 4; x < 8; x++)
                if (lamp_dark(AT(x, 5))) seen |= 1u << x;
            unsigned l = light_loss();
            if (loss == 99 && !n) loss = l;
            if (loss != 99) dims &= l == loss + (n ? waiting : 0);
            dimmed |= n && l > loss;
        }
        assert(most == waiting && dims && dimmed);
        // Over time, every lamp in the row takes a turn.
        assert((seen & 0xF0) == 0xF0);
    }
    level.hunter = 0;
}

// Now and then a fracture lands in a wood with its own task and watcher.
static void enter_wood(void) {
    for (unsigned seed = 3000;; seed++) {
        new_game(seed);
        player.lost = 2;
        enter(FIRST + seed % 16);
        if (forest()) return;
    }
}

// Slide the window toward a world tile until it is in view.
static unsigned bring_into_view(int wx, int wy) {
    for (unsigned guard = 0; guard < 40; guard++) {
        int x = wx - level.origin_x, y = wy - level.origin_y;
        if (x >= MARGIN && x < SIZE - MARGIN && y >= MARGIN && y < SIZE - MARGIN) return AT(x, y);
        int dx = x < MARGIN ? -1 : x >= SIZE - MARGIN ? 1 : 0, dy = y < MARGIN ? -1 : y >= SIZE - MARGIN ? 1 : 0;
        unsigned p = open_near_edge(dx, dy);
        assert(p);
        stand(p);
        assert(recentre());
        check_map();
    }
    assert(false);
    return 0;
}

uint8_t forest_at(int wx, int wy);
void forest_page_at(unsigned i, int *x, int *y);

// Every page can be reached on foot from the middle of the wood.
static void forest_paths(void) {
    static uint8_t seen[FOREST_SIZE][FOREST_SIZE];
    static uint16_t todo[FOREST_SIZE * FOREST_SIZE];
    unsigned trees = 0;
    for (unsigned world = 1; world <= 60; world++) {
        level.world = world * 2654435761u;
        memset(seen, 0, sizeof seen);
        unsigned end = 0, open = 0;
        todo[end++] = (FOREST_SIZE / 2) * FOREST_SIZE + FOREST_SIZE / 2;
        seen[FOREST_SIZE / 2][FOREST_SIZE / 2] = 1;
        for (unsigned head = 0; head < end; head++) {
            int x = todo[head] % FOREST_SIZE, y = todo[head] / FOREST_SIZE;
            for (unsigned d = 0; d < 4; d++) {
                int nx = x + (d == 1) - (d == 3), ny = y + (d == 2) - (d == 0);
                if (forest_at(nx, ny) || seen[ny][nx]) continue;
                seen[ny][nx] = 1;
                todo[end++] = ny * FOREST_SIZE + nx;
            }
        }
        for (int y = 0; y < FOREST_SIZE; y++)
            for (int x = 0; x < FOREST_SIZE; x++)
                open += !forest_at(x, y);
        trees += FOREST_SIZE * FOREST_SIZE - open;
        // Nearly all the open ground joins up, pages included.
        assert(end * 100 >= open * 95);
        for (unsigned i = 0; i < FOREST_PAGES; i++) {
            int x, y;
            forest_page_at(i, &x, &y);
            assert(seen[y][x]);
        }
        // The edge is closed.
        assert(forest_at(-1, 5) && forest_at(5, FOREST_SIZE));
    }
    // Trees cover roughly a fifth of the ground.
    unsigned share = trees * 100 / (60u * FOREST_SIZE * FOREST_SIZE);
    assert(share >= 12 && share <= 30);
}

static void forest_tests(void) {
    forest_paths();
    enter_wood();
    check_map();
    assert(level.endless && level.light == GLOOM && threat() == OBSERVER && level.hunter);
    assert(level.origin_x == FOREST_SIZE / 2 - SIZE / 2 && level.origin_y == level.origin_x);
    assert(!strcmp(floor_name(level.stage), "Dark Forest") && strstr(task_hint(), "pages"));
    // The middle is a clearing; no page starts in view.
    for (unsigned i = 0; i < FOREST_PAGES; i++)
        assert(!forest_page(i));
    // Collect them all, each from its own region, faster pursuit each time.
    unsigned interval = pursuit_interval();
    for (unsigned n = 0; n < FOREST_PAGES; n++) {
        // Find a page's world tile by sliding until one shows.
        unsigned i = 0, tile = 0;
        static const int8_t region[8][2] = {{0, 0}, {1, 0}, {2, 0}, {0, 1}, {2, 1}, {0, 2}, {1, 2}, {2, 2}};
        for (i = 0; i < FOREST_PAGES && (level.progress >> i) & 1; i++)
            ;
        assert(i < FOREST_PAGES);
        int rx = region[i][0] * (FOREST_SIZE / 3), ry = region[i][1] * (FOREST_SIZE / 3);
        bring_into_view(rx + FOREST_SIZE / 6, ry + FOREST_SIZE / 6);
        for (unsigned guard = 0; !(tile = forest_page(i)) && guard < 8; guard++) {
            // The page lies somewhere in the region; sweep across it.
            bring_into_view(rx + 6 + (guard & 1) * 24, ry + 6 + (guard >> 1 & 1) * 24);
        }
        assert(tile);
        int px = (int)(tile % SIZE) + level.origin_x, py = (int)(tile / SIZE) + level.origin_y;
        assert(px >= rx && px < rx + FOREST_SIZE / 3 && py >= ry && py < ry + FOREST_SIZE / 3);
        tile = bring_into_view(px, py);
        assert(forest_page(i) == tile && !level.map[tile]);
        // Its clearing leaves room on every side.
        for (unsigned d = 0; d < 4; d++)
            assert(!level.map[tile + delta[d]]);
        level.hunter = 0;
        player.pos = tile - delta[1];
        player.facing = EAST;
        level.offset_x = level.offset_y = 1;
        act(FORWARD);
        assert((level.progress >> i) & 1 && !forest_page(i));
        char want[] = "Page 0 of 8.";
        want[5] = '1' + n;
        assert(!strncmp(notice(), want, strlen(want)));
        level.hunter = far_tile(10, NULL);
        if (n < FOREST_PAGES - 1) {
            assert(pursuit_interval() < interval && archive.page == CLOSED);
            interval = pursuit_interval();
        }
    }
    // The last page brings a clue, as any task does.
    assert(level.progress == DONE && archive.page == READING && archive.count == 1);
    assert(!*task_hint());
    // No Library from here: closing the page, the wood lets you go.
    unsigned from = level.stage, lost = player.lost;
    act(USE);
    assert(archive.page == CLOSED && rift() == RIFT_PASSAGE && forest());
    finish_rift();
    // Another floor, or now and then the Library, which counts the wood too.
    assert(!forest() && player.lost == lost);
    if (level.stage == LIBRARY)
        assert(archive.origin == DRIFT && player.drift == 1);
    else
        assert(ordinary(level.stage) && level.stage != from && !strcmp(notice(), floor_name(level.stage)));
    // Down closes it the same way.
    enter_wood();
    level.progress = DONE - 1;
    read_trace();
    level.progress = DONE;
    act(BACK);
    assert(rift() == RIFT_PASSAGE);
    finish_rift();
    assert(!forest());
    // Being caught in the wood fractures as anywhere else.
    enter_wood();
    level.hunter = player.pos + 1;
    if (level.map[level.hunter]) level.hunter = player.pos - 1;
    assert(!level.map[level.hunter]);
    level.threat = OBSERVER;
    player.facing = level.hunter == player.pos + 1 ? 3 * EAST : EAST;
    unsigned facing = player.facing;
    for (unsigned t = 0; t < 20000 && !rifting(); t += 100)
        advance_time(100, false);
    // Caught: it stops beside you, you turn to see it, and only then tear.
    assert(rift() == RIFT_GRAB && level.hunter != player.pos && player.facing == (facing + 16) % 32);
    assert(!strcmp(notice(), "Something found you. It takes a piece."));
    advance_time(1000, false);
    assert(!rift_cover() && player.lost == 2);
    finish_rift();
    assert(player.lost == 3 && !strcmp(notice(), "Something found you. It takes a piece."));
    wait(5100);
    assert(!strcmp(notice(), floor_name(level.stage)));
}

// Tokens: after a while on a floor one you lack turns up close by, once.
static void token_tests(void) {
    new_game(4242);
    player.lost = 2;
    do
        enter(FIRST + 2);
    while (forest());
    level.hunter = 0;
    wait(TOKEN_WAIT - 2000);
    assert(!level.token);
    wait(3000);
    assert(level.token && level.token_kind && !strcmp(notice(), "A token to guide your way appears nearby."));
    int x = (int)(level.token % SIZE) - (int)(player.pos % SIZE), y = (int)(level.token / SIZE) - (int)(player.pos / SIZE);
    assert((x < 0 ? -x : x) + (y < 0 ? -y : y) <= 7 && !level.map[level.token]);
    // The Seeker would lean toward it, or something nearer.
    unsigned target = seeker_target();
    assert(target);
    // Walk onto it.
    uint8_t kind = level.token_kind;
    bool taken_up = false;
    for (unsigned d = 0; d < 4 && !taken_up; d++) {
        unsigned from = level.token - delta[d];
        if (level.map[from] || solid_spot(from)) continue;
        player.pos = from;
        player.facing = d * EAST;
        level.offset_x = level.offset_y = d == 1 || d == 2 ? 1 : -1;
        act(FORWARD);
        taken_up = player.tokens == kind;
    }
    assert(taken_up && !level.token && strstr(notice(), kind == DECODER ? "Decoder" : "Seeker"));
    // Only one a floor.
    wait(TOKEN_WAIT + 5000);
    assert(!level.token);
    // The next floor offers the other one; with both held, nothing more.
    floor_fracture();
    level.hunter = 0;
    wait(TOKEN_WAIT + 1000);
    assert(level.token_kind == (TOKENS & ~kind));
    player.tokens = TOKENS;
    level.token = level.token_kind = 0;
    floor_fracture();
    level.hunter = 0;
    wait(TOKEN_WAIT + 1000);
    assert(!level.token);
    // The Seeker leans toward the nearest shard when one is closest.
    unsigned beside = 0;
    for (unsigned d = 0; d < 4 && !beside; d++)
        if (!level.map[player.pos + delta[d]] && !taken(player.pos + delta[d])) beside = player.pos + delta[d];
    assert(beside);
    level.shards[0] = beside;
    assert(seeker_target() == beside);
    // Caught, you may lose a token as well as a shard.
    level.hunter = player.pos + delta[0];
    if (level.map[level.hunter]) level.hunter = player.pos + delta[2];
    level.threat = SHADOW;
    unsigned lost = player.lost;
    for (unsigned t = 0; t < 20000 && !rifting(); t += 50)
        advance_time(50, false);
    assert(rift() == RIFT_GRAB);
    player.drift = 0;
    finish_rift();
    assert(player.lost == lost + 1 && (player.tokens == DECODER || player.tokens == SEEKER));
    // In the Library and at The End, the Seeker points at the terminal.
    player.tokens = TOKENS;
    enter(END);
    assert(seeker_target() == TERMINAL);
}

// A Mimic passes for a shard, a printout or a token you lack, holds that
// disguise until you come within reach, then crawls in its true form.
static void mimic_tests(void) {
    unsigned seen[GUISES] = {0}, floors = 0;
    for (unsigned seed = 100; floors < 200 && seed < 20000; seed++) {
        new_game(seed);
        player.lost = 1 + seed % 6;
        player.tokens = seed % 4;
        enter(FIRST + seed % 16);
        assert(!level.revealed);
        if (threat() != MIMIC || !level.hunter) {
            assert(!level.guise);
            continue;
        }
        floors++;
        assert(level.guise < GUISES);
        assert(!(level.guise == GUISE_DECODER && (player.tokens & DECODER)));
        assert(!(level.guise == GUISE_SEEKER && (player.tokens & SEEKER)));
        seen[level.guise]++;
    }
    assert(floors == 200);
    for (unsigned g = 0; g < GUISES; g++)
        assert(seen[g]);
    // Out of reach it keeps the disguise; within reach it drops it for good.
    for (unsigned seed = 300;; seed++) {
        new_game(seed);
        player.lost = 2;
        player.tokens = 0;
        enter(FIRST + seed % 16);
        if (threat() == MIMIC && level.hunter && level.guise == GUISE_TRACE && !level.endless) break;
    }
    unsigned far = level.hunter;
    level.progress = DONE;
    say("");
    advance_time(3000, false);
    assert(!level.revealed && !hunter_moves(3000));
    level.hunter = 0;
    for (unsigned d = 0; d < 4 && !level.hunter; d++)
        for (unsigned k = 2; k <= 3; k++)
            if (!level.map[player.pos + k * delta[d]] && !level.map[player.pos + delta[d]]) {
                level.hunter = player.pos + k * delta[d];
                break;
            }
    assert(level.hunter);
    advance_time(50, false);
    assert(level.revealed && strstr(notice(), "never paper"));
    level.hunter = far;
    advance_time(3000, false);
    assert(level.revealed);
    // Caught by a disguised one, you still see its face.
    level.revealed = 0;
    level.hunter = player.pos + delta[0];
    if (level.map[level.hunter]) level.hunter = player.pos + delta[2];
    begin_rift(RIFT_GRAB);
    assert(level.revealed);
    finish_rift();
    // A fresh floor starts disguised again.
    assert(!level.revealed);
}

int main(void) {
    movement_tests();
    endless_tests();
    material_tests();
    storage_tests();
    threat_tests();
    ending_tests();
    library_tests();
    task_tests();
    flicker_tests();
    flash_tests();
    forest_tests();
    token_tests();
    mimic_tests();
    new_game(1);
    assert(!level.map[DOOR] && level.map[DOOR + 1] && level.map[DOOR - 1]);
    repeat(FORWARD, 14);
    act(USE);
    assert(player.coffee == FULL);
    repeat(RIGHT, 16);
    repeat(FORWARD, 16);
    act(USE);
    assert(player.coffee == SIGHTING && cup_full() && !*notice());
    advance_time(1940, false);
    assert(at_window() && player.facing == GLANCE);
    act(LEFT);
    act(BACK);
    assert(player.facing == GLANCE && player.pos == AT(5, 11) && level.offset_y == 32);
    advance_time(650, true);
    assert(!at_window() && !cup_full());
    advance_time(2610, false);
    assert(player.coffee == SPILLED && !distorted() && player.facing == 16);
    repeat(RIGHT, 16);
    repeat(FORWARD, 8);
    assert(distorted() && level.map[AT(7, 6)]);
    // The office's own flicker keeps every beat at least FLASH_HOLD long.
    struct Hold office = {-1, 0, 0, "office"};
    for (unsigned t = 0; t < 13000; t += 10) {
        advance_time(10, false);
        hold(&office, light_loss(), 10);
    }
    assert(office.changes >= 8);
    repeat(FORWARD, 8);
    repeat(LEFT, 8);
    repeat(FORWARD, 2);
    repeat(RIGHT, 8);
    act(USE);
    assert(player.coffee == REFILLED && level.map[DOOR]);
    repeat(RIGHT, 8);
    repeat(FORWARD, 2);
    repeat(RIGHT, 8);
    repeat(FORWARD, 8);
    assert(level.stage == ZERO && player.lost == 0 && level.hunter == 0);
    assert(strstr(notice(), "deeper"));
    assert(!advance_time(4400, false) && caption_light() == 4);
    assert(advance_time(599, false) && *notice() && caption_light() == 1);
    assert(advance_time(1, false) && !*notice());
    assert(!advance_time(8999, false));
    assert(advance_time(1, false) && light_loss() == 1);
    assert(advance_time(18000, false) && light_loss() == 2);
    assert(advance_time(14000, false) && light_loss() == 3);
    assert(strstr(notice(), "Occupancy"));
    assert(advance_time(9000, false) && light_loss() == 4);
    assert(advance_time(1, true) && light_loss() == 0 && !*notice());
    assert(advance_time(59999, false) && !level.hunter);
    assert(advance_time(1, false) && level.stage == LIBRARY);
    assert(!strcmp(notice(), "The Terminal will set you free"));
    use_terminal();
    assert(archive.page == RELEASE && !player.steps);
    act(FORWARD);
    assert(archive.page == RELEASE);
    act(USE);
    // The secret path goes straight to The End, with nothing recovered.
    // The patient path arrives with its hints recorded as judged, true clues.
    assert(level.stage == END && archive.page == CLOSED && archive.count == RELEASE_CLUES);
    for (unsigned i = 0; i < RELEASE_CLUES; i++)
        assert(archive.log[i] == release_clues[i] && truthful(archive.log[i]) && archive.verified[archive.log[i]]);
    assert(!strcmp(trace_text(release_clues[0]), "The message begins with CODE."));
    enter(ZERO);
    assert(level.budget == 512);
    for (unsigned i = 0; i < 512; i++) {
        act(i % 2 ? BACK : FORWARD);
        // A single warning at three quarters of the allowance.
        if (i == 383) assert(strstr(notice(), "hum"));
    }
    // Out of steps: freeze on a thought of one's own, then the glitch takes
    // over and clears on the next floor, which names itself.
    assert(level.stage == ZERO && rifting() && *notice());
    const char *thought = notice();
    unsigned frozen = player.pos;
    act(FORWARD);
    assert(player.pos == frozen && notice() == thought);
    for (unsigned t = 0; level.stage == ZERO && t < 5000; t += 100)
        advance_time(100, false);
    assert(player.lost == 1 && level.budget == 1280 && ordinary(level.stage));
    assert(!strcmp(notice(), floor_name(level.stage)));
    finish_rift();
    // The thought is cosmetic: the next one differs from it.
    player.lost = 2;
    floor_fracture();
    assert(ordinary(level.stage) && *notice() && notice() != thought && strcmp(notice(), floor_name(level.stage)));
    player.lost = 1;
    enter(FIRST + 5);
    // Entering a floor any other way names it at once.
    assert(!strcmp(notice(), floor_name(level.stage)));
    // Keep this floor's light steady for the checks below.
    level.light = LIT;
    level.progress = DONE;
    level.hunter = 0;
    assert(light_loss() == 0);
    wait(20000);
    assert(*notice());
    say("");
    level.hunter = player.pos + 7;
    assert(light_loss() == 1);
    level.hunter = player.pos + 1;
    advance_time(1, true);
    // A Mimic's unmasking speaks over the warning.
    assert(light_loss() == 2);
    assert(strstr(notice(), threat() != MIMIC ? "badge" : level.guise ? "never" : "eye"));
    pursue();
    // Caught: red lines first, and the floor only changes behind them.
    assert(rift() == RIFT_GRAB && player.lost == 1);
    finish_rift();
    assert(player.lost == 2);
    // Walking into it is no different from being caught.
    level.progress = DONE;
    level.offset_x = level.offset_y = 0;
    static const int behind[4] = {SIZE, -1, -SIZE, 1};
    unsigned back = 0;
    for (unsigned f = 0; f < 4 && !back; ++f) {
        unsigned t = player.pos + behind[f];
        if (!level.map[t]) {
            player.facing = f * 8;
            back = t;
        }
    }
    assert(back);
    level.hunter = back;
    for (unsigned i = 0; i < 8 && !rifting(); ++i) act(BACK);
    assert(rift() == RIFT_GRAB && player.lost == 2);
    finish_rift();
    assert(player.lost == 3);
    floor_fracture();
    for (unsigned i = 0; i < 3; ++i) {
        level.hunter = 0;
        collect();
    }
    assert(player.lost == 1);
    player.steps = level.budget - 1;
    act(BACK);
    finish_rift();
    assert(player.lost == 2);
    check_map();
    level.hunter = 0;
    collect();
    player.steps = level.budget - 1;
    level.hunter = 0;
    collect();
    assert(level.stage == ZERO && player.returns == 1 && !player.lost);
    for (unsigned i = 0; i < 8; i++)
        floor_fracture();
    assert(level.stage == VOID && player.lost == 8 && !level.hunter);
    void_tests();
    puts("32 tasks, 640 floors, the ending and progression checks passed");
}
