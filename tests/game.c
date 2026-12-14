#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "events.h"
#include "entities.h"
#include "library.h"
#include "stairs.h"

static void check_map(void) {
    unsigned queue[CELLS], end = 1;
    bool seen[CELLS] = {0};
    seen[player.pos] = true;
    queue[0] = player.pos;
    for (unsigned i = 0; i < end; i++) {
        unsigned p = queue[i];
        assert(p % SIZE && p % SIZE < SIZE - 1 && p >= SIZE && p < CELLS - SIZE);
        for (unsigned j = 0; j < 4; j++) {
            unsigned n = p + delta[j];
            if (!level.map[n] && !seen[n]) {
                queue[end++] = n;
                seen[n] = true;
            }
        }
    }
    for (unsigned i = 0; i < CELLS; i++)
        assert(seen[i] == !level.map[i]);
    assert(seen[level.hunter]);
    assert(archive.trace && seen[archive.trace] && archive.trace != level.hunter &&
           archive.trace != player.pos);
    seen[archive.trace] = false;
    for (unsigned i = 0; i < player.lost; i++) {
        unsigned p = level.shards[i];
        assert(seen[p] && p != level.hunter && p != player.pos);
        seen[p] = false;
    }
}

static void collect(void) {
    for (unsigned i = 0; i < 4; ++i) {
        player.pos = level.shards[0] - delta[i];
        if (level.map[player.pos]) continue;
        player.facing = i * 8;
        level.offset_x = level.offset_y = -1;
        act(FORWARD);
        return;
    }
    assert(false);
}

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
    new_game(77);
    player.lost = 1;
    enter(FIRST);
    unsigned hunter = level.hunter;
    for (unsigned i = 0; i < 4; ++i) {
        player.pos = archive.trace - delta[i];
        if (!level.map[player.pos]) {
            player.facing = i * 8;
            level.offset_x = level.offset_y = -1;
            break;
        }
    }
    act(FORWARD);
    assert(archive.page == READING && !archive.trace && archive.count == 1);
    act(USE);
    assert(level.stage == LIBRARY && !level.hunter && !advance_time(60000, false));
    act(FORWARD);
    act(USE);
    assert(archive.page == RESPONSE && player.steps == 1 + LOOKUP_COST);
    act(USE);
    act(FORWARD);
    act(USE);
    assert(player.steps == 1 + 2 * LOOKUP_COST && player.lost == 1);
    act(USE);
    act(FORWARD);
    act(USE);
    assert(level.stage == FIRST && level.hunter == hunter && archive.page == CLOSED);
    act(USE);
    player.seed = 2; // next xorshift byte is 66, no fracture
    act(USE);
    assert(!archive.broken && !strcmp(entry_text(), "TRUE"));
    assert(player.steps == 1 + 2 * LOOKUP_COST + VERIFY_COST && archive.verified[archive.log[0]]);
    act(USE);
    player.seed = 1; // next byte is 33, triggers the risk
    act(USE);
    assert(archive.broken && player.lost == 2 && level.hunter && !strcmp(entry_text(), "TRUE"));
    act(USE);
    read_trace();
    act(USE);
    player.steps = level.budget - VERIFY_COST;
    player.seed = 2;
    act(USE);
    assert(archive.broken && player.lost == 3);
    act(USE);
    player.lost = 7;
    enter(LAST);
    read_trace();
    act(USE);
    player.steps = level.budget - 1;
    player.seed = 1;
    act(USE);
    assert(level.stage == VOID && player.lost == 8 && !archive.trace);
    assert(archive.page == RESPONSE && !strcmp(entry_text(), "FALSE"));
    act(USE);
    assert(archive.page == CLOSED);
}

static void staircase_tests(void) {
    new_game(123);
    char cipher[32], decoded[32], expected[32];
    stairs.key = 0;
    stairs.target = 2;
    cryptogram(cipher, decoded);
    assert(!strcmp(cipher, "HH03 R7 BRH M5N I56YU."));
    for (int k = 0; k < 8; k++) {
        stairs.key = k;
        assert(strstr(trace_text(16), puzzle_key(true)));
        assert(!strstr(trace_text(20), puzzle_key(true)));
        strcpy(stairs.guess, puzzle_key(true));
        for (int n = 1; n <= 255; n++) {
            stairs.target = n;
            cryptogram(cipher, decoded);
            const char *suffix[] = {"TH", "ST", "ND", "RD"};
            int i = (n % 10 > 3 || n % 100 / 10 == 1) ? 0 : n % 10;
            snprintf(expected, sizeof expected, "EXIT ON THE %d%s FLOOR.", n, suffix[i]);
            assert(!strcmp(expected, decoded));
        }
    }
    new_game(123);
    enter(END);
    act(USE);
    assert(level.stage == STAIRS && stairs.floor == 0 && !archive.trace && !level.hunter);
    act(BACK);
    assert(stairs.floor == 255);
    act(FORWARD);
    assert(stairs.floor == 0);
    act(SECOND);
    // Solve using only the known first word, with an empty journal.
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 26; j++) {
            cryptogram(cipher, decoded);
            if (decoded[i] == "EXIT"[i]) break;
            act(FORWARD);
        }
        act(RIGHT);
    }
    assert(!strcmp(stairs.guess, puzzle_key(true)));
    act(SECOND);
    act(USE);
    act(BACK);
    assert(level.stage == STAIRS && stairs.panel == LANDING);
    for (unsigned floor = 0; floor < 256; floor++) {
        enter(STAIRS);
        stairs.floor = floor;
        stairs.panel = LANDING;
        act(USE);
        act(USE);
        assert(level.stage == (floor == stairs.target ? WON : VOID));
    }
}

void storage_tests(void);
void material_tests(void);

static void threat_tests(void) {
    new_game(2026);
    for (int i = 0; i < 4; i++) {
        player.lost = 1;
        enter(FIRST + i);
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
    archive.trace = player.pos + 1;
    player.steps = level.budget - 1;
    act(FORWARD);
    assert(archive.page == READING && level.stage == RUN);
    act(USE);
    assert(archive.page == CLOSED);
    assert(level.stage == RUN && player.lost == 7 && !archive.trace);
    for (int i = 0; i < 6; i++)
        advance_time(350, false);
    assert(level.stage == VOID);
    new_game(21);
    player.lost = 6;
    fracture();
    const int lengths[] = {21, 13, 25};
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
    assert(level.stage == ZERO && !player.lost && !level.hunter);
}

static void repeat(enum Action key, unsigned n) {
    while (n--)
        act(key);
}

int main(void) {
    material_tests();
    storage_tests();
    threat_tests();
    staircase_tests();
    library_tests();
    for (int i = 1; i <= 4096; i++) {
        new_game(i);
        player.lost = 1 + i % 7;
        enter(FIRST + i % 16);
        check_map();
    }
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
    assert(at_window() && player.facing == 8);
    act(LEFT);
    act(BACK);
    assert(player.facing == 8 && player.pos == AT(5, 12));
    advance_time(650, true);
    assert(!at_window() && !cup_full());
    advance_time(2610, false);
    assert(player.coffee == SPILLED && !distorted() && player.facing == 16);
    repeat(RIGHT, 16);
    repeat(FORWARD, 8);
    assert(distorted() && level.map[AT(7, 6)]);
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
    assert(advance_time(1, false) && level.stage == END);
    enter(ZERO);
    assert(level.budget == 1024);
    for (unsigned i = 0; i < 1024; i++)
        act(i % 2 ? BACK : FORWARD);
    assert(player.lost == 1);
    assert(level.budget == 1280);
    assert(light_loss() == 1 && !*notice());
    for (int i = 0; i < 5; i++)
        advance_time(1000, false);
    assert(*notice());
    for (int i = 0; i < 11; i++)
        advance_time(1000, false);
    assert(!*notice());
    level.hunter = player.pos + 7;
    assert(light_loss() == 2);
    level.hunter = player.pos + 1;
    advance_time(1, true);
    assert(light_loss() == 3 && strstr(notice(), "badge"));
    pursue();
    assert(player.lost == 2);
    fracture();
    collect();
    collect();
    assert(player.lost == 1);
    player.steps = level.budget - 1;
    act(BACK);
    assert(player.lost == 2);
    check_map();
    collect();
    player.steps = level.budget - 1;
    collect();
    assert(level.stage == ZERO && player.returns == 1 && !player.lost);
    for (unsigned i = 0; i < 8; i++)
        fracture();
    assert(level.stage == VOID && player.lost == 8 && !level.hunter);
    puts("4096 connected maps and progression checks passed");
}
