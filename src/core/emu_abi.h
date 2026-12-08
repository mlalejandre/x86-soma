/* SOMA_577_EMULADORES_FUERA: las consolas (Mega Drive, Master System, Game Gear, NES y Super Nintendo) emulan en un proceso de
 * ring 3 (src/user/emusvc.c), uno por partida; la aplicacion Consolas (src/apps/md_app.c) le habla por una region compartida.
 * Una ROM hostil que encuentre un fallo en un emulador solo rompe ese proceso: no ve el nucleo, ni archivos, ni la red, ni la
 * pantalla (sus capacidades: dormir, esperar un aviso, la hora y los hilos de calculo en los nucleos secundarios).
 *
 * Entrada del proceso (datos de sbx_in): struct emu_req y detras la ROM (n bytes).
 * Region compartida en EMU_SH_VA (lectura y escritura para los dos):
 *   pagina 0           struct emu_ctl (ordenes y resultados)
 *   EMU_IMG_OFF        el ultimo cuadro, w x h pixeles XRGB seguidos (sin huecos entre filas)
 *   EMU_AUD_OFF        el sonido del ultimo cuadro (n pares de muestras de 16 bits)
 *   EMU_BUF_OFF        estados guardados y memoria del cartucho (SRAM), en los dos sentidos
 * El nucleo escribe la orden y sus argumentos, sube seq y avisa al proceso; el proceso responde con hecho = seq. Todo lo que
 * devuelve el proceso se comprueba (tamanos, textos) antes de usarlo. */
#ifndef SOMA_EMU_ABI_H
#define SOMA_EMU_ABI_H
#include <stdint.h>

#define EMU_SH_VA     0x8020000000ULL
#define EMU_MAGIC     0x534F554Du          /* "MUOS" */
#define EMU_VERSION   1u
#define EMU_IMG_W     512u
#define EMU_IMG_H     480u
#define EMU_IMG_OFF   4096u
#define EMU_IMG_MAX   (EMU_IMG_W * EMU_IMG_H * 4u)
#define EMU_AUD_OFF   (EMU_IMG_OFF + EMU_IMG_MAX)
#define EMU_AUD_PARES 2048u
#define EMU_AUD_MAX   (EMU_AUD_PARES * 4u)
#define EMU_BUF_OFF   (EMU_AUD_OFF + EMU_AUD_MAX)
#define EMU_BUF_MAX   (512u * 1024u)
#define EMU_SH_PAGES  ((EMU_BUF_OFF + EMU_BUF_MAX) / 4096u)
#define EMU_HEAP      (24u << 20)          /* el estado (hasta 1,4 MiB), la ROM (hasta 8 MiB) y la pila del hilo de calculo */

enum { EMU_C_NADA = 0, EMU_C_CUADRO, EMU_C_REINICIA, EMU_C_SALIDA, EMU_C_GUARDA, EMU_C_CARGA_EST, EMU_C_SRAM_LEE, EMU_C_SRAM_PON,
       EMU_C_SRAM_LIMPIA, EMU_C_FIN };
enum { EMU_E_ARRANCANDO = 0, EMU_E_LISTO = 1, EMU_E_ERROR = -1 };
#define EMU_F_SIN_HILOS 1u                 /* a[4] de EMU_C_CUADRO: emular en el nucleo 0 (megadrive nucleo off) */

struct emu_ctl {
    uint32_t magic, version;
    volatile uint32_t cmd, seq, hecho;
    volatile int32_t  estado;              /* EMU_E_*: lo escribe el proceso al cargar la ROM */
    volatile uint32_t a[6];                /* argumentos de la orden */
    volatile int32_t  r[8];                /* resultados */
    uint32_t estado_tam;                   /* bytes de un estado guardado de esta consola (al cargar) */
    char titulo[64], region[48];           /* al cargar */
    char err[160];                         /* por que no se puede jugar (al cargar) */
};
/* EMU_C_CUADRO   a = {b0, b1, seis, dibuja, flags}       r = {w, h, ancho_tv, pares de sonido, pal, 1 si fue en un nucleo secundario, cual}
 * EMU_C_SALIDA   a = {frecuencia}
 * EMU_C_GUARDA   r = {bytes en BUF}
 * EMU_C_CARGA_EST a = {bytes en BUF}                     r = {0 bien}
 * EMU_C_SRAM_LEE r = {tamano (0 = no tiene), sucia}       BUF = la SRAM
 * EMU_C_SRAM_PON a = {bytes en BUF, rellenar con FF}     (copia en la SRAM; la deja limpia) */

struct emu_req {
    uint32_t sis;                          /* indice en EMU_SISTEMAS */
    uint32_t n;                            /* bytes de ROM detras */
    int32_t  region;
    uint32_t res;
    char ruta[224];
};
#endif
