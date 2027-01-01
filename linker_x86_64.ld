ENTRY(_start)

/* SOMA_1628_BSS_PEREZOSO: los segmentos, a mano: la zona .perezoso no es un PT_LOAD (GRUB intentaria darle memoria en 448 GiB) */
PHDRS
{
    codigo   PT_LOAD FLAGS(5);
    lectura  PT_LOAD FLAGS(4);
    datos    PT_LOAD FLAGS(6);
    cola     PT_LOAD FLAGS(6);
    perezoso PT_NULL;
}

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
    } :codigo

    .rodata ALIGN(4096) :
    {
        __rodata_start = .;
        *(.rodata*)
        *(.lrodata*)                       /* SOMA_1628_BSS_PEREZOSO: constantes grandes de los archivos compilados con GRANDES */
        __rodata_end = .;
    } :lectura

    .data ALIGN(4096) :
    {
        __data_start = .;
        /* SOMA_940_KPTI: la bandera kpti_on, sola en su pagina (la vista de usuario la ve de solo lectura) */
        __kpti_datos_start = .;
        KEEP(*(.kpti_datos))
        . = ALIGN(4096);
        __kpti_datos_end = .;
        *(.data*)
        *(.ldata*)
        __data_end = .;
    } :datos

    .bss ALIGN(4096) :
    {
        __bss_start = .;
        *(COMMON)
        *(.bss*)
        __bss_end = .;
    } :datos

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
    } :cola
    __virtq_end = .;

    ASSERT(
        SIZEOF(.virtio_queue) <= 12288,
        "ERROR: virtqueue demasiado grande"
    )
    ASSERT(__virtq_end <= 0x05F80000,
           "ERROR: la virtqueue pisa la caja negra (CAJA_DIR en src/arch/x86_64/caja.h), al final de los 96 MiB de PMMC_LOWER")

    /* SOMA_1628_BSS_PEREZOSO: arrays grandes a cero, con memoria solo cuando se tocan (src/arch/x86_64/perezosa.c; PZ_VA) */
    .perezoso 0x0000007000000000 (NOLOAD) :
    {
        __pz_ini = .;
        *(.lbss*)
        *(LARGE_COMMON)
        __pz_fin = .;
    } :perezoso

    /DISCARD/ :
    {
        *(.eh_frame*)
        *(.comment*)
        *(.note*)
    }
}
