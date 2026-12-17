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
    // Set down the mug and stand back a little, so the desk fills the view
    // with the office around it. Then look left toward the window.
    player.coffee = SIGHTING;
    desk_view();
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
            player.facing = 15 - (scene_ms - 900) / 149;
        else if (scene_ms < 3000)
            player.facing = GLANCE;
        else if (scene_ms < 4040)
            player.facing = GLANCE + (scene_ms - 3000) / 149;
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
// calm_ms counts since the view last brightened or dimmed for either.
static unsigned flicker_ms, stutter_ms, pick_ms, calm_ms;
static bool flicker_dark, stutter_dark;
static uint8_t pick;
static unsigned glimmer(unsigned limit) {
    static uint16_t state = 0x2f6b;
    state = state * 25173 + 13849;
    return (state >> 4) % limit;
}

// Whatever shares the floor shows in the ceiling lamps: one in four stutters
// while it waits, two in four once it is on the move.
unsigned stirring(void) {
    if (!ordinary(level.stage) || !level.hunter) return 0;
    return hunter_moves(silence_ms) ? 2 : 1;
}

bool stuttering(void) { return stutter_dark && stirring(); }

bool lamp_dark(unsigned tile) {
    unsigned n = stutter_dark ? stirring() : 0;
    // Lamps hang one per tile, so any four in a row hold each residue once.
    return n && ((tile % SIZE + tile / SIZE + pick) & 3) < n;
}

unsigned light_loss(void) {
    if (level.stage == INTRO && player.coffee == SIGHTING && scene_ms >= 2080 && scene_ms < 2340)
        return 2;
    if (distorted()) {
        // Three dark beats and a dim spell in each 6.4 s loop, every state
        // held at least FLASH_HOLD.
        unsigned t = scene_ms;
        if ((t >= 160 && t < 160 + FLASH_HOLD) || (t >= 800 && t < 800 + FLASH_HOLD) ||
            (t >= 4000 && t < 4000 + FLASH_HOLD))
            return 3;
        return t >= 2880 && t < 4000 ? 2 : 1;
    }
    if (level.stage == FIREWALL)
        return (firewall.lamps != 7) + (firewall.lamps < 3) + (firewall.lamps == 1);
    if (level.stage == RUN) return 0;
    if (level.stage == ZERO) return stillness();
    if (!ordinary(level.stage)) return 0;
    if (lights_out()) return 4;
    unsigned loss = (level.light & 3) + 2 * flicker_dark;
    // A stuttering lamp takes some of the room's light with it: a little
    // while the occupant waits, more once it hunts.
    if (stutter_dark) loss += stirring();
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
    return forest() ? "No floor plan shows trees." : reports[level.stage - FIRST];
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
    // One dip before each step down, not a stutter.
    if (into >= VOID_STEP - 2 * FLASH_HOLD && into < VOID_STEP - FLASH_HOLD) return light[k + 1];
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

// After a while on a floor, a token you lack turns up close by, though
// never with the occupant close.
static unsigned wander_ms;
static bool offered;
static void offer_token(unsigned ms) {
    if (offered || level.token || player.tokens == TOKENS) return;
    if (wander_ms < TOKEN_WAIT) {
        wander_ms += ms;
        return;
    }
    if (level.hunter && distance_to_hunter() <= 64) return;
    unsigned tile = near_tile(3, 6);
    if (!tile) return;
    uint8_t missing = TOKENS & ~player.tokens;
    level.token_kind = missing == TOKENS ? (glimmer(2) ? DECODER : SEEKER) : missing;
    level.token = tile;
    offered = true;
    say("A token to guide your way appears nearby.");
}

void resume_scene(void) {
    void_ms = wander_ms = 0;
    offered = false;
    queued = NULL;
    idle_ms = floor_ms = chase_ms = scene_ms = proximity = flicker_ms = pick_ms = 0;
    stutter_ms = 2 * FLASH_HOLD + glimmer(1500);
    calm_ms = FLASH_HOLD;
    flicker_dark = stutter_dark = hinted = reported = false;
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

// The rift between floors. A fracture first holds still on a thought, then
// glitch lines build until they fill the screen. The floor changes behind
// them, and they clear. The escape through the Firewall's door does the same
// without the pause, and lands back at the desk.
// Caught, you turn and see it first.
enum { RIFT_HOLD = 1600, RIFT_LOOK = 1100, RIFT_RISE = 1500, RIFT_FALL = 1500 };
static uint8_t rift_kind;
static unsigned rift_ms;
static const char found[] = "Something found you. It takes a piece.";

static unsigned rift_peak(void) {
    return (rift_kind == RIFT_FRACTURE ? RIFT_HOLD : rift_kind == RIFT_GRAB ? RIFT_LOOK : 0) + RIFT_RISE;
}

void begin_rift(enum Rift kind) {
    rift_kind = kind;
    rift_ms = 0;
    queued = NULL;
    if (kind == RIFT_FRACTURE) say(lost_thought());
    if (kind == RIFT_GRAB) {
        // A cut: you are already looking back at it.
        if (level.hunter && level.hunter != player.pos) {
            int dx = (int)(level.hunter % SIZE) - (int)(player.pos % SIZE);
            int dy = (int)(level.hunter / SIZE) - (int)(player.pos / SIZE);
            int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
            player.facing = ax >= ay ? (dx > 0 ? 8 : 24) : (dy > 0 ? 16 : 0);
        }
        // What you see is what it really is.
        if (threat() == MIMIC) level.revealed = 1;
        say(found);
    }
}

enum Rift rift(void) { return rift_kind; }

unsigned rift_elapsed(void) { return rift_ms; }

bool rifting(void) { return rift_kind != 0; }

unsigned rift_cover(void) {
    if (!rift_kind) return 0;
    unsigned peak = rift_peak(), start = peak - RIFT_RISE;
    if (rift_ms < start) return 0;
    if (rift_ms < peak) return (rift_ms - start) * 256u / RIFT_RISE;
    unsigned left = rift_ms - peak;
    return left >= RIFT_FALL ? 0 : (RIFT_FALL - left) * 256u / RIFT_FALL;
}

static void rift_time(unsigned ms) {
    unsigned peak = rift_peak(), before = rift_ms;
    rift_ms += ms;
    if (before < peak && rift_ms >= peak) {
        uint8_t kind = rift_kind;
        if (kind == RIFT_FRACTURE) {
            fracture();
            // The thought came before; now just say where this is.
            queued = NULL;
            if (ordinary(level.stage)) say(floor_name(level.stage));
        } else if (kind == RIFT_GRAB) {
            // Taken. If you carry a token, it may take that too. The words
            // stay through the tear, then the floor's name.
            if (player.tokens) {
                uint8_t gone = player.tokens == TOKENS ? (roll(2) ? DECODER : SEEKER) : player.tokens;
                player.tokens &= ~gone;
            }
            fracture();
            if (ordinary(level.stage)) {
                say(found);
                queued = floor_name(level.stage);
            }
        } else if (kind == RIFT_PASSAGE) {
            // The wood or the Library lets you go somewhere else, and takes
            // nothing. Steps spent judging clues come along.
            bool wood = forest();
            unsigned charges = level.stage == LIBRARY ? player.steps : 0;
            if (wood && drifted()) {
                arrive_library();
            } else {
                uint8_t from = level.stage, next;
                do
                    next = FIRST + roll(16);
                while (next == from);
                // Never straight back into the trees.
                do
                    enter(next);
                while (wood && forest());
                player.steps = charges;
                say(floor_name(level.stage));
            }
        } else {
            player.coffee = FULL;
            enter(WON);
            say("Am I back? The coffee is still warm.");
        }
        // The Void makes its own entrance.
        rift_kind = level.stage == VOID ? 0 : kind;
        rift_ms = peak;
    }
    if (rift_kind && rift_ms >= peak + RIFT_FALL) rift_kind = 0;
}

void enter(uint8_t stage) {
    level.stage = stage;
    generate();
    resume_scene();
}

// Each new floor makes the Library a tenth likelier to come instead, and
// a visit sets the odds back to a tenth.
bool drifted(void) {
    if (roll(10) < player.drift) {
        player.drift = 1;
        return true;
    }
    if (player.drift < 10) ++player.drift;
    return false;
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
    // Not on the way off Level 0, with nothing yet to judge.
    if (level.stage != LIBRARY && level.stage != ZERO && drifted()) {
        arrive_library();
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
    if (rift_kind) {
        // Everything else holds still while the floor changes.
        rift_time(ms);
        return true;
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
        uint16_t token = level.token;
        offer_token(ms);
        refresh |= token != level.token;
        // A change due within FLASH_HOLD of the last one waits its turn.
        if (calm_ms < 60000) calm_ms += ms;
        if (level.light & FLICKER) {
            if (ms < flicker_ms) {
                flicker_ms -= ms;
            } else if (calm_ms >= FLASH_HOLD) {
                flicker_dark = !flicker_dark;
                flicker_ms = flicker_dark ? FLASH_HOLD + glimmer(300) : 900 + glimmer(4500);
                calm_ms = 0;
                refresh = true;
            } else {
                flicker_ms = 0;
            }
        }
        // The lamps that stutter for an occupant change every few seconds.
        if (level.hunter) {
            if (ms >= pick_ms) {
                pick = (pick + 1 + glimmer(3)) & 3; // never the same ones twice
                pick_ms = 2500 + glimmer(2500);
                refresh |= stutter_dark;
            } else
                pick_ms -= ms;
            if (ms < stutter_ms) {
                stutter_ms -= ms;
            } else if (calm_ms >= FLASH_HOLD) {
                stutter_dark = !stutter_dark;
                stutter_ms = stutter_dark ? FLASH_HOLD + glimmer(200) : 2 * FLASH_HOLD + glimmer(1000);
                calm_ms = 0;
                refresh = true;
            } else {
                stutter_ms = 0;
            }
        } else if (stutter_dark && calm_ms >= FLASH_HOLD) {
            // Gone: the lamps settle, after a lit spell should it come back.
            stutter_dark = false;
            stutter_ms = 2 * FLASH_HOLD + glimmer(1500);
            calm_ms = 0;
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
                if (forest())
                    say(zone == 2 ? "It is right here." : "A branch snaps nearby.");
                else
                    say(zone == 2 ? "Two occupants. One badge." : "Motion detected on this floor.");
                refresh = true;
            }
            proximity = zone;
        } else if (!level.progress) {
            // Level !'s chaser waits until you run, or until you see it.
            if (player.steps < RUN_WAKE_STEPS && !can_see_hunter()) return refresh;
            level.progress = 1;
            chase_ms = 0;
        }
        glide_tick(ms);
        if (silence_ms < 3000) silence_ms += ms;
        if (!hunter_moves(silence_ms)) {
            chase_ms = 0;
            return refresh;
        }
        // Close enough, a Mimic drops its disguise, and keeps it off.
        if (threat() == MIMIC && !level.revealed) {
            static const char *const unmasked[GUISES] = {
                "The shard opens an eye.", "The printout unfolds. It was never paper.",
                "That token was never yours to take.", "That token was never yours to take."};
            level.revealed = 1;
            say(unmasked[level.guise]);
            refresh = true;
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
