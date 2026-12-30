/* SOMA_731_DECONSTRUCTOR: el Deconstructor de Consolas corre en un proceso de ring 3 (src/user/decosvc.c), uno por operacion
 * (deshacer una ROM o volver a montarla). El proceso ejecuta src/apps/deco*.c y el emulador de la consola; no ve archivos, ni la
 * red, ni la pantalla: los archivos de la carpeta del juego se los da y se los guarda el nucleo, que comprueba cada ruta (dentro de
 * la carpeta, sin "..", caracteres normales) y cada tamano.
 *
 * Entrada (datos de sbx_in): struct deco_req, detras la ROM (rom_n bytes), la ficha (ficha_n bytes, texto) y la BIOS que haga falta
 * (bios_n bytes; SOMA_785_DECO_CV: la de la ColecoVision, del jugador).
 * Region compartida en DECO_SH_VA:
 *   pagina 0        struct deco_ctl (peticiones del proceso, respuestas del nucleo, el resultado)
 *   DECO_BUF_OFF    los bytes que van y vienen (hasta DECO_BUF_MAX)
 * El proceso rellena la peticion, sube pide y espera; el nucleo la atiende, pone res y hecho = pide y le avisa. */
#ifndef SOMA_DECO_ABI_H
#define SOMA_DECO_ABI_H
#include <stdint.h>

#define DECO_SH_VA     0x8030000000ULL      /* SOMA_1408_NEOGEO_PROYECTO: tras SBX_HEAP_TOPE, como el de las consolas */
#define DECO_MAGIC     0x4F434544u          /* "DECO" */
#define DECO_VERSION   3u                    /* SOMA_785: bios_n */
#define DECO_BUF_OFF   4096u
#define DECO_BUF_MAX   (1024u * 1024u)
#define DECO_SH_PAGES  ((DECO_BUF_OFF + DECO_BUF_MAX) / 4096u)
#define DECO_HEAP      (192u << 20)         /* la ROM, el emulador, la carpeta entera en memoria (codigo, PNG, WAV) */
#define DECO_ARCH_MAX  (192u << 20)          /* un archivo de la carpeta, como mucho */

enum { DECO_OP_DESHACE = 1, DECO_OP_REHACE = 2,
       DECO_OP_NEO_NUEVO = 3, DECO_OP_NEO_MONTA = 4, DECO_OP_NEO_EXPORTA = 5, DECO_OP_NEO_PRUEBA = 6 };   /* SOMA_1408: los proyectos de Neo Geo (neo_proy.h); SOMA_1417: probarlos (neo_prue.h); estos, con
                                                                                  * SBX_HEAP_TOPE de memoria: el cartucho entero y lo que lleva */
enum { DECO_EST_ARRANCANDO = 0, DECO_EST_TRABAJANDO = 1, DECO_EST_ACABADO = 2 };
/* lo que pide el proceso */
enum { DECO_P_ESCRIBE = 1,    /* ruta, off, len (en BUF), total: un trozo de un archivo; se escribe al llegar el ultimo. res = 0 o <0 */
       DECO_P_LEE,            /* ruta, off: hasta DECO_BUF_MAX bytes del archivo en BUF. res = bytes o <0; total = su tamano */
       DECO_P_FASE,           /* off = fase, len = porcentaje */
       DECO_P_PREVIA };       /* off = ancho, len = alto: la vista previa (ARGB) en BUF */

struct deco_req {
    uint32_t op, sis;
    uint32_t rom_n, ficha_n, bios_n;
    char nombre[128];
};

struct deco_ctl {
    uint32_t magic, version;
    volatile uint32_t estado;
    volatile uint32_t pide, hecho;
    volatile uint32_t que, off, len, total;
    volatile int32_t  res;
    volatile uint32_t cancelar;             /* el nucleo: que lo deje */
    char ruta[100];
    /* al acabar */
    volatile int32_t resultado;
    uint32_t cuenta[16];                    /* los numeros de struct deco_res, en el orden de deco_resumen_de */
    int32_t identica; uint32_t cambios, archivos, bytes;
    char rom_nombre[64];
    char err[300];
};
#endif
