.assume ADL=1
.section .text
; cross_grid(cell, sx, sy, error, -ay*128, ax*128, nx, ny+4096)
; IX walks the closed map. HL keeps the signed difference of boundary
; times. Update the two private distance arguments in place.
.global _cross_grid
.extern _ray_cell
_cross_grid:
    push ix
    ld iy,0
    add iy,sp
    ld ix,(iy+6)
    ld hl,(iy+15)
    ld bc,128
    ld de,0
    or a
    sbc hl,de
1:
    jp m,2f
    ld de,(iy+12)
    add ix,de
    ld a,(ix+0)
    or a
    jr nz,3f
    ex de,hl
    ld hl,(iy+27)
    add hl,bc
    ld (iy+27),hl
    ex de,hl
    ld de,(iy+21)
    or a
    sbc hl,de
    jr 1b
2:
    ld de,(iy+9)
    add ix,de
    ld a,(ix+0)
    or a
    jr nz,4f
    ex de,hl
    ld hl,(iy+24)
    add hl,bc
    ld (iy+24),hl
    ex de,hl
    ld de,(iy+18)
    or a
    sbc hl,de
    jr 1b
3:
    ld (_ray_cell),ix
    ld hl,(iy+27)
    pop ix
    ret
4:
    ld (_ray_cell),ix
    ld hl,(iy+24)
    pop ix
    ret

; textured(top, texture column, projected row counts, palette base)
.global _textured
_textured:
    push ix
    ld iy,0
    add iy,sp
    ld hl,(iy+6)
    ld ix,(iy+9)
    ld c,(iy+15)
    ld iy,(iy+12)
    ld de,317
1:
    ld a,(iy+0)
    cp 255
    jr z,4f
    or a
    jr z,3f
    ld b,a
    ld a,(ix+0)
    add a,c
2:
    ld (hl),a
    inc hl
    ld (hl),a
    inc hl
    ld (hl),a
    inc hl
    ld (hl),a
    add hl,de
    djnz 2b
3:
    inc ix
    inc iy
    jr 1b
4:
    pop ix
    ret

; strip(top, rows, packed) writes two overlapping triples per scanline.
.global _strip
_strip:
    ld iy,0
    add iy,sp
    ld hl,(iy+3)
    ld a,(iy+6)
    ld de,(iy+9)
    ld bc,319
1:
    ld (hl),de
    inc hl
    ld (hl),de
    add hl,bc
    dec a
    jr nz,1b
    ret

; carve(top, width, height), positive dimensions only.
.global _carve
_carve:
    ld iy,0
    add iy,sp
    ld hl,(iy+3)
    ld c,(iy+9)
    ld de,32
    ld a,e
    sub (iy+6)
    ld e,a
    xor a
1:
    ld b,(iy+6)
2:
    ld (hl),a
    inc hl
    djnz 2b
    add hl,de
    dec c
    jr nz,1b
    ret
