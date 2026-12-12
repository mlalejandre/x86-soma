; SOMA_704_COLECOVISION: cartucho de prueba (modo grafico II, sprites que chocan, un tono, mandos en sus dos modos, NMI de video)
    .area CARTUCHO (ABS)
    .org 0x8000
    .db 0x55,0xAA           ; sin la pantalla de titulo de la BIOS
    .dw 0,0,0,0
    .dw inicio              ; 800A: donde empieza
    .org 0x800C
    ret
    nop
    nop
    ret
    nop
    nop
    ret
    nop
    nop
    ret
    nop
    nop
    ret
    nop
    nop
    ret
    nop
    nop
    ret
    nop
    nop
    jp nmi                  ; 8021
vdir:
    ld a,l
    out (0xBF),a
    ld a,h
    or #0x40
    out (0xBF),a
    ret
relleno:
    call vdir
rl1: ld a,b
    out (0xBE),a
    dec de
    ld a,d
    or e
    jr nz,rl1
    ret
nmi:
    push af
    in a,(0xBF)
    ld (0x6001),a
    ld a,(0x6000)
    inc a
    ld (0x6000),a
    pop af
    retn
inicio:
    ld hl,#regs
    ld b,#8
    ld c,#0x80
r1: ld a,(hl)
    out (0xBF),a
    ld a,c
    out (0xBF),a
    inc hl
    inc c
    djnz r1
    ld hl,#0x0000
    ld de,#0x4000
    ld b,#0
    call relleno
    ld hl,#0x0008
    ld de,#8
    ld b,#0xF0
    call relleno
    ld hl,#0x2008
    ld de,#8
    ld b,#0x86
    call relleno
    ld hl,#0x1800
    ld de,#8
    ld b,#0xFF
    call relleno
    ld hl,#0x3800
    ld de,#768
    ld b,#1
    call relleno
    ld hl,#0x3B00
    call vdir
    ld hl,#spr
    ld b,#9
s1: ld a,(hl)
    out (0xBE),a
    inc hl
    djnz s1
    ld a,#0x8E
    out (0xFF),a
    ld a,#0x0F
    out (0xFF),a
    ld a,#0x90
    out (0xFF),a
    ld a,#0xE0
    out (0xBF),a
    ld a,#0x81
    out (0xBF),a
bucle:
    out (0xC0),a            ; modo palanca
    in a,(0xFC)
    ld (0x6003),a
    in a,(0xFF)
    ld (0x6005),a
    out (0x80),a            ; modo teclado
    in a,(0xFC)
    ld (0x6004),a
    jr bucle
regs: .db 0x02,0xA0,0x0E,0xFF,0x03,0x76,0x03,0x04
spr:  .db 99,100,0,15, 99,100,0,2, 0xD0
