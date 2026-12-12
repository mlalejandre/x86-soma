@ SOMA_710_GBA: el arranque del cartucho de prueba (tests/asm/gba_710.c). Se construye:
@   arm-none-eabi-gcc -mthumb -mcpu=arm7tdmi -O2 -ffreestanding -nostdlib -T gba_710.ld gba_710_crt0.s gba_710.c -lgcc -o p.elf
@   arm-none-eabi-objcopy -O binary p.elf p.gba && python3 tools/gba_suma.py p.gba
@ SOMA_710_GBA: el arranque del cartucho de prueba
    .section .cabecera, "ax"
    .arm
    .global _start
_start:
    b inicio
    .fill 156, 1, 0            @ el logotipo (no se comprueba)
    .ascii "SOMA PRUEBA\0"     @ 0xA0: el titulo (12)
    .ascii "SOMA"              @ 0xAC: el codigo
    .ascii "01"                @ 0xB0: el fabricante
    .byte 0x96, 0, 0           @ 0xB2: fijo, unidad, tipo
    .fill 7, 1, 0
    .byte 0                    @ 0xBC: version
    .byte 0                    @ 0xBD: la suma (la pone tools)
    .byte 0, 0
inicio:
    mov r0, #0x12              @ IRQ
    msr cpsr_c, r0
    ldr sp, =0x03007FA0
    mov r0, #0x1F              @ sistema
    msr cpsr_c, r0
    ldr sp, =0x03007F00
    ldr r0, =__iw_rom          @ el codigo de la IWRAM, los datos y el bss
    ldr r1, =__iw_ini
    ldr r2, =__iw_fin
1:  cmp r1, r2
    ldrlt r3, [r0], #4
    strlt r3, [r1], #4
    blt 1b
    ldr r0, =__d_rom
    ldr r1, =__d_ini
    ldr r2, =__d_fin
2:  cmp r1, r2
    ldrlt r3, [r0], #4
    strlt r3, [r1], #4
    blt 2b
    ldr r1, =__b_ini
    ldr r2, =__b_fin
    mov r3, #0
3:  cmp r1, r2
    strlt r3, [r1], #4
    blt 3b
    ldr r0, =principal
    mov lr, pc
    bx r0
fin: b fin
    .ltorg

    .section .iwram, "ax"
    .arm
    .global irq_juego
irq_juego:                     @ la llama la BIOS (en ARM): cuenta y marca en 03007FF8
    mov r3, #0x04000000
    ldr r2, [r3, #0x200]       @ IE | IF << 16
    and r2, r2, r2, lsr #16    @ lo que ha llegado y esta pedido
    add r0, r3, #0x200
    strh r2, [r0, #2]          @ reconocer
    ldr r1, =0x03007FF8
    ldrh r0, [r1]
    orr r0, r0, r2
    strh r0, [r1]
    tst r2, #1                 @ el retrazado
    ldrne r1, =cuadros
    ldrne r0, [r1]
    addne r0, r0, #1
    strne r0, [r1]
    tst r2, #8                 @ el temporizador 0
    ldrne r1, =tiempos
    ldrne r0, [r1]
    addne r0, r0, #1
    strne r0, [r1]
    bx lr
    .ltorg
