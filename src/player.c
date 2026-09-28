#include <stdint.h>
#include "player.h"

struct Player player = {0};

void player_init(struct Player *player)
{
    // set player defaults
}

void player_load(struct Player *player,
                 struct Player *saved_player)
{
    memcpy(player, saved_player, sizeof(struct Player));
}

void player_move_fn(uint8_t direction)
{
}

void player_turn_fn(uint8_t direction)
{
}

void player_interact_fn(void)
{
}