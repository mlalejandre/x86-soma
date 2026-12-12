@ SOMA_710_GBA: la BIOS propia de la Game Boy Advance (los vectores, la interrupcion y la espera de interrupciones). Sus palabras
@ estan en src/apps/gba_bios.c.   arm-none-eabi-as gba_bios_710.s -o b.o && arm-none-eabi-objcopy -O binary b.o b.bin
    .arm
    .org 0
    b reset
    b .
    b swi
    b .
    b .
    nop
    b irq
    b .
reset:
    ldr pc, =0x08000000
    .ltorg
    .org 0x128
irq:
    stmfd sp!, {r0-r3, r12, lr}
    mov r0, #0x04000000
    add lr, pc, #0
    ldr pc, [r0, #-4]
    ldmfd sp!, {r0-r3, r12, lr}
    subs pc, lr, #4
    .org 0x140
swi:
    stmfd sp!, {r11, r12, lr}
    ldrb r12, [lr, #-2]
    stmfd sp!, {r2, r3}
    mov r3, #0x04000000
    cmp r0, #0
    beq espera
    ldrh r2, [r3, #-8]
    bic r2, r2, r1
    strh r2, [r3, #-8]
espera:
    mrs r2, cpsr
    bic r2, r2, #0x80
    msr cpsr_c, r2
    mov r2, #0
    strb r2, [r3, #0x301]
    mrs r2, cpsr
    orr r2, r2, #0x80
    msr cpsr_c, r2
    ldrh r2, [r3, #-8]
    ands r2, r2, r1
    beq espera
    ldrh r2, [r3, #-8]
    bic r2, r2, r1
    strh r2, [r3, #-8]
    ldmfd sp!, {r2, r3}
    ldmfd sp!, {r11, r12, lr}
    movs pc, lr
