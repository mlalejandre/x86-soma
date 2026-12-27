| SOMA_1226_MAC_IICX: la tarjeta de video de los Mac II de SOMA: el controlador que lleva en su ROM (declaracion de «Designing Cards and Drivers») y lo que hace al
| encender. Las cuentas las hace src/apps/mac_ii.c: aqui solo lo que tiene que ser del 68020: pedir memoria, apuntarse a la interrupcion y contestar al sistema.
        .macro PIDE n
        .short  0x4AFB, \n
        .endm
        .text
drv:    .short  0x4C00, 0, 0, 0         | admite control y estado, y no se mueve
        .short  abre-drv, nada-drv, control-drv, estado-drv, cierra-drv
        .byte   19
        .ascii  ".Display_Video_SOMA"
        .even
        .short  1
abre:   movem.l %d1-%d3/%a0-%a4,-(%sp)
        move.l  %a1,%a4
        moveq   #16,%d0
        .short  0xA71E                  | _NewPtr ,SYS,CLEAR
        tst.w   %d0
        bne.s   mal
        move.l  %a0,20(%a4)             | dCtlStorage
        move.w  #6,4(%a0)               | sIQType
        lea     salto(%pc),%a1
        move.l  %a1,8(%a0)
        move.l  %a4,12(%a0)
        moveq   #0,%d0
        move.b  40(%a4),%d0             | dCtlSlot
        .short  0xA075                  | _SIntInstall
        move.l  %a4,%a1
        PIDE    0x11
        moveq   #0,%d0
mal:    movem.l (%sp)+,%d1-%d3/%a0-%a4
        rts
nada:   moveq   #0,%d0
        rts
control: PIDE   0x13
        bra.s   fin
estado: PIDE    0x14
fin:    btst    #1,6(%a0)               | inmediata: no esta en la cola
        bne.s   ya
        move.l  0x8FC.w,-(%sp)          | jIODone
        rts
ya:     move.w  %d0,16(%a0)
        rts
cierra: movem.l %d1-%d3/%a0-%a4,-(%sp)
        PIDE    0x15
        move.l  20(%a1),%a0
        moveq   #0,%d0
        move.b  40(%a1),%d0
        .short  0xA076                  | _SIntRemove
        moveq   #0,%d0
        movem.l (%sp)+,%d1-%d3/%a0-%a4
        rts
| la interrupcion de la ranura, en cada cuadro
salto:  PIDE    0x12                    | la quita y deja la ranura en d0
        move.l  0xD28.w,%a0             | jVBLTask
        jsr     (%a0)
        moveq   #1,%d0
        rts
        .globl  inicio
inicio: move.w  #1,2(%a0)               | seStatus: bien
        PIDE    0x16
        rts
