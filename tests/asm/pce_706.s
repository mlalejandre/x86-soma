; SOMA_706_PCENGINE: HuCard de prueba de la PC Engine (ca65, .setcpu "huc6280").
; Pinta el fondo (casilla mitad roja), un sprite verde de 16x16, cuenta cuadros y vueltas del temporizador, lee el mando,
; suena un tono de 440 Hz en el canal 1 y prueba TII, SET, TAM/TMA y el modo decimal.
;   ca65 --cpu huc6280 pce_706.s -o pce.o && ld65 -C pce_706.cfg pce.o -o pce.pce
        .setcpu "huc6280"
        .segment "CODE"
VDC_AR  = $0000
VDC_LO  = $0002
VDC_HI  = $0003
VCE_ALO = $0402
VCE_AHI = $0403
VCE_DLO = $0404
VCE_DHI = $0405
CUADROS = $2002
TEMPOR  = $2003
ESTADO  = $2004
JOYDIR  = $2010
JOYBOT  = $2011
SETRES  = $2020
TMAR    = $2021
DECRES  = $2022
COPIA   = $2200

.macro vreg r, v
        st0 #r
        st1 #<(v)
        st2 #>(v)
.endmacro

inicio: sei
        csh
        cld
        ldx #$FF
        txs
        lda #$FF
        tam #$01                ; MPR0: la E/S
        lda #$F8
        tam #$02                ; MPR1: la RAM
        tma #$02
        sta TMAR
        stz CUADROS
        stz TEMPOR
        ; los colores: 0 azul, 1 rojo, 257 verde
        stz VCE_ALO
        stz VCE_AHI
        lda #$07
        sta VCE_DLO
        stz VCE_DHI
        lda #$38
        sta VCE_DLO
        stz VCE_DHI
        lda #$01
        sta VCE_ALO
        sta VCE_AHI
        lda #$C0
        sta VCE_DLO
        lda #$01
        sta VCE_DHI
        ; el mapa (32x32): todo la casilla 0x100 con la paleta 0
        vreg 9, $0000
        vreg 0, $0000
        st0 #2
        ldy #4
@m1:    ldx #0
@m2:    st1 #$00
        st2 #$01
        dex
        bne @m2
        dey
        bne @m1
        ; la casilla 0x100 (VRAM 0x1000): la mitad izquierda con el color 1
        vreg 0, $1000
        st0 #2
        ldx #8
@t1:    st1 #$F0
        st2 #$00
        dex
        bne @t1
        ldx #8
@t2:    st1 #$00
        st2 #$00
        dex
        bne @t2
        ; el dibujo del sprite (VRAM 0x2000): el plano 0 lleno, los demas vacios
        vreg 0, $2000
        st0 #2
        ldx #16
@s1:    st1 #$FF
        st2 #$FF
        dex
        bne @s1
        ldx #48
@s2:    st1 #$00
        st2 #$00
        dex
        bne @s2
        ; la tabla de sprites en VRAM 0x7F00: el 0 en (120,100), delante; los demas fuera
        vreg 0, $7F00
        st0 #2
        st1 #<(64+100)
        st2 #>(64+100)
        st1 #<(32+120)
        st2 #>(32+120)
        st1 #$00
        st2 #$01
        st1 #$80
        st2 #$00
        ldx #63
@s3:    st1 #$00
        st2 #$00
        st1 #$00
        st2 #$00
        st1 #$00
        st2 #$00
        st1 #$00
        st2 #$00
        dex
        bne @s3
        vreg $13, $7F00
        vreg 7, $0000
        vreg 8, $0000
        vreg 5, $00C8           ; fondo, sprites y la interrupcion de cuadro
        ; el sonido: canal 0, 440 Hz, onda cuadrada
        stz $0800
        lda #$FF
        sta $0801
        lda #$40
        sta $0804               ; apagado con DDA: el indice a 0
        stz $0804
        ldx #16
        lda #31
@o1:    sta $0806
        dex
        bne @o1
        ldx #16
@o2:    stz $0806
        dex
        bne @o2
        lda #<254
        sta $0802
        lda #>254
        sta $0803
        lda #$FF
        sta $0805
        lda #$9F
        sta $0804
        ; TII, SET y decimal
        tii datos, COPIA, 4
        lda #$0F
        sta SETRES
        ldx #<SETRES
        set
        ora #$F0
        sed
        clc
        lda #$19
        adc #$28
        cld
        sta DECRES
        ; el temporizador: cada 128 tics
        lda #$7F
        sta $0C00
        lda #1
        sta $0C01
        stz $1402               ; todas las interrupciones
        cli
bucle:  lda #$03                ; CLR: el primer mando
        sta $1000
        lda #$01
        sta $1000
        nop
        lda $1000
        sta JOYDIR
        stz $1000
        nop
        lda $1000
        sta JOYBOT
        bra bucle

irq1:   pha
        lda a:VDC_AR            ; absoluto: la pagina cero esta en 2000
        sta ESTADO
        inc CUADROS
        pla
        rti
tirq:   pha
        sta $1403
        inc TEMPOR
        pla
        rti
nada:   rti
datos:  .byte $DE, $AD, $BE, $EF

        .segment "VECTORS"
        .word nada              ; FFF6 IRQ2 / BRK
        .word irq1              ; FFF8 IRQ1 (el VDC)
        .word tirq              ; FFFA el temporizador
        .word nada              ; FFFC NMI
        .word inicio            ; FFFE
