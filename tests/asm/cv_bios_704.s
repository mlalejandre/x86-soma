; SOMA_704_COLECOVISION: una BIOS minima de prueba (no es la de Coleco: solo salta al cartucho y reparte los vectores)
    .area BIOS (ABS)
    .org 0x0000
    di
    ld sp,#0x73FF
    ld hl,(0x800A)
    jp (hl)
    .org 0x0008
    jp 0x800C
    .org 0x0010
    jp 0x800F
    .org 0x0018
    jp 0x8012
    .org 0x0020
    jp 0x8015
    .org 0x0028
    jp 0x8018
    .org 0x0030
    jp 0x801B
    .org 0x0038
    jp 0x801E
    .org 0x0066
    jp 0x8021
    .org 0x1FFF
    .db 0x00
