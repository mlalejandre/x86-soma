| SOMA_1222_MAC: el controlador de discos de SOMA MAC. La ROM de un Mac trae el suyo (.Sony), que maneja la disquetera pulso a pulso; cuando la ROM va a
| ejecutar una de sus cinco entradas, la maquina salta aqui. Contesta a lo que dice Inside Macintosh (II, Device Manager y Disk Driver) y pide lo demas
| escribiendo un numero en F4F000h: lo atiende src/apps/mac_disco.c, que ve los registros. Va en F40000h. Lo junta tests/asm/mac_sony_1222.py
        .macro PIDE n                   | SOMA_1226_MAC_IICX: en los Mac II (-defsym II=1), la instruccion 4AFB y el numero
        .ifdef II
        .short  0x4AFB, \n
        .else
        move.w  #\n,0xF4F000
        .endif
        .endm
        .set VARS, 256                  | 6 unidades de 32 bytes y, en 200, la tarea de VBL
        .set TAREA, 200
        .text
        .org 0
        bra.w   abre
        bra.w   lee
        bra.w   control
        bra.w   estado
        bra.w   cierra
abre:   movem.l %d1-%d4/%a0-%a3,-(%sp)
        move.l  %a1,%a3
        move.l  #VARS,%d0
        .short  0xA71E                  | _NewPtr ,SYS,CLEAR
        tst.w   %d0
        bne.s   mal
        move.l  %a0,%a2
        move.l  %a0,0x134.w             | SonyVars
        PIDE    1                 | rellena las unidades en a2; en d4, cuantas
        moveq   #1,%d3
        lea     6(%a2),%a0
una:    move.w  %d3,%d0
        swap    %d0
        move.w  24(%a3),%d0             | dCtlRefNum
        move.l  %a0,-(%sp)
        .short  0xA04E                  | _AddDrive
        move.l  (%sp)+,%a0
        lea     32(%a0),%a0
        addq.w  #1,%d3
        cmp.w   %d4,%d3
        bls.s   una
        lea     TAREA(%a2),%a0
        move.w  #1,4(%a0)
        lea     tarea(%pc),%a1
        move.l  %a1,6(%a0)
        move.w  #30,10(%a0)
        .short  0xA033                  | _VInstall
        moveq   #0,%d0
mal:    movem.l (%sp)+,%d1-%d4/%a0-%a3
        rts
lee:    PIDE    2
        bra.s   fin
control: cmp.w  #1,26(%a0)              | KillIO
        beq.s   nada
        PIDE    3
        bra.s   fin
estado: PIDE    4
fin:    btst    #1,6(%a0)               | inmediata: no esta en la cola
        bne.s   ya
        move.l  0x8FC.w,-(%sp)          | jIODone
        rts
ya:     move.w  %d0,16(%a0)
        rts
nada:   moveq   #0,%d0
        rts
cierra: moveq   #-24,%d0
        rts
| cada medio segundo: si han metido un disco, avisar como lo hace la disquetera
tarea:  move.w  #30,10(%a0)
        movem.l %d0-%d3/%a0-%a3,-(%sp)
        lea     -TAREA(%a0),%a2
otra:   PIDE    5                 | en d0, la unidad con disco nuevo, o 0
        tst.l   %d0
        beq.s   listo
        move.w  #7,%a0
        .short  0xA02F                  | _PostEvent (diskEvt)
        bra.s   otra
listo:  movem.l (%sp)+,%d0-%d3/%a0-%a3
        rts
