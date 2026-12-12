; SOMA_707_GAMEBOY: cartucho de prueba de la Game Boy (sdasgb). Pinta el fondo (la casilla 1, mitad izquierda del color 1) y un
; sprite de 8x8 del color 3 en (80,72), cuenta cuadros y vueltas del temporizador, lee el mando y suena un la de 440 Hz en el canal 2.
; Es compatible con la Color (0x143 = 0x80): alli pone sus paletas (fondo blanco y rojo, sprite verde).
;   sdasgb -o gb.rel gb_707.s && sdldgb -i gb.ihx gb.rel && python3 tools/ihx_a_bin.py gb.ihx gb.bin 0
        .area CART (ABS)
        .org 0x40
        jp vbl
        .org 0x50
        jp tim
        .org 0x100
        nop
        jp inicio
        .org 0x104
        .db 0xCE,0xED,0x66,0x66,0xCC,0x0D,0x00,0x0B,0x03,0x73,0x00,0x83,0x00,0x0C,0x00,0x0D
        .db 0x00,0x08,0x11,0x1F,0x88,0x89,0x00,0x0E,0xDC,0xCC,0x6E,0xE6,0xDD,0xDD,0xD9,0x99
        .db 0xBB,0xBB,0x67,0x63,0x6E,0x0E,0xEC,0xCC,0xDD,0xDC,0x99,0x9F,0xBB,0xB9,0x33,0x3E
        .ascii "SOMA PRUEBA"
        .org 0x143
        .db 0x80
        .org 0x147
        .db 0x00,0x00,0x00
        .org 0x150
inicio: di
        ld sp,#0xFFFE
        ld (0xC004),a           ; 0x11 en la Color
espera: ldh a,(0x44)
        cp #144
        jr c,espera
        xor a
        ldh (0x40),a            ; la pantalla apagada para escribir la VRAM
        ld hl,#0x8010
        ld b,#8
t1:     ld a,#0xF0
        ld (hl+),a
        xor a
        ld (hl+),a
        dec b
        jr nz,t1
        ld hl,#0x8020
        ld b,#16
        ld a,#0xFF
t2:     ld (hl+),a
        dec b
        jr nz,t2
        ld hl,#0x9800
        ld bc,#1024
m1:     ld a,#1
        ld (hl+),a
        dec bc
        ld a,b
        or c
        jr nz,m1
        ld hl,#0xFE00
        ld b,#160
        xor a
o1:     ld (hl+),a
        dec b
        jr nz,o1
        ld hl,#0xFE00
        ld a,#88
        ld (hl+),a
        ld (hl+),a
        ld a,#2
        ld (hl+),a
        xor a
        ld (hl),a
        ld a,#0xE4
        ldh (0x47),a
        ldh (0x48),a
        ; las paletas de la Color
        ld a,#0x80
        ldh (0x68),a
        ld a,#0xFF
        ldh (0x69),a
        ld a,#0x7F
        ldh (0x69),a
        ld a,#0x1F
        ldh (0x69),a
        xor a
        ldh (0x69),a
        ld a,#0x86
        ldh (0x6A),a
        ld a,#0xE0
        ldh (0x6B),a
        ld a,#0x03
        ldh (0x6B),a
        ; el temporizador a 4096 Hz
        xor a
        ldh (0x06),a
        ld a,#0x04
        ldh (0x07),a
        ; el canal 2: 440 Hz (2048 - 131072 / 440 = 0x6D6)
        ld a,#0x80
        ldh (0x26),a
        ld a,#0xFF
        ldh (0x25),a
        ld a,#0x77
        ldh (0x24),a
        ld a,#0x80
        ldh (0x16),a
        ld a,#0xF0
        ldh (0x17),a
        ld a,#0xD6
        ldh (0x18),a
        ld a,#0x86
        ldh (0x19),a
        xor a
        ld (0xC000),a
        ld (0xC001),a
        ld a,#0x05
        ld (0xFFFF),a           ; IE: el cuadro y el temporizador
        xor a
        ldh (0x0F),a
        ld a,#0x93
        ldh (0x40),a
        ei
bucle:  ld a,#0x20              ; las direcciones
        ldh (0x00),a
        ldh a,(0x00)
        ldh a,(0x00)
        ld (0xC002),a
        ld a,#0x10              ; los botones
        ldh (0x00),a
        ldh a,(0x00)
        ldh a,(0x00)
        ld (0xC003),a
        halt
        nop
        jr bucle
vbl:    push af
        ld a,(0xC000)
        inc a
        ld (0xC000),a
        pop af
        reti
tim:    push af
        ld a,(0xC001)
        inc a
        ld (0xC001),a
        pop af
        reti
