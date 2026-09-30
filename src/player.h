#ifndef PLAYER_H
#define PLAYER_H

#include <stdint.h>
#include "coordinates.h"

struct Player
{
    vector_t pos;
    struct
    {
        uint8_t shards;
        uint24_t sanity;
    } sanity;
};
extern struct Player player;

#endif