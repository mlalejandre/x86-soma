! SOMA_711_32X: la parte de los SH-2 del cartucho de prueba del 32X (con tests/asm/s32x_711.c, tests/asm/s32x_ayuda_711.s y
! tests/gba_cpu_710_prog.c; la de la 68000 es tests/asm/s32x_711_68k.s; lo junta tests/asm/s32x_711_hace.py). Se copia a la
! SDRAM (0x06000000) al soltar los SH-2. Las tablas de vectores: la del maestro en 0x06000000 y la del esclavo en 0x06000200.
        .text
        .global _start, m_inicio, s_inicio
_start:
vec_m:
        .fill   32, 4, 0
        .long   __sh_shld, __sh_shad            ! 32, 33: las macros de desplazamiento
        .fill   36, 4, 0
        .long   isr_v                           ! 70: V
        .fill   57, 4, 0
vec_s:
        .fill   32, 4, 0
        .long   __sh_shld, __sh_shad
        .fill   33, 4, 0
        .long   isr_pwm                         ! 67: PWM
        .long   isr_cmd                         ! 68: CMD
        .fill   12, 4, 0
        .long   isr_wdt                         ! 81: el perro guardian (VCRWDT = 0x51)
        .fill   46, 4, 0

m_inicio:
        mov.l   f_maestro, r0
        jsr     @r0
        nop
1:      bra     1b
        nop
s_inicio:
        mov.l   f_esclavo, r0
        jsr     @r0
        nop
2:      bra     2b
        nop
        .align  2
f_maestro: .long maestro
f_esclavo: .long esclavo

! una interrupcion que llama a una funcion de C (que guarda r8-r14)
.macro isr nombre, funcion
\nombre:
        mov.l   r0, @-r15
        mov.l   r1, @-r15
        mov.l   r2, @-r15
        mov.l   r3, @-r15
        mov.l   r4, @-r15
        mov.l   r5, @-r15
        mov.l   r6, @-r15
        mov.l   r7, @-r15
        sts.l   pr, @-r15
        sts.l   mach, @-r15
        sts.l   macl, @-r15
        mov.l   1f, r0
        jsr     @r0
        nop
        lds.l   @r15+, macl
        lds.l   @r15+, mach
        lds.l   @r15+, pr
        mov.l   @r15+, r7
        mov.l   @r15+, r6
        mov.l   @r15+, r5
        mov.l   @r15+, r4
        mov.l   @r15+, r3
        mov.l   @r15+, r2
        mov.l   @r15+, r1
        mov.l   @r15+, r0
        rte
        nop
        .align  2
1:      .long   \funcion
.endm
        isr     isr_v, int_v
        isr     isr_pwm, int_pwm
        isr     isr_cmd, int_cmd
        isr     isr_wdt, int_wdt

        .global abre_int, duerme
abre_int:                                       ! SR.I = 0
        mov     #0, r0
        rts
        ldc     r0, sr
duerme:
        sleep
        rts
        nop
