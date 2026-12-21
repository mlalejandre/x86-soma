ENTRY(_start)

SECTIONS
{
    . = 1M;

    .text ALIGN(4096) :
    {
        __text_start = .;
        . = ALIGN(4);
        KEEP(*(.multiboot))
        /* SOMA_940_KPTI: el codigo de entrada y salida del nucleo, en paginas suyas: es lo unico ejecutable de la vista de usuario */
        . = ALIGN(4096);
        __kpti_texto_start = .;
        KEEP(*(.kpti_texto))
        . = ALIGN(4096);
        __kpti_texto_end = .;
        *(.text*)
        __text_end = .;
    }

    .rodata ALIGN(4096) :
    {
        __rodata_start = .;
        *(.rodata*)
        __rodata_end = .;
    }

    .data ALIGN(4096) :
    {
        __data_start = .;
        /* SOMA_940_KPTI: la bandera kpti_on, sola en su pagina (la vista de usuario la ve de solo lectura) */
        __kpti_datos_start = .;
        KEEP(*(.kpti_datos))
        . = ALIGN(4096);
        __kpti_datos_end = .;
        *(.data*)
        __data_end = .;
    }

    .bss ALIGN(4096) :
    {
        __bss_start = .;
        *(COMMON)
        *(.bss*)
        __bss_end = .;
    }

    __kernel_image_end = .;
    /* PARCHE 029: la virtqueue ya no esta clavada en 0x00800000. Va en la siguiente frontera de 2 MiB tras la imagen
       (hoy sigue siendo 0x00800000), asi que el kernel puede crecer hasta el limite real de la zona baja reservada por
       el PMM (16 MiB) en lugar de los ~57 KB de margen de antes. Al alinear a 2 MiB se conserva la pagina grande del
       arranque (sin partir ni cambiar permisos). */
    __virtq_start = ALIGN(0x200000);
    /* SOMA_641_NUCLEO_96: la zona baja pasa de 48 a 96 MiB (PMMC_LOWER): la imagen puede llegar a 94 MiB */
    ASSERT(__kernel_image_end <= 0x05E00000,
           "ERROR: la imagen del kernel supera 94 MiB (SOMA_641_NUCLEO_96): no cabe la virtqueue dentro de la zona baja reservada (96 MiB, PMMC_LOWER)")

    .virtio_queue __virtq_start (NOLOAD) :
    ALIGN(4096)
    {
        KEEP(*(.virtio_queue))
    }
    __virtq_end = .;

    ASSERT(
        SIZEOF(.virtio_queue) <= 12288,
        "ERROR: virtqueue demasiado grande"
    )
    ASSERT(__virtq_end <= 0x06000000,
           "ERROR: la virtqueue sale de los 96 MiB reservados por el PMM (PMMC_LOWER)")

    /DISCARD/ :
    {
        *(.eh_frame*)
        *(.comment*)
        *(.note*)
    }
}
