#ifndef SOMA_ARC_DEFLATE_H
#define SOMA_ARC_DEFLATE_H
/* SOMA_460_COMPRESOR: compresor DEFLATE (RFC 1951) por trozos: LZ77 con cadenas de hash y emparejamiento perezoso (niveles 4-9),
 * codigos de Huffman dinamicos con longitud limitada, y en cada bloque se elige lo mas corto entre guardado, fijo y dinamico.
 * Nivel 0: solo bloques guardados. Memoria fija (sizeof(struct adef), unos 400 KiB); la salida sale por la funcion `emite`.
 * Puro: sin dependencias del nucleo (lo prueban tests/test_arc_460.c contra zlib). Solo comprime datos del usuario: no analiza
 * nada que venga de fuera, por eso corre en el nucleo. */
#include <stdint.h>

#define ADEF_WS   32768u
#define ADEF_TOK  16384u
#define ADEF_OBUF 65536u

typedef int (*adef_emite_fn)(void *ctx, const uint8_t *p, uint32_t n);   /* 0 = bien */

struct adef {
    int nivel; uint32_t cadena, buena, lazy, nice;
    uint32_t strstart, lookahead, block_start, match_start, match_length, prev_length, prev_match;
    int match_available;
    uint8_t  win[2 * ADEF_WS + 300];
    uint16_t head[1u << 15];
    uint16_t prev[ADEF_WS];
    uint16_t tl[ADEF_TOK], td[ADEF_TOK]; uint32_t ntok;
    uint64_t bits; uint32_t nbits;
    uint8_t  obuf[ADEF_OBUF]; uint32_t on;
    adef_emite_fn emite; void *ctx; int err;
    uint64_t total_in, total_out;
};

void adef_ini(struct adef *d, int nivel, adef_emite_fn emite, void *ctx);
int  adef_escribe(struct adef *d, const uint8_t *p, uint32_t n);   /* 0 = bien, <0 = fallo de `emite` */
int  adef_fin(struct adef *d);                                      /* cierra el flujo (bloque final) y vacia la salida */
#endif
