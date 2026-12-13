#include "save.h"
#include <graphx.h>
#include <keypadc.h>
#include <sys/rtc.h>
#include <sys/timers.h>
#include <time.h>
#include "events.h"
#include "renderer.h"
#include "library.h"
#include "stairs.h"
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
        clock_t interval = CLOCKS_PER_SEC / (state->repeating ? rate : 5);
        if (now - state->last < interval) return false;
        state->repeating = true;
        state->last = now - state->last >= 2 * interval ? now : state->last + interval;
        return true;
    }
    state->last = now;
    return key != IDLE;
}

int main(void) {
    bool saved = load_game();
    if (!saved)
        message = "";
    else if (level.stage == ZERO)
        message = player.returns ? "A minute of silence." : "Every step takes you deeper";
    else if (level.stage == INTRO) {
        static const char *const hints[] = {
            "Make coffee. ENTER to interact.", "Set the coffee on the desk.",
            "Empty? Go back to the machine.", "Turn around. Find the door."};
        message = hints[player.coffee];
    } else
        message = "Cyan: shard     Gold: Trace";
    gfx_Begin();
    gfx_SetDrawBuffer();
    renderer_init();
#ifdef BENCHMARK
    benchmark();
    gfx_End();
    return 0;
#endif
    if (!title(saved)) {
        gfx_End();
        return 0;
    }
    struct Repeat movement = {0}, steering = {0};
    clock_t last = clock();
    bool dirty = true;
    for (;;) {
        kb_Scan();
        if (kb_Data[6] & kb_Clear) {
            gfx_Wait();
            bool finished = false;
            for (;;) {
                if (save_game()) {
                    finished = true;
                    break;
                }
                menu_draw(WRITE_ERROR, 0, saved);
                if (wait_press() == USE) continue;
                do
                    kb_Scan();
                while (input() != IDLE);
                last = clock();
                dirty = true;
                break;
            }
            if (finished) break;
            continue;
        }
        enum Action key = input();
        clock_t now = clock();
        bool blink = (now >> 12) != (last >> 12);
        static unsigned fraction;
        uint32_t elapsed = (now - last) * 1000UL + fraction;
        unsigned ms = elapsed / CLOCKS_PER_SEC;
        fraction = elapsed % CLOCKS_PER_SEC;
        last = now;
        if (ms) {
            dirty |= advance_time(ms, key != IDLE);
        }
        bool world = archive.page == CLOSED && level.stage <= RUN;
        enum Action turn = IDLE;
        if (world && key != SECOND && key != USE) {
            unsigned arrows = kb_Data[7];
            if (arrows & kb_Left)
                turn = LEFT;
            else if (arrows & kb_Right)
                turn = RIGHT;
            if (key == LEFT || key == RIGHT) key = IDLE;
        }
        if (pressed(&steering, turn, now, 11)) {
            act(turn);
            dirty = true;
        }
        unsigned rate = archive.page == CLOSED && (key == FORWARD || key == BACK) ? (world ? 10 : 6) : 0;
        if (pressed(&movement, key, now, rate)) {
            act(key);
            dirty = true;
        }
        if (archive.page == CLOSED && (level.stage == VOID || level.stage == WON)) {
            erase_game();
            ending();
            do
                kb_Scan();
            while (input() != IDLE);
            do
                kb_Scan();
            while (input() == IDLE);
            break;
        }
        if (level.stage == INTRO && player.coffee == REFILLED && blink) dirty = true;
        if (blink && archive.page == CLOSED && level.hunter && animate_threat()) dirty = true;
        if (dirty) render();
        dirty = false;
        delay(5);
    }
    gfx_End();
    return 0;
}
