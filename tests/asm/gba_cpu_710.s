@ SOMA_710_GBA: el arranque de las pruebas del ARM7TDMI (tests/gba_cpu_710_prog.c):
@   arm-none-eabi-gcc -mthumb (o -marm) -mcpu=arm7tdmi -O2 -ffreestanding -nostdlib -Wl,-Ttext=0x08000000 -Wl,-e,_start gba_cpu_710.s gba_cpu_710_prog.c -lgcc
    .global _start
    .arm
_start:
    ldr sp, =0x03007F00
    ldr r0, =0x02000000
    ldr r1, =prueba
    mov lr, pc
    bx r1
    ldr r1, =0x02001000
    str r0, [r1]
fin: b fin
