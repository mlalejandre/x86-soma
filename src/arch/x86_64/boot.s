.section .multiboot
.align 4
.long 0x1BADB002
.long 0x00000000
.long -(0x1BADB002 + 0x00000000)

/* SOMA_154_T480S: cabecera Multiboot 2 (GRUB la usa con la orden "multiboot2", tambien en UEFI). Pide un framebuffer
 * lineal de 32 bits sin imponer tamano (GRUB usa gfxpayload/gfxmode, o el modo nativo del firmware). La cabecera
 * Multiboot 1 de arriba sigue sirviendo para la entrada de QEMU de siempre ("multiboot"). */
.align 8
mb2_header_start:
.long 0xE85250D6
.long 0
.long mb2_header_end - mb2_header_start
.long -(0xE85250D6 + 0 + (mb2_header_end - mb2_header_start))
.align 8
mb2_tag_fb:
.short 5
.short 1
.long 20
.long 0
.long 0
.long 32
.align 8
.short 0
.short 0
.long 8
mb2_header_end:

.section .text
.code32

.global _start
.extern kernel_main

_start:
    cli

    /* Preservar informacion de arranque entregada por GRUB/Multiboot */
    movl %eax, multiboot_magic
    movl %ebx, multiboot_info_addr

    /* SOMA_154_T480S: con Multiboot 2 la estructura de informacion puede estar en cualquier sitio por debajo de 4 GiB
     * (en UEFI, a menudo por encima del primer GiB, que es lo unico que se proyecta al entrar en modo largo). Aqui, en
     * modo protegido de 32 bits sin paginacion, se copia entera a memoria del nucleo. */
    cmpl $0x36D76289, %eax
    jne 1f
    movl (%ebx), %ecx
    cmpl $32768, %ecx
    jbe 2f
    movl $32768, %ecx
2:
    movl %ebx, %esi
    movl $mb2_copy, %edi
    cld
    rep movsb
    movl $mb2_copy, multiboot_info_addr
1:

    movl $stack_top, %esp

    call setup_long_mode

    lgdt gdt64_desc
    ljmp $0x08, $long_mode_start


setup_long_mode:

    movl $pml4_table, %edi
    xorl %eax, %eax
    movl $512, %ecx
    rep stosl

    movl $pdpt_table, %edi
    xorl %eax, %eax
    movl $512, %ecx
    rep stosl

    movl $pd_table, %edi
    xorl %eax, %eax
    movl $1024, %ecx
    rep stosl

    movl $pdpt_table, %eax
    orl $0x3, %eax
    movl %eax, pml4_table

    movl $pd_table, %eax
    orl $0x3, %eax
    movl %eax, pdpt_table

    movl $pd_table, %edi
    xorl %ebx, %ebx
    movl $512, %ecx

map_pd:
    movl %ebx, %eax
    orl $0x83, %eax
    movl %eax, (%edi)
    movl $0, 4(%edi)

    addl $0x200000, %ebx
    addl $8, %edi

    loop map_pd

    /*
     * Enable PAE and OSFXSR.
     *
     * PAE:
     *   CR4 bit 5
     *
     * OSFXSR:
     *   CR4 bit 9
     *
     * GCC may generate SSE/SSE2 instructions for x86-64
     * code. CR4.OSFXSR must therefore be enabled before
     * executing compiled C code that uses those instructions.
     */
    /* CR4: PAE (bit 5), OSFXSR (bit 9), OSXMMEXCPT (bit 10) = 0x620 */
    movl %cr4, %eax
    orl $0x620, %eax
    movl %eax, %cr4

    movl $pml4_table, %eax
    movl %eax, %cr3

    movl $0xC0000080, %ecx
    rdmsr
    orl $0x900, %eax    /* Bit 8 (LME) + Bit 11 (NXE: No-Execute Enable) */
    wrmsr

    /* CR0: limpiar EM (bit 2), fijar MP (bit 1), PG (bit 31), PE (bit 0) */
    movl %cr0, %eax
    andl $~(1 << 2), %eax
    orl $(1 << 1), %eax
    orl $0x80000001, %eax
    movl %eax, %cr0

    ret


.align 8
.global gdt64
.global gdt64_desc

gdt64:
    .quad 0x0000000000000000        /* 0x00: Descriptor Nulo */
    .quad 0x00AF9A000000FFFF        /* 0x08: Codigo Ring 0 64 bits */
    .quad 0x00AF92000000FFFF        /* 0x10: Datos Ring 0 64 bits */
    .quad 0x00CFF3000000FFFF        /* 0x18: Datos Ring 3 (SOMA_PARCHE_014_RING3; SYSRET: SS = STAR+8). Bit "accedido" ya puesto: la GDT esta en .text de solo lectura y la CPU escribiria ahi al cargar el selector */
    .quad 0x00AFFB000000FFFF        /* 0x20: Codigo Ring 3 64 bits (SYSRET: CS = STAR+16), accedido ya puesto */
    .quad 0x0000000000000000        /* 0x28: TSS low (cargado en C) */
    .quad 0x0000000000000000        /* 0x30: TSS high (cargado en C) */

gdt64_end:

gdt64_desc:
    .word gdt64_end - gdt64 - 1
    .long gdt64


.section .text
.code64

long_mode_start:

    /* Cargar selectores de segmento de datos de 64 bits canonicos */
    movw $0x10, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %ss
    xorw %ax, %ax
    movw %ax, %fs
    movw %ax, %gs

    movq $stack_top, %rsp
    xorq %rbp, %rbp

    andq $-16, %rsp

    call ssp_randomize          /* PARCHE 132: canario aleatorio ANTES de que haya funciones protegidas en curso */
    call kernel_main

halt:
    hlt
    jmp halt

/* ====================================================================
 * Stubs de Interrupcion y Excepciones x86_64
 * SOMA_940_KPTI: todo esto va en .kpti_texto (mapeado tambien en la vista de usuario: se ejecuta con el CR3 de un proceso
 * hasta que isr_common_stub pone el del nucleo). Ver kpti.c.
 * ==================================================================== */
.section .kpti_texto, "ax", @progbits
.macro ISR_NOERR index
.global isr_stub_\index
isr_stub_\index:
    pushq $0
    pushq $\index
    jmp isr_common_stub
.endm

.macro ISR_ERR index
.global isr_stub_\index
isr_stub_\index:
    pushq $\index
    jmp isr_common_stub
.endm

ISR_NOERR 0
ISR_NOERR 1
ISR_NOERR 2
ISR_NOERR 3
ISR_NOERR 4
ISR_NOERR 5
ISR_NOERR 6
ISR_NOERR 7
ISR_ERR   8
ISR_NOERR 9
ISR_ERR   10
ISR_ERR   11
ISR_ERR   12
ISR_ERR   13
ISR_ERR   14
ISR_NOERR 15
ISR_NOERR 16
ISR_ERR   17
ISR_NOERR 18
ISR_NOERR 19
ISR_NOERR 20
ISR_ERR   21
ISR_NOERR 22
ISR_NOERR 23
ISR_NOERR 24
ISR_NOERR 25
ISR_NOERR 26
ISR_NOERR 27
ISR_NOERR 28
ISR_NOERR 29
ISR_ERR   30
ISR_NOERR 31
ISR_NOERR 32
ISR_NOERR 33
/* PARCHE 108: IRQ 2..15 del PIC (vectores 34..47). Antes no tenian puerta: una IRQ espuria (7/15) acababa en #NP y panico del kernel */
ISR_NOERR 34
ISR_NOERR 35
ISR_NOERR 36
ISR_NOERR 37
ISR_NOERR 38
ISR_NOERR 39
ISR_NOERR 40
ISR_NOERR 41
ISR_NOERR 42
ISR_NOERR 43
ISR_NOERR 44
ISR_NOERR 45
ISR_NOERR 46
ISR_NOERR 47
ISR_NOERR 64      /* PARCHE 038: interrupcion del temporizador del LAPIC (autotest de apic) */
ISR_NOERR 65      /* SOMA_575_RED_AVISA: la tarjeta de red (MSI) */
ISR_NOERR 66      /* SOMA_576_SCI_AVISA: el SCI de ACPI por el IOAPIC */
ISR_NOERR 67      /* SOMA_870_NAVEGADOR_NUCLEOS: un hilo de calculo ha pedido una pagina (IPI al nucleo 0) */
ISR_NOERR 68      /* SOMA_1640_USB_AVISA: el controlador USB (MSI) */
ISR_NOERR 69      /* SOMA_1641_DISCO_AVISA: NVMe (MSI) */
ISR_NOERR 70      /* SOMA_1641_DISCO_AVISA: SATA (MSI) */
ISR_NOERR 71      /* SOMA_1642_AHORRO_A_PRUEBA: WiFi (MSI) */
ISR_NOERR 255     /* PARCHE 038: vector espurio del LAPIC (SVR = 0x1FF) */

.extern isr_exception_handler

/* SOMA_940_KPTI: vectores con pila IST (NMI, #DF, #PF, #MC): su marco esta siempre en la cima de la IST y la ranura de 8 bytes
 * de encima (la TSS deja 16 libres, idt.c) guarda el CR3 con el que se entro */
.macro KPTI_ES_IST reg, si
    cmpq $2, \reg
    je \si
    cmpq $8, \reg
    je \si
    cmpq $14, \reg
    je \si
    cmpq $18, \reg
    je \si
.endm

/* SOMA_1642_AHORRO_A_PRUEBA (PCID, kpti.c): reg = el CR3 con que se ha llegado de ring 3, ya sin el bit 12. Si lleva la etiqueta 1 (solo el nucleo 0 con PCID) se pasa a la 0, la
 * del nucleo, sin vaciar lo que la TLB guarda de ella (bit 63) */
.macro KPTI_SIN_VACIAR reg
    btrq $0, \reg
    jnc 77f
    btsq $63, \reg
77:
.endm

isr_common_stub:
    /* SOMA_940_KPTI: entrada. rsp: vector(0) error(8) rip(16) cs(24) rflags rsp ss */
    testb $1, kpti_on(%rip)
    jz 8f
    pushq %rax                          /* rax(0) vector(8) error(16) rip(24) cs(32) ... ss(56) [ranura IST o T](64) */
    movq 8(%rsp), %rax
    KPTI_ES_IST %rax, 5f
    movq %cr3, %rax
    btrq $12, %rax
    jnc 3f                              /* ya estaba el del nucleo */
    KPTI_SIN_VACIAR %rax
    movq %rax, %cr3
3:  testb $3, 32(%rsp)
    jz 7f                               /* ring 0 con el CR3 de usuario (un iretq de kpti_iret que fallo): sigue en esta pila */
    /* desde ring 3 por el trampolin: rsp = T - 64 y en [T] esta la pila de verdad del hilo; se copia el marco alli */
    pushq %rbx
    movq 72(%rsp), %rbx
    subq $72, %rbx
    movq 0(%rsp), %rax
    movq %rax, 0(%rbx)
    movq 8(%rsp), %rax
    movq %rax, 8(%rbx)
    movq 16(%rsp), %rax
    movq %rax, 16(%rbx)
    movq 24(%rsp), %rax
    movq %rax, 24(%rbx)
    movq 32(%rsp), %rax
    movq %rax, 32(%rbx)
    movq 40(%rsp), %rax
    movq %rax, 40(%rbx)
    movq 48(%rsp), %rax
    movq %rax, 48(%rbx)
    movq 56(%rsp), %rax
    movq %rax, 56(%rbx)
    movq 64(%rsp), %rax
    movq %rax, 64(%rbx)
    movq %rbx, %rsp
    popq %rbx
    jmp 7f
5:  movq %cr3, %rax                     /* IST: se guarda el CR3 de entrada y se pone el del nucleo */
    movq %rax, 64(%rsp)
    btrq $12, %rax
    jnc 7f
    KPTI_SIN_VACIAR %rax
    movq %rax, %cr3
7:  popq %rax
8:
    pushq %r15
    pushq %r14
    pushq %r13
    pushq %r12
    pushq %r11
    pushq %r10
    pushq %r9
    pushq %r8
    pushq %rbp
    pushq %rdi
    pushq %rsi
    pushq %rdx
    pushq %rcx
    pushq %rbx
    pushq %rax

    movq %rsp, %rdi
    cld
    call isr_exception_handler

    popq %rax
    popq %rbx
    popq %rcx
    popq %rdx
    popq %rsi
    popq %rdi
    popq %rbp
    popq %r8
    popq %r9
    popq %r10
    popq %r11
    popq %r12
    popq %r13
    popq %r14
    popq %r15

    /* SOMA_940_KPTI: vuelta a ring 0 desde un vector IST que interrumpio con el CR3 de usuario (NMI en una ventana): se repone */
    testb $1, kpti_on(%rip)
    jz 9f
    testb $3, 24(%rsp)
    jnz 9f
    pushq %rax
    movq 8(%rsp), %rax
    KPTI_ES_IST %rax, 6f
    jmp 7f
6:  movq 64(%rsp), %rax
    btq $12, %rax
    jnc 7f
    movq %rax, %cr3
7:  popq %rax
9:  addq $16, %rsp
    /* sigue en kpti_iret */

/* SOMA_940_KPTI: vuelta comun de interrupcion (isr_common_stub, los stubs de smp.c, usermode_enter, smp_user_enter): rsp apunta
 * al marco de iretq y los registros ya son los de vuelta. A ring 3 con KPTI: el marco va al trampolin de este nucleo (T, el
 * TSS.rsp0 que se lee con str/sgdt) y se pone la PML4 de usuario (CR3 | 0x1000) antes del iretq. */
.global kpti_iret
kpti_iret:
    testb $3, 8(%rsp)
    jz isr_vuelta_iretq
    testb $1, kpti_on(%rip)
    jz isr_vuelta_iretq
    cli
    pushq %rax
    pushq %rbx
    pushq %rcx
    subq $16, %rsp
    sgdt (%rsp)
    movq 2(%rsp), %rbx                  /* base de la GDT de este nucleo */
    addq $16, %rsp
    xorl %eax, %eax
    str %ax
    andl $0xFFF8, %eax
    addq %rax, %rbx                     /* su descriptor de TSS */
    movl 8(%rbx), %ecx
    shlq $32, %rcx
    movzbl 7(%rbx), %eax
    shll $24, %eax
    orq %rax, %rcx
    movzbl 4(%rbx), %eax
    shll $16, %eax
    orq %rax, %rcx
    movzwl 2(%rbx), %eax
    orq %rax, %rcx                      /* la TSS */
    movq 4(%rcx), %rbx                  /* T = TSS.rsp0 */
    subq $64, %rbx                      /* rcx rbx rax rip cs rflags rsp ss */
    movq 0(%rsp), %rax
    movq %rax, 0(%rbx)
    movq 8(%rsp), %rax
    movq %rax, 8(%rbx)
    movq 16(%rsp), %rax
    movq %rax, 16(%rbx)
    movq 24(%rsp), %rax
    movq %rax, 24(%rbx)
    movq 32(%rsp), %rax
    movq %rax, 32(%rbx)
    movq 40(%rsp), %rax
    movq %rax, 40(%rbx)
    movq 48(%rsp), %rax
    movq %rax, 48(%rbx)
    movq 56(%rsp), %rax
    movq %rax, 56(%rbx)
    movq %rbx, %rsp
    movq %cr3, %rax
    orq $0x1000, %rax
    cmpq kpti_pcid_tss(%rip), %rcx      /* SOMA_1642_AHORRO_A_PRUEBA: con PCID, solo el nucleo 0 (su TSS); sin el, aqui hay un 0 */
    jne 5f
    orq $1, %rax                        /* la vista de usuario, con su etiqueta */
    cmpl $0, kpti_vacia(%rip)
    jne 4f
    btsq $63, %rax                      /* nada ha cambiado desde la ultima vez: su TLB sigue valiendo */
    jmp 5f
4:  movl $0, kpti_vacia(%rip)
5:  movq %rax, %cr3                     /* desde aqui solo esta mapeado lo de la sombra */
    popq %rcx
    popq %rbx
    popq %rax
    .global isr_vuelta_iretq            /* SOMA_773_IRET: si esta vuelta falla, idt.c sabe que es aqui */
isr_vuelta_iretq:
    iretq

/* SOMA_940_KPTI: entradas de las IPI de smp.c (sin vector ni codigo de error: rip(0) cs(8) ...). Desde ring 3 llegan al trampolin:
 * pone el CR3 del nucleo y copia el marco a la pila de verdad ([T]); luego el stub de siempre, que vuelve por kpti_iret. */
.macro KPTI_IPI nombre, destino
.global \nombre
\nombre:
    testb $1, kpti_on(%rip)
    jz \destino
    pushq %rax                          /* rax(0) rip(8) cs(16) rflags rsp ss(40) [T](48) */
    movq %cr3, %rax
    btrq $12, %rax
    jnc 2f
    KPTI_SIN_VACIAR %rax
    movq %rax, %cr3
2:  testb $3, 16(%rsp)
    jz 1f
    pushq %rbx
    movq 56(%rsp), %rbx
    subq $56, %rbx
    movq 0(%rsp), %rax
    movq %rax, 0(%rbx)
    movq 8(%rsp), %rax
    movq %rax, 8(%rbx)
    movq 16(%rsp), %rax
    movq %rax, 16(%rbx)
    movq 24(%rsp), %rax
    movq %rax, 24(%rbx)
    movq 32(%rsp), %rax
    movq %rax, 32(%rbx)
    movq 40(%rsp), %rax
    movq %rax, 40(%rbx)
    movq 48(%rsp), %rax
    movq %rax, 48(%rbx)
    movq %rbx, %rsp
    popq %rbx
1:  popq %rax
    jmp \destino
.endm
KPTI_IPI kpti_smp_wake, smp_wake_stub
KPTI_IPI kpti_smp_kick, smp_kick_stub
KPTI_IPI kpti_smp_tlb, smp_tlb_stub

.section .rodata
.align 8
.global isr_stub_table
isr_stub_table:
    .quad isr_stub_0,  isr_stub_1,  isr_stub_2,  isr_stub_3
    .quad isr_stub_4,  isr_stub_5,  isr_stub_6,  isr_stub_7
    .quad isr_stub_8,  isr_stub_9,  isr_stub_10, isr_stub_11
    .quad isr_stub_12, isr_stub_13, isr_stub_14, isr_stub_15
    .quad isr_stub_16, isr_stub_17, isr_stub_18, isr_stub_19
    .quad isr_stub_20, isr_stub_21, isr_stub_22, isr_stub_23
    .quad isr_stub_24, isr_stub_25, isr_stub_26, isr_stub_27
    .quad isr_stub_28, isr_stub_29, isr_stub_30, isr_stub_31
    .quad isr_stub_32, isr_stub_33, isr_stub_34, isr_stub_35
    .quad isr_stub_36, isr_stub_37, isr_stub_38, isr_stub_39
    .quad isr_stub_40, isr_stub_41, isr_stub_42, isr_stub_43
    .quad isr_stub_44, isr_stub_45, isr_stub_46, isr_stub_47

.section .text


.section .data
.align 8
.global multiboot_magic
.global multiboot_info_addr
multiboot_magic:
    .long 0
multiboot_info_addr:
    .long 0

.section .bss
.align 8
.global mb2_copy
mb2_copy:
    .space 32768
.section .bss

.align 4096
.global kpila_arranque_guarda
kpila_arranque_guarda:          /* SOMA_606_KASLR: pagina de guarda (no presente tras el arranque): un desbordamiento falla */
    .skip 4096
stack_bottom:
    .skip 65536

stack_top:

/* SOMA_940_KPTI: la PML4 del nucleo en una frontera de 8 KiB (bit 12 a 0): con KPTI ese bit dice "PML4 de usuario" */
.align 8192

pml4_table:
    .skip 4096

pdpt_table:
    .skip 4096

pd_table:
    .skip 8192

.section .note.GNU-stack,"",@progbits
