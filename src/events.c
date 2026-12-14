#include "events.h"
#include "entities.h"
#include "library.h"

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

unsigned light_loss(void) {
    if (level.stage == INTRO && player.coffee == SIGHTING && scene_ms >= 2080 && scene_ms < 2340)
        return 2;
    if (distorted()) {
        unsigned tick = scene_ms / 160;
        if (tick == 1 || tick == 4 || tick == 25) return 3;
        return tick >= 18 && tick <= 24 ? 2 : 1;
    }
    if (level.stage == RUN) return 0;
    if (level.stage == ZERO) return stillness();
    if (!level.hunter) return 0;
    unsigned d = distance_to_hunter();
    return 1 + (player.lost >= 5) + (d <= 64) + (d <= 16);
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
void resume_scene(void) {
    idle_ms = floor_ms = chase_ms = scene_ms = proximity = 0;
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
    else if (level.stage == STAIRS)
        say("2nd   Cipher plate      ENTER   Door");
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
    enter(next);
}

bool advance_time(unsigned ms, bool active) {
    if (archive.page != CLOSED) return false;
    bool refresh = false;
    if (remaining) {
        if (ms >= remaining) {
            say("");
            refresh = true;
        } else {
            unsigned before = caption_light();
            remaining -= ms;
            refresh = before != caption_light();
        }
    }
    if (level.stage == INTRO) return office_time(ms) || refresh;
    if (level.stage == ZERO) {
        unsigned before = stillness();
        idle_ms = active ? 0 : idle_ms + ms;
        if (idle_ms >= 60000) {
            enter(END);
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
    } else if (level.hunter) {
        if (level.stage != RUN) {
            unsigned d = distance_to_hunter();
            unsigned zone = d <= 16 ? 2 : d <= 64;
            if (zone > proximity && !remaining) {
                say(zone == 2 ? "Two occupants. One badge." : "Motion detected on this floor.");
                refresh = true;
            }
            proximity = zone;
            if (floor_ms < 5000) {
                floor_ms += ms;
                if (floor_ms >= 5000 && !zone && !remaining) {
                    say(report());
                    refresh = true;
                }
            }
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
