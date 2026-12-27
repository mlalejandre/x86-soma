; SOMA_1250_AP1_MONITOR: el monitor que lleva el Apple 1 de SOMA MAC si no hay ROM: 256 bytes, FF00-FFFF. Escrito para SOMA (MIT).
; Las ordenes son las de aquel ordenador y las entradas que usan los programas estan donde siempre:
;   FF00 encender   FF1F pedir una linea   FFDC escribir A en hexadecimal   FFE5 una cifra   FFEF una letra
; Se ensambla con tests/asm/ap1_monitor_1250.py
KBD   = $D010
KBDCR = $D011
DSP   = $D012
DSPCR = $D013
buf   = $0200
mira  = $24             ; lo ultimo que se ha ensenado
pon   = $26             ; donde se guarda lo siguiente
val   = $28             ; el numero que se esta leyendo
modo  = $2B             ; 0, o el signo: un tramo o guardar

        .segment "CODE"
inicio: cld
        lda #$7F        ; siete patillas de salida para la pantalla
        sta DSP
        lda #$A7
        sta KBDCR
        sta DSPCR
        bne mal
nl:     ldx #0          ; X se queda a 0 toda la linea
        lda #$8D
        jmp letra
corre:  jmp (mira)
        .res $1A-(*-inicio), $EA
mal:    lda #$DC        ; la barra: linea nueva, o no se entiende
        jsr letra
linea:  jsr nl          ; FF1F
        ldy #1
borra:  dey             ; el subrayado borra
        bmi linea
tecla:  lda KBDCR
        bpl tecla
        lda KBD
        cmp #$9B        ; Esc
        beq mal
        jsr letra
        cmp #$DF
        beq borra
        sta buf,y
        iny
        bmi mal         ; 128 letras: demasiado, y detras suele haber un programa
        cmp #$8D
        bne tecla

        txa
        tay
otro:   asl             ; '.' queda en B8 y ':' en E8, y BIT los distingue
        asl
        sta modo
sigue:  lda buf,y
        iny
        cmp #$8D
        beq linea
        cmp #$AE        ; .
        beq otro
        cmp #$BA        ; :
        beq otro
        cmp #$D2        ; R
        beq corre
        cmp #$A1        ; un espacio
        bcc sigue
        dey
        stx val
        stx val+1
        dex             ; X vuelve a 0 con la primera cifra
cifra:  lda buf,y
        eor #$B0        ; 0-9 se quedan en 0-9 y A-F en 71-76
        cmp #10
        bcc buena
        sbc #$67
        cmp #16
        bcs fin
buena:  ldx #4
dobla:  asl val
        rol val+1
        dex
        bne dobla
        ora val
        sta val
        iny
        bne cifra
fin:    txa             ; aqui C siempre esta puesta
        bne mal
        lda val
        bit modo
        bpl uno
        bvc tramo
        sta (pon,x)
        inc pon
        bne sigue
        inc pon+1
salto:  bcs sigue

uno:    sta mira
        sta pon
        lda val+1
        sta mira+1
        sta pon+1
dir:    jsr nl
        lda mira+1
        jsr byte
        lda mira
        jsr byte
        lda #$BA
        jsr letra
dato:   lda #$A0
        jsr letra
        lda (mira,x)
        jsr byte
tramo:  stx modo        ; el tramo vale para un numero
        lda mira
        cmp val
        lda mira+1
        sbc val+1
        bcs salto
        inc mira
        bne t1
        inc mira+1
t1:     lda mira
        and #7
        beq dir
        bne dato

        .res $DC-(*-inicio), $EA
byte:   pha             ; FFDC
        lsr
        lsr
        lsr
        lsr
        jsr digito
        pla
digito: and #15         ; FFE5
        cmp #10
        bcc d1
        adc #6
d1:     adc #$B0
letra:  bit DSP         ; FFEF
        bmi letra
        sta DSP
        rts
        .res 2, $EA
        .word $0F00, $FF00, $0000
