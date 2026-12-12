; SOMA_736_AMSTRAD_CPC: programa de prueba (va en la RAM de una instantanea .sna, en 0x4000, sin ROM del sistema):
; modo 1 con 4 plumas, el CRTC normal, rayas de colores en la pantalla (C000), la interrupcion en 0038 (cuenta cuadros en 8002),
; un tono en el canal A del AY y, en cada interrupcion, las filas 9 (joystick) y 5 (espacio) del teclado en 8000 y 8001.
    .area PRUEBA (ABS)
    .org 0x4000
inicio:
    di
    ld sp,#0xBFF0
    ld bc,#0x7F8D            ; RMR: modo 1, sin ROM de abajo ni de arriba
    out (c),c
    ld hl,#plumas
    ld e,#0
pl: ld a,e
    out (c),a                ; elegir la pluma (0-3; 0x10 = el borde)
    ld a,(hl)
    out (c),a                ; su color
    inc hl
    inc e
    ld a,e
    cp #4
    jr nz,pl
    ld a,#0x10
    out (c),a
    ld a,#0x54               ; borde negro
    out (c),a
    ld hl,#crtc              ; el CRTC: R0-R13
    ld e,#0
cr: ld b,#0xBC
    out (c),e
    ld b,#0xBD
    ld a,(hl)
    out (c),a
    inc hl
    inc e
    ld a,e
    cp #14
    jr nz,cr
    ld hl,#0xC000            ; la pantalla: cada byte, la pluma (l / 20) % 4 en sus 4 puntos
pan:ld a,l
    and #0x30
    rrca
    rrca
    rrca
    rrca
    ld de,#modo1
    add a,e
    ld e,a
    ld a,(de)
    ld (hl),a
    inc hl
    ld a,h
    or a
    jr nz,pan
    ld a,#0xC3               ; jp manejador en 0038
    ld (#0x0038),a
    ld hl,#manejador
    ld (#0x0039),hl
    xor a
    ld (#0x8002),a
    ld d,#0                  ; el AY: tono A (reg 0 = 0x8E, reg 1 = 0), mezclador 0x3E, volumen 15
    ld e,#0x8E
    call psg
    ld d,#1
    ld e,#0
    call psg
    ld d,#7
    ld e,#0x3E
    call psg
    ld d,#8
    ld e,#15
    call psg
    im 1
    ei
bucle:
    halt
    jr bucle
psg:                         ; registro d = e (por el PPI: A los datos, C las ordenes del AY)
    ld b,#0xF4
    out (c),d
    ld b,#0xF6
    ld a,#0xC0
    out (c),a
    xor a
    out (c),a
    ld b,#0xF4
    out (c),e
    ld b,#0xF6
    ld a,#0x80
    out (c),a
    xor a
    out (c),a
    ret
fila:                        ; a = fila del teclado (0-9) -> a = lo leido (0 = pulsada)
    ld e,a
    ld bc,#0xF40E            ; registro 14 del AY
    out (c),c
    ld b,#0xF6
    ld a,#0xC0
    out (c),a
    xor a
    out (c),a
    ld bc,#0xF792            ; el puerto A del PPI, de entrada
    out (c),c
    ld b,#0xF6
    ld a,e
    or #0x40                 ; leer el AY, en la fila e
    out (c),a
    ld b,#0xF4
    in a,(c)
    ld d,a
    ld bc,#0xF782            ; el puerto A, otra vez de salida
    out (c),c
    ld b,#0xF6
    xor a
    out (c),a
    ld a,d
    ret
manejador:
    push af
    push bc
    push de
    ld a,(#0x8002)
    inc a
    ld (#0x8002),a
    ld a,#9
    call fila
    ld (#0x8000),a
    ld a,#5
    call fila
    ld (#0x8001),a
    pop de
    pop bc
    pop af
    ei
    reti
plumas: .db 0x44, 0x4A, 0x4C, 0x4B           ; azul, amarillo, rojo y blanco
crtc:   .db 63, 40, 46, 0x8E, 38, 0, 25, 30, 0, 7, 0, 0, 0x30, 0
        .org 0x4200                          ; la tabla de modo 1, alineada (el ld e,a no cambia d)
modo1:  .db 0x00, 0xF0, 0x0F, 0xFF           ; las 4 plumas en los 4 puntos de un byte
