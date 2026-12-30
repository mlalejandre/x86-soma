/* SOMA_1409_NEOSCRIPT: el lenguaje de los juegos de Neo Geo. Se escribe como Python, con tipos de tamano fijo, y se compila a codigo del 68000:
 * ni interprete, ni memoria dinamica, ni nada que no se vea. Sale ensamblador para neo_ens.c. Se explica en docs/NEOSCRIPT.md.
 *
 * Puro: la memoria la da deco_alloc y los archivos, struct deco_es. Sin coma flotante. En x86_64 corre en decosvc (ring 3), con 64 KB de pila:
 * todo lo que se anida lleva tope. Prueba: tests/test_ng_1409.c */
#ifndef SOMA_NEO_NS_H
#define SOMA_NEO_NS_H
#include "neo_ens.h"
struct ns_res {
    struct tx sal;                        /* el ensamblador, para neo_ens */
    struct tx err; int nerr;              /* los errores, uno por linea: "codigo/x.ns, linea 12: ..." */
    struct tx idx;                        /* lo que hay declarado, para el editor: "f codigo/x.ns 12 def mueve(b: Bala)" */
    struct tx var;                        /* SOMA_1419: las variables y las estructuras, para el depurador: "v vidas u8[2]", "s Actor 38", "c x 8 fix" */
    uint32_t funciones, globales, lineas; /* funciones y variables que van al cartucho, y lineas leidas */
};
/* compila principal y lo que importe. depura: con comprobaciones en marcha. 0 bien; DECO_E_ENSAMBLA (r->err), DECO_E_MEMORIA. Luego, ns_libera */
int  ns_compila(const struct deco_es *es, const char *principal, int depura, const struct nens_def *def, int ndef, struct ns_res *r);
void ns_libera(struct ns_res *r);
#endif
