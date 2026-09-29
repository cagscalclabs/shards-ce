/**
 * Binary Space Partitioning Renderer
 * by beckadamtheinventor
 * (see asm/*)
 */

#ifndef RENDERER_H
#define RENDERER_H

#include <stdint.h>

/* BSP tree struct.
 * top-level node splits across X axis,
 * the following level the Z axis,
 * so on so forth.
 * if the split value is 0, left is treated as a leaf.
 */
typedef struct _BSPTree {
    uint24_t split;
    void* left;
    void* right;
} BSPTree;

/* Wall segment struct.
 * contains wall information.
 * top, middle, and bottom are in the same format that draw_column takes.
 */
typedef struct _WallSegment {
    uint24_t x1;
    uint24_t z1;
    uint24_t x2;
    uint24_t z2;
    uint16_t top;
    uint16_t middle;
    uint16_t bottom;
} WallSegment;


/* BSP tree leaf struct.
 * contains floor/ceiling information,
 * and a pointer to wall information.
 */
typedef struct _BSPLeaf {
    uint8_t floor;
    uint8_t ceiling;
    WallSegment* walls;
} BSPLeaf;

/* Draw a column to the draw buffer
 * @p buffer Pointer to draw buffer at the column being drawn. (buffer is assumed to be 320 pixels wide)
 * @p column_rows Pointer to row heights and row colors. Terminated by null word. High 8 bits is the column height. Low 8 bits is the column color.
 * @note Columns are 4 pixels wide.
 */
void draw_column(void* buffer, uint16_t* column_rows);


/* Render column data for a given camera rotation in 2d space.
 * @p world Pointer to world data BSP tree.
 * @p x X position of camera in map units.
 * @p x Y position of camera in map units.
 * @p z Z position of camera in map units.
 * @p rotation Rotation of camera in 256th circles.
 * @p column_rows Pointer to row heights and row colors output.
 * @note @p column_rows must be pre-allocated 10 entries.
 */
void render_column_data(void* world, uint24_t x, uint24_t y, uint24_t z, uint8_t rotation, uint16_t* column_rows);


/* Rotate an XZ coordinate
 * @p x Pointer to X value, updated with rotated value.
 * @p z Pointer to Z value, updated with rotated value.
 * @p r Rotation in 256th circles.
 * @note This rotates around 0,0. Subtract from the XZ position prior and add after to rotate around a different point.
 */
 void rotate_xz(int24_t* x, int24_t* z, uint8_t r);

#endif
