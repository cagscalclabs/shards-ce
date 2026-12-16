#pragma once
#include "player.h"

// The last room. A keypad beside a glitched door, three lights, three tries.
enum { CODE_DIGITS = 4, FIREWALL_LAMPS = 3, CIPHER_LENGTH = 13 };
struct Firewall {
    uint8_t key, code[CODE_DIGITS], entry[CODE_DIGITS];
    uint8_t cursor, lamps, open, unlocked;
};
extern struct Firewall firewall;
extern const uint16_t firewall_lamp[FIREWALL_LAMPS];
void firewall_init(void);
void firewall_action(enum Action action);
// The four-letter key, or a plausible wrong one for false clues.
const char *cipher_key(bool real);
// "CODE IS 1234" and its encryption. Buffers hold CIPHER_LENGTH bytes.
void plaintext(char *out);
void ciphertext(char *out);
