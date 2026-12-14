#include <assert.h>
#include "materials.h"
#include "camera.h"
#include "events.h"

void material_tests(void) {
    build_projection();
    new_game(53);
    enter(ZERO);
    for (int angle = 0; angle < TURN; angle++) {
        player.facing = angle;
        int dx, dy;
        direction(&dx, &dy);
        int x = world_x(), y = world_y();
        act(FORWARD);
        assert(world_x() == x + dx / 2 && world_y() == y + dy / 2);
        for (int slope = -79; slope <= 79; slope += 2) {
            uint8_t face;
            unsigned h = cast_ray(dx - dy * slope / 100, dy + dx * slope / 100, &face);
            assert(h > 0 && h < 1100 && (face & 127) < TEXELS);
        }
        act(BACK);
        assert(world_x() == x && world_y() == y);
    }
    level.map[player.pos + 1] = level.map[player.pos - SIZE] = 1;
    player.facing = 4;
    unsigned start = player.pos;
    for (int i = 0; i < 10; i++)
        act(FORWARD);
    assert(player.pos == start);
    unsigned count = player.steps;
    act(FORWARD);
    act(RIGHT);
    act(LEFT);
    assert(player.steps == count);
    for (unsigned h = 16; h < 256; ++h) {
        unsigned rows = 0;
        for (unsigned v = 0; v < TEXELS; v++)
            rows += spans[h][v];
        assert(rows == (h > 120 ? 240 : 2 * h) && spans[h][TEXELS] == 255);
    }
    for (unsigned stage = INTRO; stage <= END; ++stage) {
        if (stage == VOID) continue;
        build_surface(material_for(stage));
        for (int i = 0; i < TEXELS; i++)
            for (int j = 0; j < TEXELS; j++)
                assert(surface[i][j] < 8);
    }
    build_ground();
    for (int y = 0; y < 96; y++)
        for (int x = 0; x < 320; x++)
            assert(ground[y][x] >= GROUND_INK && ground[y][x] < PALETTE_SIZE);
}
