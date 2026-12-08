/* SOMA_588_COMPRESOR_AISLADO: el Compresor analiza los archivos comprimidos en un proceso de ring 3 (src/user/arcsvc.c), uno por
 * operacion (abrir o sacar). El proceso ejecuta src/apps/arc_motor.c: reconoce el formato, lee las cabeceras (ZIP, TAR, 7z, RAR,
 * gzip, xz, bzip2, zstd), descomprime y descifra. No ve archivos ni nada mas: los bytes del archivo se los da el nucleo cuando los
 * pide, y lo que sale de cada entrada se lo devuelve al nucleo, que es quien decide si y donde se escribe (la ruta segura, la
 * carpeta de destino) con la lista que ya comprobo.
 *
 * Entrada (datos de sbx_in): struct arcs_req, la lista (ARCS_SACA: la que dio ARCS_ABRE, arcm_lista_pon) y la seleccion.
 * Region compartida en ARCS_SH_VA (lectura y escritura para los dos):
 *   pagina 0        struct arcs_ctl (peticiones del proceso y respuestas del nucleo)
 *   ARCS_BUF_OFF    los bytes que van y vienen (hasta ARCS_BUF_MAX)
 * El proceso rellena la peticion, sube pide y espera un aviso; el nucleo la atiende, pone res y hecho = pide y le avisa. Todo lo
 * que pide o devuelve el proceso se comprueba en el nucleo (desplazamientos, tamanos, indices, textos). */
#ifndef SOMA_ARC_ABI_H
#define SOMA_ARC_ABI_H
#include <stdint.h>

#define ARCS_SH_VA     0x8020000000ULL
#define ARCS_MAGIC     0x53435241u          /* "ARCS" */
#define ARCS_VERSION   1u
#define ARCS_BUF_OFF   4096u
#define ARCS_BUF_MAX   (1024u * 1024u)
#define ARCS_SH_PAGES  ((ARCS_BUF_OFF + ARCS_BUF_MAX) / 4096u)
#define ARCS_HEAP      (160u << 20)         /* ventanas de LZMA/RAR de hasta 40 MiB, PPMd, la lista */
#define ARCS_LISTA_MAX (40u << 20)          /* la lista mas grande que se pasa de vuelta */

enum { ARCS_ABRE = 1, ARCS_SACA = 2 };
enum { ARCS_E_ARRANCANDO = 0, ARCS_E_TRABAJANDO = 1, ARCS_E_ACABADO = 2 };
/* lo que pide el proceso */
enum { ARCS_P_LEE = 1,        /* off, len: los bytes del archivo al bufer; res = leidos o <0 */
       ARCS_P_QUIERE,         /* i: res = 1 sacarla, 0 saltar, <0 parar */
       ARCS_P_SALE,           /* len bytes del bufer para la entrada abierta; res = 0 o <0 */
       ARCS_P_HECHA,          /* i, r: la entrada abierta acabo; res = r o el error al escribir */
       ARCS_P_FALLA,          /* i, r */
       ARCS_P_TOTAL,          /* off = total */
       ARCS_P_EXPLICA,        /* texto */
       ARCS_P_LISTA };        /* off, len: un trozo de la lista (r = su tamano entero) */

struct arcs_req {
    uint32_t op;                    /* ARCS_ABRE o ARCS_SACA */
    int32_t  formato;               /* ARCS_SACA: el que dio ARCS_ABRE */
    uint64_t tam;                   /* el tamano del archivo */
    uint32_t lista_len, sel_len;    /* lo que va detras */
    uint32_t con_clave;
    char nombre[256];               /* el nombre del archivo (sin carpeta): la extension y los mensajes */
    char clave[256];
};

struct arcs_ctl {
    uint32_t magic, version;
    volatile uint32_t estado;
    volatile uint32_t pide, hecho;
    volatile uint32_t que, i, len;
    volatile int32_t  r, res;
    volatile uint64_t off;
    volatile uint64_t leidos;       /* bytes leidos del archivo (el progreso; solo sube) */
    volatile uint32_t cancelar;     /* el nucleo: que lo deje */
    volatile int32_t  resultado, formato;
    char err[320];                  /* el porque, al acabar */
    char texto[100];                /* ARCS_P_EXPLICA */
};
#endif
