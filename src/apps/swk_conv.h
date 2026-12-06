#ifndef SOMA_SWK_CONV_H
#define SOMA_SWK_CONV_H
/* SOMA_528_WIKI_SWK: conversion ZIM -> "SOMA Wiki" (ver swk.h). La misma logica en el ordenador (tools/zim_a_soma.c) y en SOMA
 * (wiki.c, en segundo plano): lee la ZIM una vez, cluster a cluster, y escribe la carpeta. Todo lo de fuera va por funciones:
 * leer la ZIM, crear y escribir los archivos de salida, descomprimir un cluster zstd (en SOMA, en el servicio aislado) y avisar
 * del progreso (y ceder la CPU; si devuelve distinto de 0, se cancela). La memoria sale de kmalloc/kfree. */
#include <stdint.h>
#include "zim.h"

struct swk_conv_io {
    void *ctx;
    zim_lee_fn lee_zim; uint64_t tam_zim;
    int (*abre)(void *ctx, int fich);                                     /* crea el archivo (vacio); 0 = bien */
    int (*escribe)(void *ctx, int fich, const void *p, uint32_t n);       /* anade al final; 0 = bien */
    int (*cierra)(void *ctx, int fich);
    /* descomprime un cluster zstd; deja en *out un bloque de kmalloc con los bytes; devuelve cuantos o <0 */
    int64_t (*zstd)(void *ctx, const uint8_t *in, uint32_t n, uint8_t **out);
    int (*progreso)(void *ctx, int fase, uint64_t hecho, uint64_t total); /* fases: 1 fichas, 2 datos, 3 indices */
    const char *fuente;                                                   /* nombre de la ZIM (para la cabecera) */
    int sin_imagenes, nivel;                                              /* nivel de DEFLATE (0 = 6) */
};
struct swk_conv_res { uint32_t entradas, titulos, bloques, ficheros, sin_datos, xz; uint64_t bytes_in, bytes_out; };
enum { SWKC_OK = 0, SWKC_E_ZIM = -1, SWKC_E_MEM = -2, SWKC_E_ESCRIBIR = -3, SWKC_E_CANCELADO = -4, SWKC_E_GRANDE = -5 };
int swk_convierte(const struct swk_conv_io *io, struct swk_conv_res *res);
const char *swk_conv_error(int e);
#endif
