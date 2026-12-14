#include <stddef.h>
#include "events.h"
#include "entities.h"
#include "library.h"
#include "tasks.h"
#include "firewall.h"

static const char *message = "";
static unsigned remaining; // Visible gameplay milliseconds, paused in the terminal.
static unsigned scene_ms, proximity;

void say(const char *text) {
    message = text;
    remaining = *text ? 5000 : 0;
}

const char *notice(void) { return message; }
unsigned caption_light(void) { return remaining >= 600 ? 4 : (remaining + 149) / 150; }

void begin_sighting(void) {
    // Lean in to set down the mug, then look left toward the window.
    player.coffee = SIGHTING;
    player.pos = AT(5, 12);
    level.offset_x = level.offset_y = 0;
    player.facing = 16;
    scene_ms = 0;
    say("");
}

bool at_window(void) { return player.coffee == SIGHTING && scene_ms >= 1100 && scene_ms < 2080; }
bool cup_full(void) { return level.stage == WON || (player.coffee == SIGHTING && scene_ms < 2500); }
unsigned ripple(void) {
    static const unsigned wave[] = {0, 1, 2, 3, 4, 3, 2, 1};
    return wave[(scene_ms / 160) & 7];
}

static bool office_time(unsigned ms) {
    unsigned before = scene_ms;
    if (player.coffee == SIGHTING) {
        scene_ms += ms;
        if (scene_ms >= 5200) {
            player.facing = 16;
            player.coffee = SPILLED;
            scene_ms = 0;
            say("...I just filled it.");
        } else if (scene_ms < 900)
            player.facing = 16;
        else if (scene_ms < 1940)
            player.facing = 15 - (scene_ms - 900) / 130;
        else if (scene_ms < 3000)
            player.facing = 8;
        else if (scene_ms < 4040)
            player.facing = 8 + (scene_ms - 3000) / 130;
        else
            player.facing = 16;
        return before / 130 != scene_ms / 130 || !scene_ms;
    }
    if (!distorted()) return false;
    scene_ms = (scene_ms + ms) % 6400;
    return before / 160 != scene_ms / 160;
}

const char *const poem[8] = {"As the darkness closes around you...",
                             "You find yourself strangely at peace.",
                             "You can't remember",
                             "what you were running from.",
                             "You can't remember why you were running.",
                             "There is no reality.",
                             "There is only...",
                             "Void."};
static uint32_t idle_ms;
static unsigned chase_ms;
static unsigned floor_ms;
static bool hinted, reported;
static unsigned silence_ms;
void footstep(void) { silence_ms = 0; }

// The building stops registering a motionless occupant. No threats on Zero.
static unsigned stillness(void) {
    return (idle_ms >= 14000) + (idle_ms >= 32000) + (idle_ms >= 46000) + (idle_ms >= 55000);
}

static unsigned distance_to_hunter(void) {
    int x = (int)(player.pos % SIZE) - (int)(level.hunter % SIZE);
    int y = (int)(player.pos / SIZE) - (int)(level.hunter / SIZE);
    return x * x + y * y;
}

// Cosmetic flicker uses its own generator so it never shifts the floors.
static unsigned flicker_ms;
static bool flicker_dark, stutter;
static unsigned glimmer(unsigned limit) {
    static uint16_t state = 0x2f6b;
    state = state * 25173 + 13849;
    return (state >> 4) % limit;
}

unsigned light_loss(void) {
    if (level.stage == INTRO && player.coffee == SIGHTING && scene_ms >= 2080 && scene_ms < 2340)
        return 2;
    if (distorted()) {
        unsigned tick = scene_ms / 160;
        if (tick == 1 || tick == 4 || tick == 25) return 3;
        return tick >= 18 && tick <= 24 ? 2 : 1;
    }
    if (level.stage == FIREWALL)
        return (firewall.lamps != 7) + (firewall.lamps < 3) + (firewall.lamps == 1);
    if (level.stage == RUN) return 0;
    if (level.stage == ZERO) return stillness();
    if (!ordinary(level.stage)) return 0;
    if (lights_out()) return 4;
    unsigned loss = (level.light & 3) + 2 * flicker_dark;
    if (level.hunter) {
        unsigned d = distance_to_hunter();
        loss += (player.lost >= 5) + (d <= 64) + (d <= 16);
    }
    return loss > 4 ? 4 : loss;
}

static const char *report(void) {
    static const char *const reports[] = {"Roots detected above the ceiling.",
                                          "Pump running. Intake sealed.",
                                          "Water level rising on the floor above.",
                                          "Maintenance crew overdue by 19 years.",
                                          "Skylight depth exceeds sensor range.",
                                          "Cold room unlocked from inside.",
                                          "Power draw continues after isolation.",
                                          "Excavation resumed below foundation.",
                                          "Your shift ended yesterday.",
                                          "Boiler pressure rising. Tank empty.",
                                          "Pool closed. Lane counter active.",
                                          "Load on rafters increasing.",
                                          "Intercom receiving its own reply.",
                                          "Surface beacon out of range.",
                                          "This wing was demolished.",
                                          "Camera delay exceeds recording time."};
    return reports[level.stage - FIRST];
}

// Called for new floors and after Continue. Old single-room saves need
// the new doorway, with coffee progress preserved.
// ------------------------------------------------------------ the Void
// Every floor at once. The light goes in ten steps, each one faltering
// first, as if lamps were failing where there are none. Past four fifths
// dark the poem surfaces; a few seconds after the last light, it is over.
static unsigned void_ms;
enum { VOID_STEP = 4200, VOID_LIGHTS = 10, VOID_POEM = 8 * VOID_STEP, VOID_END = VOID_LIGHTS * VOID_STEP + 4000 };

unsigned void_time(void) { return void_ms; }

unsigned void_brightness(void) {
    static const uint8_t light[VOID_LIGHTS + 1] = {32, 28, 24, 21, 18, 15, 12, 9, 6, 3, 0};
    unsigned k = void_ms / VOID_STEP;
    if (k >= VOID_LIGHTS) return 0;
    unsigned into = void_ms - k * VOID_STEP;
    if (into >= VOID_STEP - 420 && (into / 70) % 2) return light[k + 1];
    return light[k];
}

unsigned void_poem(void) {
    if (void_ms < VOID_POEM) return 0;
    unsigned fade = (void_ms - VOID_POEM) / 60;
    return fade > 32 ? 32 : fade;
}

bool void_over(void) { return level.stage == VOID && archive.page == CLOSED && void_ms >= VOID_END; }

// After a fracture, a thought of your own comes first, then the floor name.
// Picked with the cosmetic generator so the floors themselves are unchanged.
static bool shaken;
static const char *queued;
static const char *lost_thought(void) {
    static const char *const thoughts[] = {
        "A piece of yourself is lost.",
        "My head hurts.",
        "Why is this place so confusing?",
        "Why do I feel like I'm losing more than my way?",
        "Something of me stayed behind.",
        "What was I just thinking about?",
        "Each time, there is a little less of me.",
        "I used to know my own name without trying.",
    };
    enum { THOUGHTS = sizeof thoughts / sizeof *thoughts };
    static unsigned last = THOUGHTS;
    unsigned pick = glimmer(THOUGHTS - (last < THOUGHTS));
    if (last < THOUGHTS && pick >= last) ++pick;
    last = pick;
    return thoughts[pick];
}

void resume_scene(void) {
    void_ms = 0;
    queued = NULL;
    idle_ms = floor_ms = chase_ms = scene_ms = proximity = flicker_ms = 0;
    flicker_dark = stutter = hinted = reported = false;
    task_reset_timers();
    silence_ms = 3000;
    say("");
    if (level.stage == INTRO) {
        if (level.map[AT(5, 11)]) {
            generate();
            if (player.coffee == REFILLED) {
                player.pos = AT(5, 5);
                player.facing = 16;
                level.map[DOOR] = 1;
            }
        }
        switch (player.coffee) {
        case EMPTY:
            say("Coffee.  ENTER to use the machine.");
            break;
        case FULL:
            say("Back to my desk.");
            break;
        case SIGHTING:
            begin_sighting();
            break;
        case SPILLED:
            say("...I just filled it.");
            break;
        case REFILLED:
            say("That door was open.");
            break;
        }
    } else if (level.stage == ZERO) {
        say(!player.returns       ? "Every step takes you deeper"
            : player.returns == 1 ? "Where would a minute of silence lead?"
                                  : "Stay still. Touch nothing for a minute.");
    } else if (level.stage == RUN)
        say("RUN");
    else if (level.stage == LIBRARY && archive.origin == ZERO && archive.page == CLOSED)
        say("The Terminal will set you free");
    else if (level.stage == END)
        // The first calm room. Say so, or players will keep distrusting the notes.
        say("Quiet here. A terminal hums in the hall.");
    else if (level.stage == FIREWALL)
        say(firewall.lamps == 7 ? "The Firewall. Three lights, three tries." : "The keypad is waiting.");
    else if (ordinary(level.stage) && shaken) {
        say(lost_thought());
        queued = floor_name(level.stage);
    } else if (ordinary(level.stage))
        say(floor_name(level.stage));
    shaken = false;
}

void enter(uint8_t stage) {
    level.stage = stage;
    generate();
    resume_scene();
}

void fracture(void) {
    if (++player.lost == MAX_LOST) {
        enter(VOID);
        return;
    }
    if (player.lost == MAX_LOST - 1 && level.stage != RUN) {
        enter(RUN);
        return;
    }
    uint8_t next;
    do
        next = FIRST + roll(16);
    while (next == level.stage);
    shaken = true;
    enter(next);
}

bool advance_time(unsigned ms, bool active) {
    static unsigned glitch_ms;
    if (archive.page == CIPHER) {
        // Redraw often enough for the ciphertext to slip now and then.
        glitch_ms += ms;
        if (glitch_ms < 140) return false;
        glitch_ms = 0;
        return true;
    }
    if (archive.page != CLOSED) return false;
    bool refresh = false;
    if (remaining) {
        if (ms >= remaining) {
            say(queued ? queued : "");
            queued = NULL;
            refresh = true;
        } else {
            unsigned before = caption_light();
            remaining -= ms;
            refresh = before != caption_light();
        }
    }
    if (level.stage == VOID) {
        unsigned before = void_ms / 80;
        void_ms += ms;
        return refresh || void_ms / 80 != before;
    }
    if (level.stage == INTRO) return office_time(ms) || refresh;
    if (level.stage == ZERO) {
        unsigned before = stillness();
        idle_ms = active ? 0 : idle_ms + ms;
        if (idle_ms >= 60000) {
            enter(LIBRARY);
            return true;
        }
        unsigned now = stillness();
        if (now != before) {
            if (now == 2) say("Lighting control: no motion detected.");
            if (now == 3) say("Occupancy revised from 1 to 0.");
            if (now == 4) say("Please stand clear of the doors.");
            if (!now && before >= 2) say("");
            refresh = true;
        }
        return refresh;
    }
    if (!ordinary(level.stage) && level.stage != RUN) return refresh;
    if (ordinary(level.stage)) {
        uint8_t stage = level.stage;
        if (task_tick(ms, active)) refresh = true;
        if (level.stage != stage || archive.page != CLOSED) return true;
        // Something else on the floor sets the lights stuttering: that is the
        // tell. Floors that always flicker stutter harder while it is here.
        bool hunted = level.hunter != 0;
        if (hunted != stutter) {
            // It has just arrived: a lit spell first, then the stutter.
            stutter = hunted;
            if (hunted) {
                flicker_ms = 250 + glimmer(1800);
                refresh |= flicker_dark;
                flicker_dark = false;
            }
        }
        if ((level.light & FLICKER) || hunted) {
            if (ms >= flicker_ms) {
                flicker_dark = !flicker_dark;
                flicker_ms = flicker_dark ? 60 + glimmer(hunted ? 160 : 300)
                                          : (hunted ? 250 + glimmer(1800) : 400 + glimmer(5000));
                refresh = true;
            } else
                flicker_ms -= ms;
        } else if (flicker_dark) {
            flicker_dark = false;
            refresh = true;
        }
        // The floor's name first, then its task, then the building's report.
        floor_ms += ms;
        if (!remaining) {
            if (!hinted && floor_ms >= 5000 && *task_hint()) {
                hinted = true;
                say(task_hint());
                refresh = true;
            } else if (!reported && floor_ms >= 20000) {
                reported = true;
                say(report());
                refresh = true;
            } else if (floor_ms >= 65000 && *task_hint()) {
                floor_ms = 20000;
                say(task_hint());
                refresh = true;
            }
        }
    }
    if (level.hunter) {
        if (level.stage != RUN) {
            unsigned d = distance_to_hunter();
            unsigned zone = d <= 16 ? 2 : d <= 64;
            if (zone > proximity && !remaining) {
                say(zone == 2 ? "Two occupants. One badge." : "Motion detected on this floor.");
                refresh = true;
            }
            proximity = zone;
        }
        if (silence_ms < 3000) silence_ms += ms;
        if (!hunter_moves(silence_ms)) {
            chase_ms = 0;
            return refresh;
        }
        chase_ms += ms;
        if (chase_ms >= pursuit_interval()) {
            chase_ms = 0;
            pursue();
            return true;
        }
    }
    return refresh;
}
