#ifndef SOMA_ARC_MOTOR_H
#define SOMA_ARC_MOTOR_H
/* SOMA_588_COMPRESOR_AISLADO: todo lo que ANALIZA un archivo comprimido que llega de fuera (reconocer el formato, leer las cabeceras
 * de ZIP, TAR, 7z, RAR y gzip, descomprimir y descifrar) para listar y para sacar. Puro, con la E/S por funciones:
 *   - en x86_64 corre en el proceso aislado arcsvc (ring 3, uno por operacion), que pide al nucleo los bytes del archivo y le
 *     devuelve lo que sale (src/core/arc_abi.h);
 *   - en aarch64 y en las pruebas del anfitrion, arc.c lo llama directamente.
 * Lo que decide DONDE se escribe (la ruta segura, la carpeta de destino, si ya existe) no esta aqui: lo hace el nucleo en las
 * funciones de struct arcm_sal, con la lista que el mismo comprobo. */
#include <stdint.h>
#include "arc_core.h"
#include "arc_ops.h"

#define ARCM_TODO 0xFFFFFFFFu        /* falla(): el problema es del archivo entero, no de una entrada */
struct arcm_sal {
    void *ctx;
    int  (*quiere)(void *ctx, uint32_t i);                      /* entrada i de la lista: 1 = sacarla (salida abierta), 0 = saltar, <0 = parar (ya anotado) */
    int  (*sale)(void *ctx, const uint8_t *p, uint32_t n);      /* bytes de la entrada abierta; 0 bien */
    int  (*hecha)(void *ctx, uint32_t i, int r);                /* la entrada abierta acabo (r = 0 o ARC_E_*); devuelve r o el error al escribir */
    void (*falla)(void *ctx, uint32_t i, int r);                /* la entrada i fallo sin llegar a abrirse (cuenta como mal); ARCM_TODO: el archivo */
    void (*total)(void *ctx, uint64_t t);                       /* el progreso vuelve a empezar, con este total */
    int  (*cancelado)(void *ctx);
    void (*explica)(void *ctx, const char *aviso);              /* un porque mas claro, si algo fue mal */
};

/* reconoce el formato y lista. nombre: el del archivo (sin carpeta), para la extension y para los mensajes. *fm: ARC_* */
int arcm_abre(const struct arc_io *io, const char *nombre, const char *clave, int *fm, struct arc_lista *l,
              const struct arcm_sal *s, char *err, uint32_t cap);
/* saca las entradas marcadas en sel (0 = todas) de la lista l (la que dio arcm_abre) */
int arcm_saca(const struct arc_io *io, int fm, const char *nombre, const struct arc_lista *l, const uint8_t *sel, const char *clave,
              const struct arcm_sal *s, char *err, uint32_t cap);

/* la lista, en bytes (para pasarla de un proceso a otro): cabecera, entradas y nombres. arcm_lista_de comprueba todo. */
uint32_t arcm_lista_tam(const struct arc_lista *l);
uint32_t arcm_lista_pon(const struct arc_lista *l, uint8_t *b, uint32_t cap);   /* bytes escritos o 0 */
int      arcm_lista_de(struct arc_lista *l, const uint8_t *b, uint32_t n);      /* 0 bien (l queda creada siempre) */
#endif
