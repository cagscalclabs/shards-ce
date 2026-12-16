#include "save.h"
#include <graphx.h>
#include <keypadc.h>
#include <sys/rtc.h>
#include <sys/timers.h>
#include <time.h>
#include "events.h"
#include "renderer.h"
#include "library.h"
#include "firewall.h"
#include <string.h>

static enum Action input(void) {
    if (kb_Data[1] & kb_2nd) return SECOND;
    if (kb_Data[6] & kb_Enter) return USE;
    if (kb_Data[7] & kb_Up) return FORWARD;
    if (kb_Data[7] & kb_Down) return BACK;
    if (kb_Data[7] & kb_Left) return LEFT;
    if (kb_Data[7] & kb_Right) return RIGHT;
    for (unsigned i = 1; i <= 7; ++i)
        if (kb_Data[i]) return OTHER;
    return IDLE;
}

// A frame takes 50-100 ms, long enough for a quick tap to start and end
// between two scans of the main loop. Remember ENTER and arrows seen mid-frame.
static bool use_latched;
static uint8_t arrows_latched;
void poll_keys(void) {
    kb_Scan();
    if (kb_Data[6] & kb_Enter) use_latched = true;
    arrows_latched |= kb_Data[7];
}

static enum Action wait_press(void) {
    do {
        kb_Scan();
        delay(8);
    } while (input() != IDLE);
    do {
        kb_Scan();
        delay(8);
    } while (input() == IDLE);
    return kb_Data[6] & kb_Clear ? BACK_MENU : input();
}

static bool title(bool saved) {
    int first = saved ? 0 : 1, choice = first;
    for (;;) {
        menu_draw(TITLE, choice, saved);
        enum Action a = wait_press();
        if (a == BACK_MENU) return false;
        if (a == FORWARD) choice = choice == first ? 4 : choice - 1;
        if (a == BACK) choice = choice == 4 ? first : choice + 1;
        if (a != USE) continue;
        if (choice == 4) return false;
        if (choice == 1 && saved) {
            menu_draw(RESTART, 0, true);
            if (wait_press() != USE) continue;
        }
        if (choice <= 1) {
            if (choice == 1) new_game(rtc_Time());
            do
                kb_Scan();
            while (input() != IDLE);
            return true;
        }
        menu_draw(choice == 2 ? CONTROLS : CREDITS, 0, saved);
        wait_press();
    }
}

#ifdef BENCHMARK
static void benchmark(void) {
    new_game(12345);
    player.lost = 7;
    clock_t start = clock();
    for (int i = 0; i < 32; ++i)
        enter(FIRST + i % 16);
    clock_t gen = clock() - start;
    start = clock();
    for (int i = 0; i < 32; ++i) {
        player.facing = i;
        render();
    }
    gfx_Wait();
    clock_t frames = clock() - start;
    gfx_FillScreen(0);
    gfx_SetTextXY(8, 80);
    gfx_PrintString("32 maps, ticks ");
    gfx_PrintUInt(gen, 1);
    gfx_SetTextXY(8, 100);
    gfx_PrintString("32 frames, ticks ");
    gfx_PrintUInt(frames, 1);
    gfx_SwapDraw();
    delay(10000);
}
#endif

struct Repeat {
    enum Action held;
    clock_t last;
    bool repeating;
};

static bool pressed(struct Repeat *state, enum Action key, clock_t now, unsigned rate) {
    if (key != state->held) {
        state->held = key;
        state->repeating = false;
    } else {
        if (!rate) return false;
        clock_t interval = CLOCKS_PER_SEC / (state->repeating ? rate : 7);
        if (now - state->last < interval) return false;
        state->repeating = true;
        state->last = now - state->last >= 2 * interval ? now : state->last + interval;
        return true;
    }
    state->last = now;
    return key != IDLE;
}

// One game, from the title until Clear quits (true: leave the program) or an
// ending plays out (false: back to the title).
static bool play(void) {
    struct Repeat movement = {0}, steering = {0};
    clock_t last = clock();
    bool dirty = true, in_void = false;
    enum Action walking = IDLE;
    unsigned carry = 0, fraction = 0;
    renderer_reset();
    for (;;) {
        kb_Scan();
        // Mid-rift there is no floor to keep: the old one is already going.
        if ((kb_Data[6] & kb_Clear) && !rifting()) {
            // Nothing is kept from the Void: the checkpoint is already gone.
            if (level.stage == VOID && archive.page == CLOSED) return true;
            gfx_Wait();
            bool finished = false;
            for (;;) {
                if (save_game()) {
                    finished = true;
                    break;
                }
                menu_draw(WRITE_ERROR, 0, true);
                if (wait_press() == USE) continue;
                do
                    kb_Scan();
                while (input() != IDLE);
                last = clock();
                dirty = true;
                break;
            }
            if (finished) return true;
            continue;
        }
        enum Action key = input();
        if (key == IDLE && use_latched) key = USE;
        use_latched = false;
        clock_t now = clock();
        bool blink = (now >> 12) != (last >> 12);
        uint32_t elapsed = (now - last) * 1000UL + fraction;
        unsigned ms = elapsed / CLOCKS_PER_SEC;
        fraction = elapsed % CLOCKS_PER_SEC;
        last = now;
        if (ms) {
            dirty |= advance_time(ms, key != IDLE);
        }
        bool world = archive.page == CLOSED && !rifting() && (level.stage <= VOID || level.stage == LIBRARY ||
                                                level.stage == END || (level.stage == FIREWALL && !firewall.open));
        enum Action turn = IDLE;
        if (world && key != SECOND && key != USE) {
            unsigned arrows = kb_Data[7];
            if (arrows & kb_Left)
                turn = LEFT;
            else if (arrows & kb_Right)
                turn = RIGHT;
            if (key == LEFT || key == RIGHT) key = IDLE;
        }
        uint8_t tapped = arrows_latched;
        arrows_latched = 0;
        if (world && key == IDLE && turn == IDLE && steering.held == IDLE && walking == IDLE) {
            // Released before this scan: still turn or step once.
            if (tapped & (kb_Left | kb_Right)) {
                act(tapped & kb_Left ? LEFT : RIGHT);
                dirty = true;
            } else if (tapped & (kb_Up | kb_Down)) {
                if (stride_on(tapped & kb_Down, 32)) dirty = true;
            }
        }
        if (pressed(&steering, turn, now, 12)) {
            act(turn);
            dirty = true;
        }
        if (world && (key == FORWARD || key == BACK)) {
            // Walk by elapsed time at 640 units (five tiles) per second so
            // motion is smooth at any frame rate. A tap still moves a bit.
            unsigned units;
            if (walking != key) {
                walking = key;
                carry = 0;
                units = 32;
            } else {
                carry += ms * 16;
                units = carry / 25;
                carry %= 25;
                if (units > 96) units = 96;
            }
            movement.held = key;
            uint8_t stage = level.stage;
            while (units && level.stage == stage && archive.page == CLOSED) {
                unsigned part = units > 64 ? 64 : units;
                units -= part;
                if (stride_on(key == BACK, part)) dirty = true;
            }
        } else {
            walking = IDLE;
        }
        unsigned rate = archive.page == CLOSED && (key == FORWARD || key == BACK) ? 6 : 0;
        if (!walking && pressed(&movement, key, now, rate)) {
            act(key);
            dirty = true;
        }
        if (level.stage == VOID && archive.page == CLOSED && !in_void) {
            // The way in: the old lights go out, then the Void itself.
            in_void = true;
            erase_game();
            void_entry();
            say("Every floor at once. None of them.");
            last = clock();
            dirty = true;
        }
        if (archive.page == CLOSED && !rifting() && (void_over() || level.stage == WON)) {
            // Either way out ends the same: a pause, then the title.
            erase_game();
            ending();
            do
                kb_Scan();
            while (input() != IDLE);
            return false;
        }
        if (blink && archive.page == CLOSED && level.hunter && animate_threat()) dirty = true;
        // Keep drawing while a hunter in view crosses between tiles.
        if (archive.page == CLOSED && level.hunter && threat_gliding()) dirty = true;
        if (dirty) render();
        dirty = false;
        delay(5);
    }
}

int main(void) {
    bool saved = load_game();
    if (saved) resume_scene();
    gfx_Begin();
    gfx_SetDrawBuffer();
    renderer_init();
#ifdef BENCHMARK
    benchmark();
    gfx_End();
    return 0;
#endif
    while (title(saved)) {
        if (play()) break;
        saved = false;
    }
    gfx_End();
    return 0;
}
