/* SOMA_576_DIRECCIONES_AZAR: enlazado de los programas de usuario como PIE estatico (ET_DYN, -static-pie). Empiezan en 0: el nucleo
 * los carga en un sitio al azar del area de codigo (src/arch/x86_64/usermode.c) y aplica sus reubicaciones R_X86_64_RELATIVE.
 * Dos segmentos separados por pagina, como user.ld: codigo+rodata (R+X) y datos+bss (R+W). Nunca W+X. Las tablas del enlazado
 * dinamico (vacias salvo .rela.dyn) van con el codigo; .dynamic y los punteros a reubicar (.data.rel.ro, .got), con los datos. */
ENTRY(_start)
PHDRS
{
    text PT_LOAD FLAGS(5);   /* R + X */
    data PT_LOAD FLAGS(6);   /* R + W */
    dyn  PT_DYNAMIC FLAGS(6);
}
SECTIONS
{
    . = 0;
    .text   : { *(.text._start) *(.text .text.*) } :text
    .rodata : { *(.rodata .rodata.*) } :text
    .dynsym : { *(.dynsym) } :text
    .dynstr : { *(.dynstr) } :text
    .hash   : { *(.hash) } :text
    .gnu.hash : { *(.gnu.hash) } :text
    .rela.dyn : { *(.rela.dyn) *(.rela.*) } :text
    . = ALIGN(4096);
    .data.rel.ro : { *(.data.rel.ro .data.rel.ro.*) } :data
    .dynamic : { *(.dynamic) } :data :dyn
    .got    : { *(.got) *(.got.plt) } :data
    .data   : { *(.data .data.*) } :data
    .bss    : { *(.bss .bss.*) *(COMMON) } :data
    /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) *(.interp) }
}
