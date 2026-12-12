! SOMA_711_32X: lo que le falta a gcc (compilando para SH-4) en un SH-2: shld y shad por TRAPA #32 y #33 (las macros de
! tests/asm/s32x_mac_711.s), la division con DIV1 (-mdiv=call-div1) y __popcountsi2. Lo usan las pruebas del procesador
! (tests/asm/s32x_cpu_711.s) y el cartucho de prueba (tests/asm/s32x_711_sh.s).
        .text
        .global __sh_shld, __sh_shad, __udivsi3, __sdivsi3, __popcountsi2
! TRAPA deja el PC en @r15 y SR en @(4,r15); el valor esta en @(8,r15) y la cantidad en @(12,r15) (los deja la macro); el
! resultado va en @(8,r15). No toca nada mas (y RTE devuelve T).
__sh_shld:
        mov.l   r0, @-r15
        mov.l   r1, @-r15
        mov.l   r2, @-r15
        stc.l   sr, @-r15
        mov.l   @(24, r15), r0
        mov.l   @(28, r15), r1
        mov     #31, r2
        cmp/pz  r1
        bf      2f
        and     r2, r1
1:      tst     r1, r1
        bt      9f
        shll    r0
        bra     1b
        add     #-1, r1
2:      and     r2, r1
        tst     r1, r1
        bf      3f
        bra     9f
        mov     #0, r0
3:      not     r1, r1
        and     r2, r1
        add     #1, r1
4:      shlr    r0
        dt      r1
        bf      4b
9:      mov.l   r0, @(24, r15)
        ldc.l   @r15+, sr
        mov.l   @r15+, r2
        mov.l   @r15+, r1
        mov.l   @r15+, r0
        rte
        nop

__sh_shad:
        mov.l   r0, @-r15
        mov.l   r1, @-r15
        mov.l   r2, @-r15
        stc.l   sr, @-r15
        mov.l   @(24, r15), r0
        mov.l   @(28, r15), r1
        mov     #31, r2
        cmp/pz  r1
        bf      2f
        and     r2, r1
1:      tst     r1, r1
        bt      9f
        shll    r0
        bra     1b
        add     #-1, r1
2:      and     r2, r1
        tst     r1, r1
        bf      3f
        cmp/pz  r0
        bt/s    9f
        mov     #0, r0
        bra     9f
        mov     #-1, r0
3:      not     r1, r1
        and     r2, r1
        add     #1, r1
4:      shar    r0
        dt      r1
        bf      4b
9:      mov.l   r0, @(24, r15)
        ldc.l   @r15+, sr
        mov.l   @r15+, r2
        mov.l   @r15+, r1
        mov.l   @r15+, r0
        rte
        nop

! r0 = r4 / r5 sin signo, con DIV1; guarda todo lo demas
__udivsi3:
        mov.l   r1, @-r15
        mov.l   r4, @-r15
        div0u
        mov     #0, r1
        .rept   32
        rotcl   r4
        div1    r5, r1
        .endr
        rotcl   r4
        mov     r4, r0
        mov.l   @r15+, r4
        rts
        mov.l   @r15+, r1

! r0 = r4 / r5 con signo
__sdivsi3:
        mov.l   r1, @-r15
        mov.l   r2, @-r15
        mov.l   r3, @-r15
        mov.l   r4, @-r15
        mov     r4, r2
        xor     r5, r2
        cmp/pz  r4
        bt      1f
        neg     r4, r4
1:      mov     r5, r3
        cmp/pz  r3
        bt      2f
        neg     r3, r3
2:      div0u
        mov     #0, r1
        .rept   32
        rotcl   r4
        div1    r3, r1
        .endr
        rotcl   r4
        cmp/pz  r2
        bt      3f
        neg     r4, r4
3:      mov     r4, r0
        mov.l   @r15+, r4
        mov.l   @r15+, r3
        mov.l   @r15+, r2
        rts
        mov.l   @r15+, r1

__popcountsi2:
        mov     #0, r0
1:      tst     r4, r4
        bt      2f
        shlr    r4
        bf      1b
        bra     1b
        add     #1, r0
2:      rts
        nop
