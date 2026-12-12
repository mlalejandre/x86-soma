| SOMA_716_MEGACD: el IP del disco de prueba (CPU principal, se carga en $FF0000; sin codigo de seguridad).
| Pinta el fondo de rojo, da la Word RAM a la secundaria, pone $1234 en su RAM de programa por la ventana de $020000 y le pide
| las pruebas por COMCMD0. Cuando acaba (COMSTAT0 = $C0DE) y le devuelve la Word RAM, copia lo que alli dejo la DMA del CDC,
| pinta el fondo de verde y sigue copiando COMSTAT a $FF8000 en cada cuadro. Su VBL manda la INT2 a la secundaria.
        .equ    VDPD, 0xC00000
        .equ    VDPC, 0xC00004
        .equ    CUENTA, 0xFF8020
        .text
inicio:
        move.w  #0x2700, %sr
        move.l  #vbl, 0xFFFD08
        lea     VDPC, %a0
        move.w  #0x8004, (%a0)
        move.w  #0x8174, (%a0)            | pantalla y VBL
        move.w  #0x8700, (%a0)            | el fondo: color 0
        move.l  #0xC0000000, (%a0)
        move.w  #0x000E, VDPD             | rojo
        bset    #1, 0xA12003              | DMNA: la Word RAM, para la secundaria
1:      btst    #1, 0xA12003
        beq.s   1b
        move.w  #0x1234, 0x030000         | RAM de programa $10000 (banco 0)
        move.w  #1, 0xA12010              | COMCMD0: las pruebas
        move.w  #0x2000, %sr
espera: move.w  0xA12020, %d0
        cmp.w   #0xC0DE, %d0
        bne.s   espera
2:      btst    #0, 0xA12003              | RET: la Word RAM, otra vez de la principal
        beq.s   2b
        move.l  0x210000, 0xFF8100        | lo que dejo alli la DMA del CDC
        move.l  0x210004, 0xFF8104
        move.l  #0xC0000000, VDPC
        move.w  #0x00E0, VDPD             | verde
bucle:  lea     0xA12020, %a1
        lea     0xFF8000, %a2
        moveq   #7, %d1
3:      move.w  (%a1)+, (%a2)+
        dbra    %d1, 3b
        bra.s   bucle
vbl:
        addq.l  #1, CUENTA
        bset    #0, 0xA12000              | IFL2: INT2 a la secundaria
        rte
