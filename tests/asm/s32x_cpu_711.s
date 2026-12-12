! SOMA_711_32X: el arranque de las pruebas del SH-2 (tests/gba_cpu_710_prog.c, el mismo C que en el ARM y en el anfitrion) y lo que
! le falta a gcc para un SH-2: no hay compilador de SH-2 en Ubuntu, asi que se compila para SH-4 sin coma flotante y se ensambla
! para SH-2 (que rechaza lo que no exista en el SH-2); los desplazamientos variables del SH-3 (shld, shad) se cambian por las
! macros de tests/asm/s32x_mac_711.s, que las hacen con TRAPA #32 y #33 (aqui), y la division va con DIV1 (-mdiv=call-div1):
!   sh4-linux-gnu-gcc -mb -m4-nofpu -mdiv=call-div1 -O2 -ffreestanding -fno-builtin -S tests/gba_cpu_710_prog.c -o p.s
!   cat tests/asm/s32x_mac_711.s p.s > q.s
!   sh4-linux-gnu-as -big --isa=sh2 tests/asm/s32x_cpu_711.s -o a.o; sh4-linux-gnu-as -big --isa=sh2 tests/asm/s32x_ayuda_711.s -o y.o
!   sh4-linux-gnu-as -big --isa=sh2 q.s -o b.o
!   sh4-linux-gnu-ld -N -EB -Ttext 0x06000000 -e _start a.o y.o b.o -o p.elf; sh4-linux-gnu-objcopy -O binary p.elf p.bin
!   python3 tests/s32x_cpu_711.py ... (el binario va en hexadecimal en ese archivo)
        .text
        .global _start
_start:
        mova    vectores, r0
        ldc     r0, vbr
        mov.l   pila, r15
        mov.l   salida, r4
        mov.l   fprueba, r0
        jsr     @r0
        nop
        mov.l   fin, r1
        mov.l   r0, @r1
1:      bra     1b
        nop
        .align  2
pila:   .long   0x06040000
salida: .long   0x06030000
fin:    .long   0x06031000
fprueba: .long  prueba
vectores:
        .fill   32, 4, 0
        .long   __sh_shld, __sh_shad

