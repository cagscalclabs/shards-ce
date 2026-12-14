#include <string.h>
#include "firewall.h"
#include "events.h"

struct Firewall firewall;
// Nearest the keypad first. The furthest lit lamp fails first.
const uint16_t firewall_lamp[FIREWALL_LAMPS] = {AT(15, 9), AT(15, 11), AT(15, 13)};
static const char *const keys[] = {"DUSK", "ECHO", "MOTH", "LIFT", "LAMP", "VOID", "HUSH", "DEEP",
                                   "MIST", "HALO", "RUST", "WICK", "SILT", "TOLL", "GLOW", "FERN"};
static const char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";

void firewall_init(void) {
    firewall = (struct Firewall){.lamps = (1u << FIREWALL_LAMPS) - 1};
    firewall.key = roll(16);
    for (unsigned i = 0; i < CODE_DIGITS; i++)
        firewall.code[i] = roll(10);
}

const char *cipher_key(bool real) { return keys[firewall.key ^ (real ? 0 : 1)]; }

void plaintext(char *out) {
    memcpy(out, "CODE IS ", 8);
    for (unsigned i = 0; i < CODE_DIGITS; i++)
        out[8 + i] = '0' + firewall.code[i];
    out[12] = 0;
}

// Vigenere over A-Z then 0-9. Spaces do not use up key letters.
void ciphertext(char *out) {
    plaintext(out);
    const char *key = cipher_key(true);
    unsigned k = 0;
    for (char *c = out; *c; c++) {
        const char *symbol = strchr(alphabet, *c);
        if (!symbol) continue;
        *c = alphabet[(symbol - alphabet + key[k++ & 3] - 'A') % 36];
    }
}

static unsigned furthest_lamp(void) {
    unsigned best = 0, far = 0;
    for (unsigned i = 0; i < FIREWALL_LAMPS; i++) {
        if (!((firewall.lamps >> i) & 1)) continue;
        int x = (int)(firewall_lamp[i] % SIZE) - (int)(player.pos % SIZE);
        int y = (int)(firewall_lamp[i] / SIZE) - (int)(player.pos / SIZE);
        unsigned d = x * x + y * y;
        if (d >= far) {
            far = d;
            best = i;
        }
    }
    return best;
}

void firewall_action(enum Action action) {
    uint8_t *digit = &firewall.entry[firewall.cursor];
    switch (action) {
    case LEFT:
    case RIGHT:
        firewall.cursor = (firewall.cursor + (action == LEFT ? CODE_DIGITS - 1 : 1)) % CODE_DIGITS;
        break;
    case FORWARD:
    case BACK:
        *digit = (*digit + (action == FORWARD ? 1 : 9)) % 10;
        break;
    case SECOND:
        firewall.open = 0;
        break;
    case USE:
        firewall.open = 0;
        if (!memcmp(firewall.entry, firewall.code, CODE_DIGITS)) {
            player.coffee = FULL;
            enter(WON);
            say("The coffee is still warm.");
            return;
        }
        firewall.lamps &= ~(1u << furthest_lamp());
        if (!firewall.lamps) {
            enter(VOID);
            return;
        }
        say(firewall.lamps == 1 ? "ACCESS DENIED. One light left." : "ACCESS DENIED. A light dies.");
        break;
    default:
        break;
    }
}
