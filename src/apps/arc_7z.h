#ifndef SOMA_ARC_7Z_H
#define SOMA_ARC_7Z_H
/* SOMA_461_FORMATOS: leer archivos 7z. La cabecera (tambien la comprimida y la cifrada) se analiza aqui con todo acotado; los datos
 * se descomprimen con las etapas de arc_flujos (LZMA, LZMA2, bzip2, deflate, copia; filtros BCJ x86, ARM, ARM Thumb, PowerPC,
 * SPARC y Delta; cifrado 7zAES: AES-256 con la clave SHA-256). Archivos "solidos": una carpeta lleva muchos archivos seguidos y se
 * descomprime de una vez hasta el ultimo que se quiere. No se admiten (se dice): BCJ2, PPMd, Deflate64, ARM64 e IA64. */
#include <stdint.h>
#include "arc_flujos.h"

struct arc_7z;
/* lista. clave puede ser 0 (si la cabecera esta cifrada devuelve ARC_E_CLAVE). En cada entrada: off = indice del flujo (o ~0 si
 * no tiene datos: carpeta o archivo vacio), cifrado = su carpeta lleva 7zAES, metodo 0xFFFF = no se sabe descomprimir. */
int  arc_7z_abre(const struct arc_io *io, const char *clave, struct arc_lista *l, struct arc_7z **z, char *aviso, uint32_t cap);
void arc_7z_cierra(struct arc_7z *z);
/* saca las entradas con datos marcadas en sel (0 = todas), por orden de carpetas. Para cada una: quiere(i) da donde escribir
 * (1 = sacar, 0 = saltar, <0 = parar) y hecha(i, r) dice como fue (r: 0 bien o ARC_E_*; con CRC comprobado). */
typedef int (*arc_7z_quiere_fn)(void *ctx, uint32_t i, arc_sale_fn *sale, void **sctx);
typedef int (*arc_7z_hecha_fn)(void *ctx, uint32_t i, int r);
int  arc_7z_saca(struct arc_7z *z, const struct arc_io *io, const struct arc_lista *l, const char *clave, const uint8_t *sel,
                 arc_7z_quiere_fn quiere, arc_7z_hecha_fn hecha, void *ctx, char *aviso, uint32_t cap);
#endif
