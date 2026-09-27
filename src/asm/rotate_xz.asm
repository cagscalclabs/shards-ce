.assume adl = 1
.section .text

.global _rotate_xz
.type _rotate_xz @function
.local _rotate_xz_entry
.type _rotate_xz_entry @function


_rotate_xz:
    ld iy,0
    add iy,sp
    ld hl,(iy+3)
    ld de,(iy+6)
    ld a,(iy+9)
_rotate_xz_entry:
    push de
    push hl
    push af
    call _FP_Cos
    ld a,l
    ld (.cos),a
    ld (.cos2),a
    pop af
    call _FP_Sin
    ld (.sin),a
    neg
    ld (.nsin),a
    pop hl
    pop de
    push hl
    push de
    ld bc,(hl)
    ex de,hl
    ld hl,(hl)
; bc = x
; hl = y
    ld (.savex),bc
    push hl
    ld a,0
.nsin := $-1
    call __imul_b
    ex (sp),hl ; save y*-sin, restore y
    ld a,0
.cos := $-1
    call __imul_b
    push hl ; save y*cos
    ld hl,0
.savex:=$-3
    push hl
    ld a,0
.cos2 := $-1
    call __imul_b
    ex (sp),hl ; save x*cos, restore x
    ld a,0
.sin := $-1
    call __imul_b
    pop de ; x*cos
    ex (sp),hl ; save x*sin, restore y*cos
    pop de ; x*sin
    add hl,de ; x*sin + y*cos
    pop de ; x*sin
    ex (sp),hl ; save x*sin + y*cos, restore y*-cos
    add hl,de ; x*cos + y*-cos
    pop de ; x*sin + y*cos
    ex (sp),hl ; save x*cos + y*-cos, restore arg x
    ld (hl),de ; save new x coord
    pop de ; restore x*cos + y*-cos
    pop hl ; restore arg y
    ld (hl),de ; save new y coord
    ret


; credit ICE compiler by Peter Tillema https://github.com/PeterTillema/ICE/blob/master/src/asm/sincos.asm
_FP_Cos:
	add	a, 64
	ld	l, a
_FP_Sin:
	ld	a, l
	ld	b, a
	and	a, 000111111b
	bit	6, b
	jr	z, _FP_Sin_Change
	add	a, -65
	cpl
_FP_Sin_Change:
	ld	de, 0
	sbc	hl, hl
	ld	l, a
	ex	de, hl
	add	hl, de
	bit	7, b
	ld	e, (hl)
	ret	z
	sbc	hl, hl
	sbc	hl, de
	ex	de, hl
	ret

.section rodata
SinTable:
	db	0x00, 0x06, 0x0C, 0x12, 0x18, 0x1F, 0x25, 0x2B, 0x31, 0x37, 0x3D, 0x44, 0x4A, 0x4F, 0x55, 0x5B
	db	0x61, 0x67, 0x6D, 0x72, 0x78, 0x7D, 0x83, 0x88, 0x8D, 0x92, 0x97, 0x9C, 0xA1, 0xA6, 0xAB, 0xAF
	db	0xB4, 0xB8, 0xBC, 0xC1, 0xC5, 0xC9, 0xCC, 0xD0, 0xD4, 0xD7, 0xDA, 0xDD, 0xE0, 0xE3, 0xE6, 0xE9
	db	0xEB, 0xED, 0xF0, 0xF2, 0xF4, 0xF5, 0xF7, 0xF8, 0xFA, 0xFB, 0xFC, 0xFD, 0xFD, 0xFE, 0xFE, 0xFE
	db	0xFF

.extern __imul_b