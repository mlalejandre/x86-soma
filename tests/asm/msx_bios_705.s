; SOMA_705_MSX: una BIOS minima de prueba (no es la de un MSX: elige los slots, salta al cartucho y atiende la interrupcion
; como la de verdad: lee el estado del video, cuenta JIFFY y llama al gancho H.TIMI)
    .area BIOS (ABS)
    .org 0x0000
    di
    ld sp,#0xF380
    ld a,#0xD4              ; pagina 0 slot 0, paginas 1 y 2 slot 1 (el cartucho), pagina 3 slot 3 (RAM)
    out (0xA8),a
    ld a,#0xC9
    ld (0xFD9F),a           ; H.TIMI: RET
    im 1
    ld hl,(0x4002)          ; INIT del cartucho
    jp (hl)
    .org 0x0038
    push af
    push bc
    push de
    push hl
    in a,(0x99)
    ld (0xF3E7),a           ; STATFL
    ld hl,(0xFC9E)          ; JIFFY
    inc hl
    ld (0xFC9E),hl
    call 0xFD9F
    pop hl
    pop de
    pop bc
    pop af
    ei
    ret
    .org 0x7FFF
    .db 0x00
