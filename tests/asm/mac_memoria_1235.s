| SOMA_1235_MAC_MEMORIA: una ROM de prueba propia que solo hace lo que la de un Mac al encender: llenar toda la memoria con un dibujo de periodo tres y comprobarlo.
| d7: 1 bien, 2 mal (a0, donde).  m68k-linux-gnu-as -m68000 mac_memoria_1235.s -o o && m68k-linux-gnu-ld -Ttext 0x400000 --oformat binary -e 0 o -o b   (los bytes, en la prueba)
        .long 0x2000, 0x400008
        move.w  #0x2700,%sr
        jmp     uno.l
uno:    move.b  #0x7F,0xEFE7FE.l
        move.b  #0x0F,0xEFFFFE.l
        moveq   #0,%d7
        move.l  #0xB6DB6DB6,%d0
        move.l  #0xDB6DB6DB,%d1
        move.l  #0x6DB6DB6D,%d2
        move.l  #0x3FFFF0,%d3
        sub.l   %a0,%a0
llena:  move.l  %d0,(%a0)+
        move.l  %d1,(%a0)+
        move.l  %d2,(%a0)+
        cmp.l   %d3,%a0
        bcs.s   llena
        sub.l   %a0,%a0
mira:   cmp.l   (%a0)+,%d0
        bne.s   mal
        cmp.l   (%a0)+,%d1
        bne.s   mal
        cmp.l   (%a0)+,%d2
        bne.s   mal
        cmp.l   %d3,%a0
        bcs.s   mira
        moveq   #1,%d7
fin:    bra.s   fin
mal:    moveq   #2,%d7
        bra.s   fin
