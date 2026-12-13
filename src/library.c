#include "library.h"
#include "events.h"
#include "stairs.h"
#include <string.h>

struct Archive archive;

// Keep the original 16 IDs stable for saved journals.
static const char *const clues[CLUES] = {"On Zero, a minute can open a door.",
                                         "The exit counts silence, not steps.",
                                         "On Zero, even turning resets the wait.",
                                         "The lights go out before you leave.",
                                         "No one is hunting you on Zero.",
                                         "On Zero, let the building forget you.",
                                         "The last piece takes you back to Zero.",
                                         "On Zero, leave the keys untouched.",
                                         "On Zero, the last step opens the exit.",
                                         "Keep moving until the lights go out.",
                                         "Turn once every ten seconds on Zero.",
                                         "On Zero, press ENTER when it goes dark.",
                                         "Something hunts you on Zero.",
                                         "You must be seen to leave Zero.",
                                         "The last piece seals Zero forever.",
                                         "Every dark lamp on Zero costs a shard.",
                                         NULL,
                                         "Bellaso published a cipher in 1553.",
                                         "The staircase repeats a four-letter key.",
                                         "After Z come the digits 0 through 9.",
                                         NULL,
                                         "The stair cipher is a Caesar shift.",
                                         "The stair key changes on every floor.",
                                         "Count spaces as letters on the stairs."};

bool truthful(uint8_t id) { return id < 8 || (id >= 16 && id < 20); }

const char *trace_text(uint8_t id) {
    static char key_note[] = "Stairwell key: ____";
    if (clues[id]) return clues[id];
    memcpy(key_note + sizeof key_note - 5, puzzle_key(truthful(id)), 4);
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
    unsigned id = roll(CLUES / 2);
    bool lie = die % 6 >= truth_sixths();
    if (id < 8)
        id += lie ? 8 : 0;
    else
        id += lie ? 12 : 8;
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
                                      {"The End", "The stairs begin on landing zero."},
                                      {"Infinite staircase", "Only one door returns to the office."},
                                      {"Fractured floors", "Your missing pieces travel with you."},
                                      {"Overgrowth", "Open rooms. Check the far walls."},
                                      {"Pump room", "Partitions can hide a second opening."},
                                      {"Still water", "Follow the walls to find gaps."},
                                      {"Service tunnels", "Narrow doors often lead to more doors."},
                                      {"The atrium", "Pillars block sight, not pursuit."},
                                      {"Cold storage", "Keep to the edge of the columns."},
                                      {"Substation", "Search between the four supports."},
                                      {"The quarry", "Skirt the pillars to find doors."},
                                      {"Night shift", "Clear aisles run north to south."},
                                      {"Boiler room", "Go around the ends of the aisles."},
                                      {"Pool tiles", "Gaps in the lanes make shortcuts."},
                                      {"Old timber", "Check both ends of each passage."},
                                      {"Signal lost", "Partitions alternate between rooms."},
                                      {"Sea floor", "Room edges skirt the dividers."},
                                      {"The annex", "Check behind the short walls."},
                                      {"Afterimage", "The next room reverses the divider."}};
static const struct Entry entities[] = {
    {"The shadow / pursuit", "It follows corridors, even in darkness."},
    {"The shadow / speed", "Each missing piece speeds it up."},
    {"The shadow / contact", "Contact fractures your sanity."},
    {"Observer", "Keep it in view. Walls break the gaze."},
    {"Listener", "Stop walking. Let your steps fade."},
    {"Mimic", "Red core. No cyan compass signal."},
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

// The Library opens directly at the Terminal. Suspend the floor in place.
static void visit(void) {
    archive.origin = level.stage;
    archive.paused_hunter = level.hunter;
    level.hunter = 0;
    level.stage = LIBRARY;
    archive.page = CATALOG;
}
static void resume(void) {
    level.stage = archive.origin;
    level.hunter = archive.paused_hunter;
    archive.origin = archive.paused_hunter = 0;
    archive.page = CLOSED;
    message = "Find the pieces. Avoid the shadow.";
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

bool library_action(enum Action key) {
    if (archive.page == CLOSED) {
        if (key != USE || level.stage < FIRST || level.stage > LAST || archive.trace || !archive.count)
            return false;
        archive.topic = VERIFY;
        archive.index = archive.count - 1;
        visit();
    } else if (archive.page == READING) {
        if (key == USE && (level.stage < FIRST || level.stage > LAST || archive.trace))
            archive.page = CLOSED;
        else if (key == USE)
            visit();
        else if (key == BACK) {
            archive.page = CLOSED;
            if (!archive.trace && level.stage >= FIRST && level.stage <= LAST)
                message = "ENTER revisits the Library.";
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
