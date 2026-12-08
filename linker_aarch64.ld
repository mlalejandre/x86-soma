ENTRY(_start)
SECTIONS
{
    . = DEFINED(SOMA_BASE) ? SOMA_BASE : 0x40080000;   /* PARCHE 058: --defsym=SOMA_BASE=... (Raspberry Pi: 0x80000) */
    .text : {
        __text_start = .;
        *(.text.boot)
        *(.text*)
        __text_end = .;
    }
    .rodata : { *(.rodata*) }
    .data : { *(.data*) }
    . = ALIGN(16);
    .bss : {
        __bss_start = .;
        *(.bss*)
        *(COMMON)
        . = ALIGN(16);
        __bss_end = .;
    }
    . = ALIGN(4096);
    .virtio_queue : { *(.virtio_queue) }
    /* PARCHE 058: pila del arranque dentro de la imagen (ya no en una direccion fija de QEMU virt) */
    .boot_stack (NOLOAD) : { . = ALIGN(4096); . += 0x40000; __stack_top = .; }
}
/* SOMA_374_PRUEBAS_RAPIDAS: la imagen no puede entrar en el heap (SOMA_HEAP_START de platform.h). Antes crecio en silencio por
 * encima y el VFS escribia sobre el bss. --defsym=SOMA_LIMITE=... lo cambia por plataforma (Pi 5: las pilas en 0x10000000). */
/* SOMA_640_GITHUB: QEMU virt, hasta 0x44000000 (el heap empieza ahi) */
ASSERT(__stack_top <= (DEFINED(SOMA_LIMITE) ? SOMA_LIMITE : 0x44000000), "SOMA: la imagen del nucleo aarch64 invade el heap: sube SOMA_HEAP_START en src/arch/aarch64/platform.h")
