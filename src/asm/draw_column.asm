.assume ADL=1
.section .text

.global _draw_column
.type _draw_column @function

_draw_column:
; init
    pop bc
    pop de
    ex (sp),hl 
    push de
    push bc
; hl = column info
; de = output buffer
.outer_loop:
    ld bc,(hl)
    ld a,c
    or a,b
    ret z
    inc hl
    inc hl
.inner_loop:
; put pixels
    push bc
    ex de,hl
    ld (hl),c
    inc hl
    ld (hl),c
    inc hl
    ld (hl),c
    inc hl
    ld (hl),c
; advance
    ld bc,319 ; lcd_width-3
    add hl,bc
    ex de,hl
    pop bc
    djnz .inner_loop
    jr .outer_loop
