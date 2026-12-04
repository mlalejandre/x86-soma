/* arranque.h: SOMA_492_ARRANQUE: como se ha pedido arrancar SOMA en el menu de GRUB.
 *
 *   SOMA - Escritorio                -> (nada)                         el escritorio, como siempre
 *   SOMA - Terminal (modo texto)     -> soma.inicio=terminal           la terminal de SOMA a pantalla completa (sin escritorio);
 *                                                                      'vsoma' abre el escritorio
 *   SOMA - Modo a prueba de fallos   -> soma.inicio=seguro soma.seguro lo minimo: los drivers con interruptor apagados
 *                                                                      (soma.seguro, SOMA_156), sin /etc/init.sh ni /autoexec.cmd,
 *                                                                      y el escritorio lo dice en la barra
 *
 * Solo la logica pura (leer la linea de ordenes del arranque), para el nucleo y para la prueba del anfitrion
 * tests/test_arranque_492.c. "soma.seguro" sola (la entrada antigua del menu, o escrita a mano) tambien cuenta como a prueba de
 * fallos; "soma.inicio=terminal soma.seguro" es la terminal con lo minimo. */
#ifndef SOMA_ARRANQUE_H
#define SOMA_ARRANQUE_H

#define ARRANQUE_TERMINAL 1     /* arrancar en la terminal de SOMA (sin abrir el escritorio) */
#define ARRANQUE_FALLOS   2     /* modo a prueba de fallos */

/* 1 si la palabra exacta 'op' esta en la linea (separada por espacios) */
static inline int arranque_tiene(const char *linea, const char *op)
{
    for (const char *s = linea; s && *s; s++) {
        if (s != linea && s[-1] != ' ') continue;
        const char *a = s, *b = op;
        while (*a && *b && *a == *b) { a++; b++; }
        if (!*b && (*a == 0 || *a == ' ')) return 1;
    }
    return 0;
}
/* ARRANQUE_TERMINAL | ARRANQUE_FALLOS segun la linea de ordenes de GRUB (0 = el escritorio de siempre) */
static inline int arranque_de_linea(const char *linea)
{
    int m = 0;
    if (arranque_tiene(linea, "soma.inicio=terminal")) m |= ARRANQUE_TERMINAL;
    if (arranque_tiene(linea, "soma.inicio=seguro") || arranque_tiene(linea, "soma.seguro")) m |= ARRANQUE_FALLOS;
    return m;
}

int arranque_modo(void);        /* el del arranque actual (src/core/kernel.c); en AArch64 siempre 0 */

#endif
