#ifndef SOMA_ARC_RAR_H
#define SOMA_ARC_RAR_H
/* SOMA_462_RAR: leer (y extraer, nunca crear: crear RAR requiere la licencia de WinRAR) archivos RAR 5.x y RAR 2.9/3.x/4.x. Las
 * cabeceras se leen aqui con todo acotado (tambien las cifradas: AES-256 en RAR 5, AES-128 en RAR 3, comprobando la contrasena
 * con su valor de control si lo hay); los datos se descomprimen con arc_et_rar (aislado en x86_64) y aqui se comprueban las sumas
 * (CRC-32 o BLAKE2sp, tambien en su forma HMAC de los archivos cifrados). Archivos "solidos": se descomprime de seguido desde el
 * primero del bloque hasta el ultimo que se quiere. No se admiten (se dice): varios volumenes, RAR 1.5/2.0 y su cifrado. */
#include <stdint.h>
#include "arc_flujos.h"

struct arc_rar;
/* lista. clave puede ser 0 (si las cabeceras estan cifradas devuelve ARC_E_CLAVE). En cada entrada: off = indice interno (o ~0 si no
 * tiene datos: carpeta, enlace o archivo vacio), cifrado = ARC_C_AES, metodo 0xFFFF = no se sabe sacar. */
int  arc_rar_abre(const struct arc_io *io, const char *clave, struct arc_lista *l, struct arc_rar **r, char *aviso, uint32_t cap);
void arc_rar_cierra(struct arc_rar *r);
/* como arc_7z_saca: quiere(i) da donde escribir (1 sacar, 0 saltar, <0 parar) y hecha(i, r) dice como fue (sumas comprobadas) */
typedef int (*arc_rar_quiere_fn)(void *ctx, uint32_t i, arc_sale_fn *sale, void **sctx);
typedef int (*arc_rar_hecha_fn)(void *ctx, uint32_t i, int r);
int  arc_rar_saca(struct arc_rar *r, const struct arc_io *io, const struct arc_lista *l, const char *clave, const uint8_t *sel,
                  arc_rar_quiere_fn quiere, arc_rar_hecha_fn hecha, void *ctx, char *aviso, uint32_t cap);
#endif
