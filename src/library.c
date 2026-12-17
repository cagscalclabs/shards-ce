#include "library.h"
#include "events.h"
#include "firewall.h"
#include "tasks.h"
#include <string.h>

struct Archive archive;
struct Journey journey;

// Nine plain statements about the cipher, then eight about the way
// through, told slant. Every true one's false twin sits CLUE_PAIRS places later.
static const char *const clues[CLUES] = {
    "The key has four letters.",
    "Each letter shifts by its key letter.",
    "After Z come the digits 0 to 9.",
    "Spaces do not use up the key.",
    "The message begins with CODE.",
    NULL,
    "A in the key means no shift.",
    "Subtract the key to read it.",
    "The key repeats from its start.",
    "To walk or not to walk on zero, that is the question.",
    "Sanity comes and goes in shards, the truth they awards.",
    "When touched by another, yourself moves farther.",
    "Regain shards to return to zero.",
    "Exit where you started, or exit after running.",
    "Lose seven and run; lose eight and be none.",
    "Every floor keeps count; walk past it and it breaks.",
    "The Library weighs each truth, and sometimes takes its fee in you.",
    // The false twins.
    "The key has five letters.",
    "Every letter shifts the same amount.",
    "Digits are never shifted.",
    "Spaces use up a key letter.",
    "The message begins with EXIT.",
    NULL,
    "A in the key shifts by one.",
    "Add the key again to read it.",
    "The key runs backward on each pass.",
    "On zero, only those who walk will ever leave.",
    "The fewer shards you hold, the truer what you're told.",
    "When touched by another, a lost piece you recover.",
    "Regain shards to fall deeper below.",
    "Never exit where you started; only the Void lets you out.",
    "Lose seven and rest; lose eight and be blessed.",
    "Walk on forever; no floor keeps count.",
    "The Library judges for free, and never takes a thing.",
};

bool truthful(uint8_t id) { return id < CLUE_PAIRS; }

const char *trace_text(uint8_t id) {
    static char key_note[] = "The key is ____.";
    if (clues[id]) return clues[id];
    memcpy(key_note + 11, cipher_key(truthful(id)), 4);
    return key_note;
}

// Signed reliability is (4 - missing) / 3. Map [-1, 1] to sixths.
unsigned truth_sixths(void) { return 7 - player.lost; }

void read_trace(void) {
    archive.trace = 0;
    // Reject the uneven tail of a byte before taking modulo six.
    unsigned die;
    do {
        die = random_byte();
    } while (die >= 252);
    unsigned id = roll(CLUE_PAIRS);
    if (die % 6 >= truth_sixths()) id += CLUE_PAIRS;
    unsigned i = 0;
    while (i < archive.count && archive.log[i] != id)
        ++i;
    if (i == archive.count) ++archive.count;
    archive.log[i] = id;
    archive.index = i;
    archive.topic = VERIFY;
    archive.page = READING;
}

struct Entry {
    const char *name, *text;
};
static const struct Entry floors[] = {{"Level 0", "No hostile occupants on file."},
                                      {"The Library", "Charges follow you back to your floor."},
                                      {"The Void", "Eight missing pieces. No return."},
                                      {"The End", "Its terminal keeps everything you found."},
                                      {"The Firewall", "Three lights. Three tries."},
                                      {"Fractured floors", "Each sets one task. Its hint comes early."},
                                      {"Overgrowth", "Caverns. Mimics nest in the roots."},
                                      {"Pump Room", "Pipes and flickering service halls."},
                                      {"Still Water", "Open water halls. Watch the pillars."},
                                      {"Service Tunnels", "Dark, narrow and long. Keep moving."},
                                      {"The Atrium", "Columns in rows. Something watches."},
                                      {"Cold Storage", "Rooms behind rooms. Keep the door."},
                                      {"Power Plant", "Dark corridors. The lights fail often."},
                                      {"The Quarry", "Black caverns. Shards hide in pockets."},
                                      {"Night Shift", "Office suites. It sees you work."},
                                      {"Boiler Room", "Long halls between hot rooms."},
                                      {"Pool Rooms", "Bright tile and open water."},
                                      {"Old Timber", "Rooms joined by creaking halls."},
                                      {"Signal Lost", "Static in the walls and in the lights."},
                                      {"Sea Floor", "Deep, dark caves. Listen first."},
                                      {"The Annex", "Suites and colonnades. Anything lives here."},
                                      {"Afterimage", "Never the same twice."}};
static const struct Entry entities[] = {
    {"The shadow / pursuit", "It follows corridors, even in darkness."},
    {"The shadow / speed", "Each missing piece speeds it up."},
    {"The shadow / contact", "Contact fractures your sanity."},
    {"Observer", "Keep it in view. Walls break the gaze."},
    {"Listener", "Stop walking. Let your steps fade."},
    {"Mimic", "Look for red inside the glass."},
    {"Mimic / reach", "Missing pieces widen its hunting range."}};
static unsigned entries(void) {
    if (archive.topic == FLOORS) return sizeof floors / sizeof *floors;
    if (archive.topic == ENTITIES) return sizeof entities / sizeof *entities;
    return archive.topic == VERIFY ? archive.count : 1;
}
const char *entry_name(void) {
    if (archive.topic == VERIFY) return trace_text(archive.log[archive.index]);
    if (archive.topic == LEAVE) return "Return to your floor";
    return (archive.topic == FLOORS ? floors : entities)[archive.index].name;
}
const char *entry_text(void) {
    if (archive.topic == VERIFY) return truthful(archive.log[archive.index]) ? "TRUE" : "FALSE";
    return (archive.topic == FLOORS ? floors : entities)[archive.index].text;
}

// Keep the generated walls in a bitset while the walkable Library uses
// the raycaster's map. The shard positions and step charges stay in place.
void suspend_floor(void) {
    journey.pos = player.pos;
    journey.facing = player.facing;
    journey.x = level.offset_x;
    journey.y = level.offset_y;
    memset(journey.walls, 0, sizeof journey.walls);
    for (unsigned i = 0; i < CELLS; i++)
        if (level.map[i]) journey.walls[i >> 3] |= 1u << (i & 7);
    library_room();
}

static void visit(void) {
    archive.origin = level.stage;
    archive.paused_hunter = level.hunter;
    level.hunter = 0;
    level.stage = LIBRARY;
    archive.page = CLOSED;
    suspend_floor();
    say("Consult the terminal in the center.");
}
static void resume(void) {
    for (unsigned i = 0; i < CELLS; i++)
        level.map[i] = (journey.walls[i >> 3] >> (i & 7)) & 1;
    player.pos = journey.pos;
    player.facing = journey.facing;
    level.offset_x = journey.x;
    level.offset_y = journey.y;
    level.stage = archive.origin;
    fog_edges();
    level.hunter = archive.paused_hunter;
    archive.origin = archive.paused_hunter = 0;
    archive.page = CLOSED;
    say("The room is just as I left it.");
}
static void query(void) {
    bool verify = archive.topic == VERIFY;
    player.steps += verify ? VERIFY_COST : LOOKUP_COST;
    if (verify) archive.verified[archive.log[archive.index]] = 1;
    archive.broken = (verify && roll(4) == 0) || player.steps >= level.budget;
    if (archive.broken) {
        resume();
        fracture();
    }
    archive.page = RESPONSE;
}

// The patient path out of Level 0 recovers nothing on the floors, so the
// terminal says enough to begin: what kind of puzzle, the first word, the
// key's shape and the alphabet. Each lands in the journal
// as a clue already judged true. Subtracting the key and the handling of
// spaces are left to work out.
const uint8_t release_clues[RELEASE_CLUES] = {4, 0, 8, 2};

static void release(void) {
    for (unsigned k = 0; k < RELEASE_CLUES; k++) {
        uint8_t id = release_clues[k];
        unsigned i = 0;
        while (i < archive.count && archive.log[i] != id)
            ++i;
        if (i == archive.count) archive.log[archive.count++] = id;
        archive.verified[id] = 1;
    }
}

bool library_action(enum Action key) {
    if (archive.page == RELEASE) {
        if (key == USE) {
            release();
            archive.page = CLOSED;
            archive.origin = 0;
            enter(END);
        }
        return true;
    }
    if (archive.page == CIPHER) {
        // The End's terminal: scroll the clue list, then close.
        if (key == FORWARD && archive.index) --archive.index;
        if (key == BACK && archive.index + 1 < archive.count) ++archive.index;
        if (key == USE || key == SECOND) archive.page = CLOSED;
        return true;
    }
    if (archive.page == CLOSED) {
        // ENTER returns to the Library once this floor's clue is in hand.
        if (key != USE || !ordinary(level.stage) || archive.trace || level.progress != DONE || !archive.count ||
            rifting() || forest())
            return false;
        archive.topic = VERIFY;
        archive.index = archive.count - 1;
        visit();
    } else if (archive.page == READING) {
        // The last page read, the wood lets you go.
        if ((key == USE || key == BACK) && forest() && level.progress == DONE && !rifting()) {
            archive.page = CLOSED;
            begin_rift(RIFT_PASSAGE);
            return true;
        }
        // Mid-rift the floor is already going: the page only closes.
        if (key == USE && (!ordinary(level.stage) || archive.trace || rifting()))
            archive.page = CLOSED;
        else if (key == USE)
            visit();
        else if (key == BACK) {
            archive.page = CLOSED;
            if (!archive.trace && ordinary(level.stage) && !rifting())
                say("ENTER revisits the Library.");
        }
    } else if (archive.page == RESPONSE) {
        if (key == USE) archive.page = archive.broken ? CLOSED : CATALOG;
    } else if (key == FORWARD || key == BACK) {
        archive.topic = (archive.topic + (key == FORWARD ? 3 : 1)) % 4;
        archive.index = 0;
    } else if (key == LEFT || key == RIGHT) {
        unsigned n = entries();
        archive.index = (archive.index + (key == LEFT ? n - 1 : 1)) % n;
    } else if (key == USE) {
        if (archive.topic == LEAVE)
            resume();
        else
            query();
    }
    return true;
}
