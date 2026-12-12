! SOMA_711_32X: shld y shad (SH-3) con lo que tiene el SH-2 (ver tests/asm/s32x_cpu_711.s): una TRAPA que hace el desplazamiento
.macro shld rm, rn
        mov.l   \rm, @-r15
        mov.l   \rn, @-r15
        trapa   #32
        mov.l   @r15+, \rn
        add     #4, r15
.endm
.macro shad rm, rn
        mov.l   \rm, @-r15
        mov.l   \rn, @-r15
        trapa   #33
        mov.l   @r15+, \rn
        add     #4, r15
.endm
