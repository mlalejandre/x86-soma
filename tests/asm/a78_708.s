; SOMA_708_ATARI7800: cartucho de prueba del Atari 7800 (ca65), con su cabecera de 128 bytes.
; Una DLL de 32 zonas de 8 lineas: en la primera, un objeto 160A de 4 bytes (colores 1, 2, 3 y 0) en x = 40; la segunda zona
; pide una DLI (NMI). Cuenta cuadros (por MSTAT) y DLI, lee el joystick y los botones, el temporizador del RIOT, y suena un tono
; de unos 490 Hz en el canal 0 de la TIA.
;   ca65 a78_708.s -o a78.o && ld65 -C a78_708.cfg a78.o -o a78.a78
        .segment "CABECERA"
        .byte 1
        .byte "ATARI7800"
        .res 7, 0
        .byte "SOMA PRUEBA"
        .res 21, 0
        .byte $00, $00, $80, $00        ; 32 KB
        .byte $00, $00                  ; sin mapeador
        .byte $01, $01                  ; joysticks
        .byte $00                       ; NTSC
        .res 42, 0
        .byte "ACTUAL CART DATA STARTS HERE"

        .segment "CODE"
CTRL    = $3C
MSTAT   = $28
DPPH    = $2C
DPPL    = $30
BACKG   = $20
CUADROS = $2201
DLIS    = $2200
JOY     = $2202
BOT4    = $2203
BOT1    = $2204
TIEMPO  = $2205

inicio: sei
        cld
        ldx #$FF
        txs
        lda #$7F
        sta CTRL                ; DMA apagado
        lda #$86
        sta BACKG
        lda #$34
        sta $21
        lda #$C8
        sta $22
        lda #$0F
        sta $23
        ; la DLL en 1800: 32 zonas de 8 lineas
        ldx #0
        ldy #0
dll:    lda #$07
        cpy #1
        bne :+
        lda #$87                ; la segunda zona, con DLI
:       sta $1800,x
        lda #$19
        sta $1801,x
        lda #$10                ; las demas, vacias (1910)
        cpy #0
        bne :+
        lda #$00                ; la primera, con el objeto (1900)
:       sta $1802,x
        inx
        inx
        inx
        iny
        cpy #32
        bne dll
        ; la DL con el objeto: bajo, paleta 0 y 4 bytes, alto, x = 40; y el final
        lda #<grafico
        sta $1900
        lda #28
        sta $1901
        lda #>grafico
        sta $1902
        lda #40
        sta $1903
        lda #0
        sta $1904
        sta $1905
        sta $1910
        sta $1911
        lda #$18
        sta DPPH
        lda #$00
        sta DPPL
        lda #0
        sta CUADROS
        sta DLIS
        ; el tono
        lda #4
        sta $15
        lda #31                 ; 31400 / 32 / 2: unos 490 Hz
        sta $17
        lda #15
        sta $19
        ; el temporizador
        lda #200
        sta $296
espera: bit MSTAT
        bpl espera
        lda #$40
        sta CTRL                ; DMA encendido, 160A
bucle:  bit MSTAT               ; esperar el final del retrazado
        bmi bucle
:       bit MSTAT               ; y el principio del siguiente
        bpl :-
        inc CUADROS
        lda $280
        sta JOY
        lda $0C
        sta BOT4
        lda $09
        sta BOT1
        lda $284
        sta TIEMPO
        jmp bucle
nmi:    inc DLIS
        rti
irq:    rti

        .segment "GRAF"
grafico:
        .repeat 8
        .byte $55, $AA, $FF, $00
        .res 252, $FF
        .endrepeat

        .segment "VECTORES"
        .word nmi, inicio, irq
