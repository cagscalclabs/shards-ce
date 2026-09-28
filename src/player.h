#ifndef PLAYER_H
#define PLAYER_H

#include <stdint.h>
#include "coordinates.h"

struct Player
{
    struct vector pos;
    void (*move)(uint8_t);
    void (*turn)(uint8_t);
    void (*interact)(void);
    struct Sanity
    {
        uint8_t shards;
        uint24_t sanity;
    } sanity;
};
extern struct Player player;

enum _player_move_direction {
    PLAYER_MOVE_FORWARD,
    PLAYER_MOVE_BACKWARD
};

enum _player_turn_direction {
    PLAYER_TURN_LEFT,
    PLAYER_TURN_RIGHT
};

void player_move_fn(uint8_t direction);
void player_turn_fn(uint8_t direction);
void player_interact_fn(void);


#endif