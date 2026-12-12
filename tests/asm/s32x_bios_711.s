! SOMA_711_32X: la BIOS propia de los SH-2 del 32X (fuente de S32X_BIOS_M y S32X_BIOS_S en src/apps/s32x.c).
! sh4-linux-gnu-as -big --isa=sh2. Lo demas que hace la BIOS de verdad (copiar el programa del cartucho a la SDRAM, el VBR y el GBR)
! lo hace s32x.c al soltar los SH-2. El maestro espera un poco (a que la 68000 acabe de limpiar), escribe "M_OK" en el primer
! registro de comunicacion y salta a donde dice el cartucho (0x3E0); el esclavo espera a ver "M_OK", escribe "S_OK" y salta (0x3E4).
        .text
        .global maestro, esclavo
maestro:
        .long   inicio_m - maestro      ! 0: PC al encender
        .long   0x06040000              ! 1: pila
        .long   inicio_m - maestro      ! 2: PC al reiniciar
        .long   0x06040000              ! 3: pila
        .fill   76, 4, 0x200            ! el resto de vectores: a la trampa
        .org    0x200
trampa_m:
        bra     trampa_m
        nop
inicio_m:
        mov.l   espera_m, r1
1:      dt      r1
        bf      1b
        mov.l   mok_m, r0
        mov.l   r0, @(0x20, gbr)
        mov.l   pini_m, r1
        mov.l   @r1, r2
        jmp     @r2
        nop
        .align  2
espera_m: .long 0x10000
mok_m:  .ascii  "M_OK"
pini_m: .long   0x220003E0
        .org    0x800

esclavo:
        .long   inicio_s - esclavo
        .long   0x0603F800
        .long   inicio_s - esclavo
        .long   0x0603F800
        .fill   124, 4, 0x200
        .org    0x800 + 0x200
trampa_s:
        bra     trampa_s
        nop
inicio_s:
        mov.l   mok_s, r1
1:      mov.l   @(0x20, gbr), r0
        cmp/eq  r0, r1
        bf      1b
        mov.l   sok_s, r0
        mov.l   r0, @(0x24, gbr)
        mov.l   pini_s, r1
        mov.l   @r1, r2
        jmp     @r2
        nop
        .align  2
mok_s:  .ascii  "M_OK"
sok_s:  .ascii  "S_OK"
pini_s: .long   0x220003E4
        .org    0x800 + 0x400
