; SOMA_703_SG1000: ROM de prueba de la SG-1000 (se ensambla con sdasz80; tests/sg_rom_703.py lleva los bytes)
    .area PRUEBA (ABS)
    .org 0x0000
    di
    ld sp,#0xC7F0
    im 1
    jp inicio
    .org 0x0038
    push af
    in a,(0xBF)
    ld (0xC001),a
    ld a,(0xC000)
    inc a
    ld (0xC000),a
    pop af
    ei
    reti
    .org 0x0066
    push af
    ld a,(0xC002)
    inc a
    ld (0xC002),a
    pop af
    retn
vdir:                       ; hl = direccion de VRAM para escribir
    ld a,l
    out (0xBF),a
    ld a,h
    or #0x40
    out (0xBF),a
    ret
relleno:                    ; hl = direccion, de = cuantos, b = valor
    call vdir
rl1: ld a,b
    out (0xBE),a
    dec de
    ld a,d
    or e
    jr nz,rl1
    ret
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
    ld hl,#0x0000           ; toda la VRAM a 0
    ld de,#0x4000
    ld b,#0
    call relleno
    ld hl,#0x0008           ; el patron 1 del primer tercio
    ld de,#8
    ld b,#0xF0
    call relleno
    ld hl,#0x2008           ; su color: rojo sobre rojo oscuro
    ld de,#8
    ld b,#0x86
    call relleno
    ld hl,#0x1800           ; el patron de sprite 0: un cuadrado
    ld de,#8
    ld b,#0xFF
    call relleno
    ld hl,#0x3800           ; toda la tabla de nombres con el patron 1 (solo lo tiene el primer tercio)
    ld de,#768
    ld b,#1
    call relleno
    ld hl,#0x3B00           ; dos sprites en el mismo sitio y el final de la lista
    call vdir
    ld hl,#spr
    ld b,#9
s1: ld a,(hl)
    out (0xBE),a
    inc hl
    djnz s1
    ld a,#0x8E              ; un la (canal 0, periodo 0xFE) a todo volumen
    out (0x7F),a
    ld a,#0x0F
    out (0x7F),a
    ld a,#0x90
    out (0x7F),a
    ld a,#0xE0              ; R1: pantalla e interrupcion
    out (0xBF),a
    ld a,#0x81
    out (0xBF),a
    ei
bucle:
    in a,(0xDC)
    ld (0xC003),a
    in a,(0xDD)
    ld (0xC004),a
    ld a,(0xC000)
    ld (0x8000),a           ; la RAM del cartucho
    ld a,(0x8000)
    ld (0xC005),a
    jr bucle
regs: .db 0x02,0xA0,0x0E,0xFF,0x03,0x76,0x03,0x04
spr:  .db 99,100,0,15, 99,100,0,2, 0xD0
