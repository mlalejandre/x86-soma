; SOMA_712_LYNX: el cartucho de prueba del Lynx (tests/lynx_rom_712.py). ca65 --cpu 65SC02, enlazado con el lynx.cfg y la
; lynx.lib de cc65, que ponen la cabecera .lnx, el primer cargador cifrado (lo descifra la ROM propia de SOMA) y el segundo:
;   ca65 --cpu 65SC02 -t lynx lynx_712.s -o l.o && ld65 -C /usr/share/cc65/cfg/lynx.cfg -o l.lnx l.o /usr/share/cc65/lib/lynx.lib
; Pone la imagen en $A000 (fondo azul, diez filas rojas arriba), pinta un sprite empaquetado (10x8, el doble de alto), multiplica
; y divide con Suzy, hace sonar un cuadrado de 440 Hz en el canal 0, cuenta las interrupciones del retrazado y el boton A pone
; amarillo el rojo. Resultados en $0F00.
        .import __EXEHDR__, __BOOTLDR__, __DEFDIR__
        .export __STARTUP__ : absolute = 1
PANT    = $A000
COLB    = $C000
        .segment "STARTUP"
inicio: sei
        ldx #$FF
        txs
        lda #$0C                ; MAPCTL: sin ROM y con los vectores en la RAM
        sta $FFF9
        lda #<irq
        sta $FFFE
        lda #>irq
        sta $FFFF
        ldx #0                  ; la paleta
@pal:   lda verdes,x
        sta $FDA0,x
        lda azulrojos,x
        sta $FDB0,x
        inx
        cpx #6
        bne @pal
        lda #<PANT              ; la pantalla: todo azul (color 3) y diez filas rojas (color 1)
        sta $00
        lda #>PANT
        sta $01
        ldx #32                 ; 32 paginas = 8 KB
        ldy #0
@bor:   lda #$33
        sta ($00),y
        iny
        bne @bor
        inc $01
        dex
        bne @bor
        ldy #0
        lda #$11
@roj:   sta PANT,y
        sta PANT+$100,y
        sta PANT+$200,y
        iny
        bne @roj
        lda #<PANT
        sta $FD94
        lda #>PANT
        sta $FD95
        lda #$09                ; DMA de la imagen, color
        sta $FD92
        lda #158                ; linea: 159 us
        sta $FD00
        lda #$18
        sta $FD01
        lda #104                ; 105 lineas; con interrupcion
        sta $FD08
        lda #$9F
        sta $FD09
        ; Suzy y un sprite
        lda #<PANT
        sta $FC08
        lda #>PANT
        sta $FC09
        lda #<COLB
        sta $FC0A
        lda #>COLB
        sta $FC0B
        stz $FC04
        stz $FC05
        stz $FC06
        stz $FC07
        lda #$7F
        sta $FC28
        stz $FC29
        sta $FC2A
        stz $FC2B
        lda #$20
        sta $FC24
        stz $FC25
        stz $FC92
        lda #1
        sta $FC90
        lda #<scb
        sta $FC10
        lda #>scb
        sta $FC11
        lda #1
        sta $FC91
        stz $FD90
        stz $FD91               ; la CPU duerme mientras Suzy pinta
        ; la multiplicacion: $1234 * $5678
        lda #$78
        sta $FC52
        lda #$56
        sta $FC53
        lda #$34
        sta $FC54
        lda #$12
        sta $FC55
        ldx #3
@m:     lda $FC60,x
        sta $0F00,x
        dex
        bpl @m
        ; la division: 100000 / 7
        lda #7
        sta $FC56
        stz $FC57
        lda #$A0
        sta $FC60
        lda #$86
        sta $FC61
        lda #$01
        sta $FC62
        stz $FC63
        ldx #3
@d:     lda $FC52,x
        sta $0F04,x
        lda $FC6C,x
        sta $0F08,x
        dex
        bpl @d
        ; el sonido: un cuadrado de 440 Hz (medio periodo: 142 x 8 us)
        lda #64
        sta $FD20
        lda #$01
        sta $FD21
        sta $FD23
        stz $FD27
        lda #141
        sta $FD24
        sta $FD26
        lda #$1B
        sta $FD25
        stz $FD50
        lda #$55
        sta $0F0F
        cli
bucle:  lda $FCB0
        sta $0F10
        and #$01
        beq @rojo
        lda #$0F
        sta $FDA1
        bra bucle
@rojo:  stz $FDA1
        bra bucle
irq:    pha
        lda $FD81
        sta $FD80
        inc $0F12
        bne @f
        inc $0F13
@f:     pla
        rti
verdes:    .byte $00, $00, $0F, $00, $0F, $0F
azulrojos: .byte $00, $0F, $00, $F0, $FF, $0F
scb:    .byte $C4, $10, $01     ; 4 bits, normal; tamano; colision 1
        .word 0                 ; ultimo
        .word datos
        .word 40, 20            ; posicion
        .word $0100, $0200      ; tamano: 1 x 2
        .byte $01, $23, $45, $67, $89, $AB, $CD, $EF
        .res 32, 0
datos:  .repeat 8
        .byte $04, $4A, $00, $00
        .endrepeat
        .byte $00
        .segment "LOWCODE"
        .byte 0
        .segment "ONCE"
        .byte 0
