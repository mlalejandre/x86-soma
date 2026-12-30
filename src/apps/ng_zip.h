/* SOMA_694_NEOGEO_ZIP: los juegos de Neo Geo y la BIOS como los guarda MAME, en un .zip (un archivo por chip: NNN-p1.p1,
 * NNN-s1.s1, NNN-m1.m1, NNN-v1.v1..., NNN-c1.c1...; la BIOS en neogeo.zip). Se lee el directorio central del .zip, se sacan los
 * archivos (guardados o con DEFLATE, el de arc_inflate.c) comprobando su CRC-32, y se monta en memoria lo mismo que traeria un
 * .neo: P (p1, p2...: SOMA_1405, como en la placa), S, M, V1 (v1, v2...), V2 (v21, v22...: el ADPCM-B de los juegos viejos) y C (c1 y c2 entrelazados, luego c3
 * y c4...). Corre en el proceso de ring 3 de las consolas: el .zip llega de fuera. Sin ZIP64 ni cifrado (los juegos con CMC no se
 * pueden jugar todavia). La memoria la da quien llama. */
#ifndef SOMA_NG_ZIP_H
#define SOMA_NG_ZIP_H
#include <stdint.h>

#define NGZ_MAX 64                        /* archivos de un .zip que se miran */
struct ngz_ent { char nombre[48]; uint32_t metodo, comp, tam, crc, off; };

int  ngz_es_zip(const uint8_t *d, uint32_t n);
/* el directorio central: cuantas entradas (o -1 si el .zip esta mal) */
int  ngz_lista(const uint8_t *zip, uint32_t n, struct ngz_ent *e, int max);
/* saca una entrada en out (cap >= e->tam): 0 bien (y el CRC cuadra) */
int  ngz_saca(const uint8_t *zip, uint32_t n, const struct ngz_ent *e, uint8_t *out, uint32_t cap);
/* busca por nombre (sin carpetas, sin distinguir mayusculas) */
const struct ngz_ent *ngz_busca(const struct ngz_ent *e, int ne, const char *nombre);
/* el tamano de lo montado (cabecera .neo de 4 KB incluida), o 0 si no parece un juego de Neo Geo */
uint32_t ngz_tam_neo(const struct ngz_ent *e, int ne);
/* el primer archivo del .zip (lo que hay en su cabecera local) es un chip de Neo Geo: 1 (MAME los guarda por orden alfabetico) */
int  ngz_parece_juego(const uint8_t *cab, uint32_t n);
int  ngz_chip_de(const char *nombre, int *num);   /* SOMA_884_NEOGEO_ZIP: 'p', 's', 'm', 'v', 'w', 'c' o 0 */
/* SOMA_1405_NEOGEO_ZIP: 1 si estan los chips pero falta el de la capa fija (S): un juego con los chips cifrados */
int  ngz_cifrado(const struct ngz_ent *e, int ne);
/* el auxiliar que hace falta para entrelazar los chips C (el mas grande) */
uint32_t ngz_tam_aux(const struct ngz_ent *e, int ne);
/* monta el .neo en out (cap = ngz_tam_neo) con aux (ngz_tam_aux bytes): 0 bien; nombre: el del juego para la cabecera */
int  ngz_arma_neo(const uint8_t *zip, uint32_t n, const struct ngz_ent *e, int ne, uint8_t *out, uint32_t cap, uint8_t *aux, uint32_t aux_cap, const char *nombre);
#endif
