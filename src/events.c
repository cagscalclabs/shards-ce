#include "events.h"
#include "camera.h"
#include "entities.h"
#include "library.h"

const char *message;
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
    if (level.stage == RUN) return 0;
    if (level.stage == ZERO) return stillness();
    if (!level.hunter) return 0;
    unsigned d = distance_to_hunter();
    return 1 + (player.lost >= 5) + (d <= 64) + (d <= 16);
}

const char *notice(void) {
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
    if (level.stage == ZERO) {
        switch (stillness()) {
        case 2:
            return "Lighting control: no motion detected.";
        case 3:
            return "Occupancy revised from 1 to 0.";
        case 4:
            return "Please stand clear of the doors.";
        default:
            return message;
        }
    }
    if (level.stage == RUN) {
        if (level.map[player.pos + ahead()]) return "Turn! Follow the cyan needle.";
        return "RUN     Recover all seven pieces.";
    }
    if (level.hunter) {
        unsigned d = distance_to_hunter();
        if (d <= 16) return "Two occupants. One badge.";
        if (d <= 64) return "Motion detected on this floor.";
        if (floor_ms >= 4000 && floor_ms < 9500) return reports[level.stage - FIRST];
        if (floor_ms >= 9500 && floor_ms < 14500) {
            static const char *const hints[] = {"Shadow: keep moving.", "Observer: keep it in sight.",
                                                "Listener: let your footsteps fade.",
                                                "Mimic: trust the cyan needle."};
            return hints[threat()];
        }
    }
    return message;
}

void enter(uint8_t stage) {
    level.stage = stage;
    idle_ms = floor_ms = chase_ms = 0;
    silence_ms = 3000;
    generate();
    message = "";
    if (stage == INTRO) message = "Make coffee. ENTER to interact.";
    if (stage == ZERO) {
        message = !player.returns       ? "Every step takes you deeper"
                  : player.returns == 1 ? "Where would a minute of silence lead?"
                                        : "Stay still. Touch nothing for a minute.";
    }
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
    message = "Cyan: shard     Gold: Trace";
}

bool advance_time(unsigned ms, bool active) {
    if (archive.page != CLOSED) return false;
    if (level.stage == ZERO) {
        unsigned before = stillness();
        idle_ms = active ? 0 : idle_ms + ms;
        if (idle_ms >= 60000) {
            enter(END);
            return true;
        }
        return before != stillness();
    } else if (level.hunter) {
        bool refresh = false;
        if (floor_ms < 14500) {
            unsigned before = floor_ms;
            floor_ms += ms;
            refresh = (before < 4000 && floor_ms >= 4000) || (before < 9500 && floor_ms >= 9500) ||
                      floor_ms >= 14500;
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
        return refresh;
    }
    return false;
}
