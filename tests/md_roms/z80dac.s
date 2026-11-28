    .area _HEADER (ABS)
    .org 0
    di
    ld sp, #0x1F00
    ld c, #0
    ; DAC activo
    ld hl, #0x4000
    call espera
    ld (hl), #0x2B
    ld (hl), #0x2B
    inc hl
    ld (hl), #0x80
    dec hl
    ; temporizador A = 1024 - 8
    ld (hl), #0x24
    inc hl
    ld (hl), #0xFE
    dec hl
    ld (hl), #0x25
    inc hl
    ld (hl), #0x00
    dec hl
    ld (hl), #0x27
    inc hl
    ld (hl), #0x15
    dec hl
bucle:
    ld a, (#0x4000)
    and #1
    jr z, bucle
    ld (hl), #0x27
    inc hl
    ld (hl), #0x15
    dec hl
    ld (hl), #0x2A
    inc hl
    ld a, c
    ld (hl), a
    dec hl
    add a, #4
    ld c, a
    ld a, (#0x1FF0)
    inc a
    ld (#0x1FF0), a
    jr bucle
espera:
    ret
