#include "stairs.h"
#include "events.h"
#include "library.h"
#include <string.h>

struct Staircase stairs;
static const char *const keys[] = {"DUSK", "ECHO", "MOTH", "LIFT", "LAMP", "VOID", "HUSH", "DEEP"};
static const char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";

void puzzle_init(void) {
    stairs = (struct Staircase){.guess = "AAAA"};
    stairs.key = roll(8);
    do
        stairs.target = random_byte();
    while (!stairs.target);
}

const char *puzzle_key(bool real) { return keys[stairs.key ^ (real ? 0 : 1)]; }

// Vigenere over 36 symbols. Spaces and punctuation do not consume key letters.
static void transform(const char *src, char *out, const char *key, bool encrypt) {
    unsigned i = 0;
    while (*src) {
        const char *symbol = strchr(alphabet, *src);
        if (symbol) {
            int shift = key[i++ & 3] - 'A';
            *out = alphabet[(symbol - alphabet + 36 + (encrypt ? shift : -shift)) % 36];
        } else
            *out = *src;
        ++src;
        ++out;
    }
    *out = 0;
}

void cryptogram(char *encoded, char *decoded) {
    char plain[32] = "EXIT ON THE ";
    unsigned n = stairs.target;
    const char *suffix = "TH";
    if (n % 100 < 11 || n % 100 > 13) {
        if (n % 10 == 1) suffix = "ST";
        if (n % 10 == 2) suffix = "ND";
        if (n % 10 == 3) suffix = "RD";
    }
    char *p = plain + sizeof("EXIT ON THE ") - 1;
    if (n >= 100) *p++ = '0' + n / 100;
    if (n >= 10) *p++ = '0' + n / 10 % 10;
    *p++ = '0' + n % 10;
    *p++ = suffix[0];
    *p++ = suffix[1];
    strcpy(p, " FLOOR.");
    transform(plain, encoded, puzzle_key(true), true);
    transform(encoded, decoded, stairs.guess, false);
}

void stair_action(enum Action action) {
    if (level.stage == END) {
        if (action == USE) enter(STAIRS);
        return;
    }
    if (stairs.panel == CONFIRM) {
        if (action == BACK || action == SECOND)
            stairs.panel = LANDING;
        else if (action == USE) {
            if (stairs.floor == stairs.target) {
                player.coffee = FULL;
                enter(WON);
                message = "The coffee is still warm.";
            } else
                enter(VOID);
        }
        return;
    }
    if (action == SECOND) {
        stairs.panel = stairs.panel == LANDING ? DECODE : LANDING;
    } else if (stairs.panel == DECODE) {
        if (action == LEFT || action == RIGHT)
            stairs.cursor = (stairs.cursor + (action == LEFT ? 3 : 1)) & 3;
        if (action == FORWARD || action == BACK) {
            char *c = &stairs.guess[stairs.cursor];
            *c = 'A' + (*c - 'A' + (action == FORWARD ? 1 : 25)) % 26;
        }
        if (action == USE) stairs.note = (stairs.note + 1) % (archive.count + 1);
    } else {
        if (action == FORWARD) ++stairs.floor;
        if (action == BACK) --stairs.floor;
        if (action == USE) stairs.panel = CONFIRM;
    }
}
