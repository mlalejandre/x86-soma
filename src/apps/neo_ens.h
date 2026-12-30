/* SOMA_1407_NEOGEO_ENSAMBLADOR: el ensamblador para crear juegos de Neo Geo. Lee los fuentes de una carpeta de proyecto y deja montado un .neo
 * (la cabecera de 4 KB la rellena quien llama). El que hay en deco.c vuelve a montar lo que saca el Deconstructor, con su sintaxis exacta;
 * este es para escribir a mano: expresiones, constantes, macros, repeticiones, condiciones, inclusiones, etiquetas locales, el tamano de los
 * saltos y de las direcciones elegido solo, y una seccion para cada ROM del cartucho y para cada banco. Las instrucciones las codifican los
 * de siempre (m68_ensambla y z80_ensambla). Se explica entero en docs/NEOGEO_ENSAMBLADOR.md.
 *
 * Puro: la memoria la da deco_alloc y los archivos, struct deco_es. En x86_64 corre en decosvc (ring 3). Prueba: tests/test_ng_1407.c */
#ifndef SOMA_NEO_ENS_H
#define SOMA_NEO_ENS_H
#include "deco_int.h"

#define NENS_BANCOS 8
#define NENS_ERR_MAX 20                   /* errores que se cuentan de una vez */
struct nens_def { const char *nombre; int32_t v; };
struct nens_res {
    uint8_t *neo; uint32_t tam;           /* de deco_alloc: 4 KB a cero y detras P, S, M, V1, V2 y C */
    uint32_t p, s, m, v1, v2, c;          /* lo que mide cada ROM, ya redondeada a chips */
    uint32_t u_p, u_banco[NENS_BANCOS], u_s, u_m, u_v1, u_v2, u_c, u_ram, u_ramz;   /* bytes usados de verdad */
    int bancos;                           /* cuantos bancos de P lleva */
    uint32_t instrucciones, simbolos, lineas; int pasadas;
    struct tx sim;                        /* los simbolos, uno por linea: "00000200 p  USER" */
    struct tx lin;                        /* de que linea sale cada instruccion: "p 000200 codigo/principal.asm:12" */
    struct tx lis;                        /* SOMA_1426_NEOGEO_PASOS: cada instruccion del 68000 como se escribio: "000200 move.w d0,(a1)+" */
    struct tx err; int nerr;              /* los errores, uno por linea (el primero, el que mas importa) */
};
/* 0 bien; DECO_E_ENSAMBLA (r->err dice que), DECO_E_MEMORIA o DECO_E_CANCELA. Siempre hay que llamar luego a nens_libera */
int  nens_monta(const struct deco_es *es, const char *principal, const struct nens_def *def, int ndef, struct nens_res *r);
void nens_libera(struct nens_res *r);
/* piezas (pruebas y quien dibuje paletas): un color de 8 bits por componente al de la Neo Geo */
uint16_t nens_color(uint32_t rgb);
#endif
