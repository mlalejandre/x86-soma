; SOMA_705_MSX: cartucho de prueba de 16 KB (grafico II, sprites que chocan, un tono del AY, teclado y joystick, gancho H.TIMI)
    .area CARTUCHO (ABS)
    .org 0x4000
    .ascii "AB"
    .dw inicio
    .dw 0,0,0,0,0,0
vdir:
    ld a,l
    out (0x99),a
    ld a,h
    or #0x40
    out (0x99),a
    ret
relleno:
    call vdir
rl1: ld a,b
    out (0x98),a
    dec de
    ld a,d
    or e
    jr nz,rl1
    ret
psg:                        ; a = registro, e = valor
    out (0xA0),a
    ld a,e
    out (0xA1),a
    ret
cada_cuadro:
    ld hl,#0xE000
    inc (hl)
    ret
inicio:
    di
    ld hl,#regs
    ld b,#8
    ld c,#0x80
r1: ld a,(hl)
    out (0x99),a
    ld a,c
    out (0x99),a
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
    out (0x98),a
    inc hl
    djnz s1
    ld a,#0
    ld e,#0xFE
    call psg
    ld a,#1
    ld e,#0
    call psg
    ld a,#7
    ld e,#0xBE
    call psg
    ld a,#8
    ld e,#15
    call psg
    ld a,#0xC3              ; H.TIMI: JP cada_cuadro
    ld (0xFD9F),a
    ld hl,#cada_cuadro
    ld (0xFDA0),hl
    ld a,#0xE0
    out (0x99),a
    ld a,#0x81
    out (0x99),a
    ei
bucle:
    in a,(0xAA)             ; fila 8 del teclado (espacio y cursores)
    and #0xF0
    or #8
    out (0xAA),a
    in a,(0xA9)
    ld (0xE001),a
    ld a,#15                ; el joystick 1
    ld e,#0x8F
    call psg
    ld a,#14
    out (0xA0),a
    in a,(0xA2)
    ld (0xE002),a
    jr bucle
regs: .db 0x02,0xA0,0x0E,0xFF,0x03,0x76,0x03,0x04
spr:  .db 99,100,0,15, 99,100,0,2, 0xD0
    .org 0x7FFF
    .db 0xFF
