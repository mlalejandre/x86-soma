| SOMA_715_NEOGEO_CD: el programa de prueba del disco de Neo Geo CD (TEST.PRG, se carga en $000000 por IPL.TXT).
| Lo llama la BIOS de SOMA por $122: la peticion 0 (prepararse) vuelve por SYSTEM_RETURN; la 2 (jugar) pinta el fondo rojo, una
| letra verde de la capa fija y un sprite azul, manda una orden al Z80, pone la pista 2 del CD, sube 8 bytes con UPLOAD, carga
| DATA.PRG con la lista de archivos y escribe en la memoria de partidas. Los resultados van a $100000.
        .equ    CUENTA, 0x100000          | cuadros (la VBL)
        .equ    MANDO, 0x100010           | el byte del jugador 1 que deja la BIOS
        .equ    RESP, 0x100011            | la respuesta del Z80
        .equ    PREP, 0x100020            | veces que se le pidio prepararse
        .equ    JUG, 0x100030             | jugadores al pulsar Start (PLAYER_START)
        .equ    LISTO, 0x100040           | 0xC0DE al acabar de preparar todo
        .equ    SUBIDO, 0x100100          | destino del UPLOAD
        .text
        .org    0
        dc.l    0x0010F300, 0x00000122
        .org    0x64
        dc.l    vbl
        .org    0x68
        dc.l    nada
        .org    0x6C
        dc.l    nada
        .org    0x100
        .ascii  "NEO-GEO"
        dc.b    0
        .org    0x116
        dc.l    dips, dips, dips
        .org    0x122
        jmp     usuario
        .org    0x128
        jmp     jugador
        .org    0x12E
        rts
        .org    0x134
        rts
        .org    0x200
dips:   dc.b    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
        dc.b    0x12,0x34,0,0,0,0, 0x50,0x60,0,0,0,0,0,0,0,0
datos:  dc.b    0xDE,0xAD,0xBE,0xEF,0x01,0x23,0x45,0x67
lista:  .ascii  "DATA.PRG"
        dc.b    0, 0
        dc.l    0x00180000
        dc.b    0, 0
        .even
usuario:
        move.b  0x10FDAE, %d0
        bne.s   juego
        addq.b  #1, PREP
        jmp     0xC00444                  | SYSTEM_RETURN
juego:
        move.w  #0x4F00, 0x401FFE         | el fondo: rojo
        move.w  #0x20F0, 0x400022         | paleta 1, color 1: verde
        move.w  #0x100F, 0x400042         | paleta 2, color 1: azul
        move.w  #1, 0x3C0004              | modulo 1
        move.w  #0x7022, 0x3C0000         | capa fija: columna 1, fila 2
        move.w  #0x1001, 0x3C0002         | letra 1, paleta 1
        move.w  #0x0040, 0x3C0000         | sprite 1, SCB1: letra 0
        move.w  #0x0000, 0x3C0002
        move.w  #0x0200, 0x3C0002         | paleta 2
        move.w  #0x8001, 0x3C0000
        move.w  #0x0FFF, 0x3C0002         | SCB2: sin contraer
        move.w  #0x8201, 0x3C0000
        move.w  #0xE401, 0x3C0002         | SCB3: y = 40, una letra de alto
        move.w  #0x8401, 0x3C0000
        move.w  #0x1400, 0x3C0002         | SCB4: x = 40
        move.l  #0x41, %d0
        jsr     0xC00576                  | orden al Z80
        move.w  #0x0102, %d0
        jsr     0xC0056A                  | la pista 2 del CD
        move.b  #0, 0x10FEDA              | UPLOAD: a la RAM del programa
        move.l  #datos, 0x10FEF8
        move.l  #SUBIDO, 0x10FEF4
        move.l  #8, 0x10FEFC
        jsr     0xC00546
        lea     lista, %a0
        jsr     0xC00552                  | DATA.PRG a $180000
        move.b  #0x55, 0x800001           | la memoria de partidas
        move.w  #0xC0DE, LISTO
        move.w  #0x2000, %sr
bucle:
        jsr     0xC0044A                  | SYSTEM_IO: mandos y Start
        move.b  0x10FD96, MANDO
        move.b  0x320000, RESP
        move.l  CUENTA, %d1
1:      cmp.l   CUENTA, %d1
        beq.s   1b
        bra.s   bucle
vbl:
        addq.l  #1, CUENTA
        jmp     0xC00438                  | SYSTEM_INT1
nada:
        move.w  #2, 0x3C000C
        rte
jugador:
        move.b  0x10FDB4, JUG
        rts
