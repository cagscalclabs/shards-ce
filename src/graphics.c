#include <stdint.h>
#include <sys/util.h>
#include "graphics.h"

/** –– Ceiling Color Groups –––––––––––––––––––––––––––– */
uint8_t ceiling_general[] = {

};

/** –– Wall Color Groups –––––––––––––––––––––––––––– */
uint8_t walls_level0[] = {

};

uint8_t walls_plants[] = {

};

uint8_t walls_pools[] = {

};

uint8_t walls_industrial[] = {

};

uint8_t walls_stone[] = {

};

uint8_t walls_wooden[] = {

};

uint8_t walls_tech[] = {

};

uint8_t walls_glitch[] = {

};

uint8_t walls_void[] = {

};

/** –– Floor Color Groups –––––––––––––––––––––––––––– */
uint8_t floor_level0[] = {

};

uint8_t floor_plants[] = {

};

uint8_t floor_pools[] = {

};

uint8_t floor_industrial[] = { // stone could be share this floor type

};

uint8_t floor_wooden[] = {

};

uint8_t floor_tech[] = {

};

uint8_t floor_glitch[] = {

};

uint8_t floor_void[] = {

};

uint8_t colorlist_select(struct ColorList *colorlist) {
    if (!colorlist->probs)
        return colorlist->colors[random() % colorlist->count];
    for (int8_t i = colorlist->count - 1; i > 0; i--) {
        if (random() % 100 < colorlist->probs[i])
            return colorlist->colors[i];
    }
    return colorlist->colors[0];
}