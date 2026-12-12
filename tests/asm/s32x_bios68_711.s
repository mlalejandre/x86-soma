| SOMA_711_32X: la BIOS propia de la 68000 en el 32X (fuente de S32X_BIOS_68 en src/apps/s32x.c). m68k-linux-gnu-as.
| Con el adaptador encendido, los 256 primeros bytes del mapa de la 68000 son estos: los vectores van a la tabla de saltos que
| lleva cada cartucho en 0x880200 (6 bytes por vector) y hay dos rutinas que tienen que estar fuera del cartucho porque lo esconden
| (con RV a 1 el cartucho vuelve a 0x000000 y deja de verse en 0x880000): escribir un byte y apagar RV (0xC0), y escribir los
| ocho bancos del mapeador (0xD4). El vector de la interrupcion horizontal (0x70) se puede escribir.
        .text
        .long   0
        .irp    i,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27
        .long   0x880200 + (\i - 1) * 6
        .endr
        .long   0                       | 0x70: la interrupcion horizontal (la escribe el juego)
        .irp    i,29,30,31,32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47
        .long   0x880200 + (\i - 1) * 6
        .endr
        .org    0xC0
        nop
        nop
        nop
        nop
        move.b  %d0, (%a1)
        andi.b  #0xFE, 0xA15107
        rts
        .org    0xD4
        movem.l %d0/%a1, -(%sp)
        movea.l #0xA130F1, %a1
        moveq   #7, %d0
1:      move.b  (%a0)+, (%a1)+
        addq.l  #1, %a1
        dbra    %d0, 1b
        andi.b  #0xFE, 0xA15107
        movem.l (%sp)+, %d0/%a1
        rts
        .org    0x100
