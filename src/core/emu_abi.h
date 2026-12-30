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
#include "../apps/ng_medida.h"

#define EMU_SH_VA     0x8030000000ULL      /* SOMA_1403_NEOGEO_MONTON: 512 MiB despues del monton, que aqui llega a SBX_HEAP_TOPE */
#define EMU_MAGIC     0x534F554Du          /* "MUOS" */
#define EMU_VERSION   9u                   /* SOMA_1401_NEOGEO_INSPECTOR: EMU_F_MIDE y las medidas en EMU_MED_OFF;
                                            * SOMA_797_CRT: fil_partes, en cuantos nucleos se aplico el modo de imagen;
                                            * SOMA_759_BANCO_SNES: t_emu y t_fil, lo que tardo el cuadro;
                                            * SOMA_691_ATARI_MANDOS: a[5] y r[7] en EMU_C_CUADRO; SOMA_695_FILTROS: la imagen filtrada;
                                            * SOMA_705_MSX: las teclas del PC; SOMA_710_GBA: el bufer de 1 MiB;
                                            * SOMA_715_NEOGEO_CD: los estados grandes, a trozos */
#define EMU_IMG_W     512u
#define EMU_IMG_H     480u
#define EMU_IMG_OFF   4096u
#define EMU_IMG_MAX   (EMU_IMG_W * EMU_IMG_H * 4u)
#define EMU_AUD_OFF   (EMU_IMG_OFF + EMU_IMG_MAX)
#define EMU_AUD_PARES 2048u
#define EMU_AUD_MAX   (EMU_AUD_PARES * 4u)
#define EMU_BUF_OFF   (EMU_AUD_OFF + EMU_AUD_MAX)
#define EMU_BUF_MAX   (1024u * 1024u)             /* SOMA_710_GBA: el estado de la Advance pasa de 512 KB */
#define EMU_EST_MAX   (32u << 20)                 /* SOMA_715_NEOGEO_CD: un estado (el de la Neo Geo CD, 8 MB) va por BUF a trozos */
/* SOMA_695_FILTROS: la imagen ya filtrada, al tamano con el que se ve (hasta 1280 x 960) */
#define EMU_FIL_W     1280u
#define EMU_FIL_H     960u
#define EMU_FIL_OFF   (EMU_BUF_OFF + EMU_BUF_MAX)
#define EMU_FIL_MAX   (EMU_FIL_W * EMU_FIL_H * 4u)
#define EMU_SH_PAGES  ((EMU_FIL_OFF + EMU_FIL_MAX) / 4096u)
#define EMU_HEAP      (24u << 20)          /* el estado (hasta 1,4 MiB), la ROM (hasta 8 MiB) y la pila del hilo de calculo */
                                           /* SOMA_692: con la ROM a trozos, ademas su tamano y el de las piezas */

enum { EMU_C_NADA = 0, EMU_C_CUADRO, EMU_C_REINICIA, EMU_C_SALIDA, EMU_C_GUARDA, EMU_C_CARGA_EST, EMU_C_SRAM_LEE, EMU_C_SRAM_PON,
       EMU_C_SRAM_LIMPIA, EMU_C_FIN,
       EMU_C_PIEZA, EMU_C_ARRANCA,
       EMU_C_DEPURA };      /* SOMA_692_NEOGEO: la ROM y la BIOS a trozos */
enum { EMU_E_ARRANCANDO = 0, EMU_E_LISTO = 1, EMU_E_PIDE = 2, EMU_E_ERROR = -1 };
/* SOMA_692_NEOGEO: las ROM grandes (la Neo Geo: hasta 174 MiB, SOMA_1400) no pasan por la entrada del proceso (48 MiB como mucho) ni por la
 * memoria del nucleo: con EMU_R_TROZOS en emu_req.res, el proceso reserva n bytes, se pone en EMU_E_PIDE y recibe la ROM y las
 * piezas de la BIOS por EMU_BUF en trozos de hasta EMU_BUF_MAX; con EMU_C_ARRANCA la carga y responde como al arrancar
 * (estado EMU_E_LISTO o EMU_E_ERROR, r[7] y err).
 *   EMU_C_PIEZA   a = {pieza (0 la ROM, 1.. EMU_PIEZAS-1 las de la BIOS), desplazamiento, bytes en BUF, tamano total de la pieza}
 *                 r = {0 bien} */
#define EMU_R_TROZOS 1u
#define EMU_PIEZAS   5u
#define EMU_PIEZA_MAX (8u << 20)        /* una pieza de la BIOS, como mucho (SOMA_694: neogeo.zip entero) */
#define EMU_F_SIN_HILOS 1u                 /* a[4] de EMU_C_CUADRO: emular en el nucleo 0 (megadrive nucleo off) */
/* SOMA_695_FILTROS: a[4] tambien lleva el modo de imagen (bits 1-4, EF_* de emu_filtro.h) y el tamano con el que se va a ver
 * (ancho en los bits 5-15, alto en los 16-26); con un modo distinto de EF_NITIDA, el proceso deja la imagen filtrada en EMU_FIL_OFF
 * y su tamano en fil_w y fil_h (0 = no hay) */
#define EMU_F_MODO(f)  (((f) >> 1) & 15u)
#define EMU_F_ANCHO(f) (((f) >> 5) & 2047u)
#define EMU_F_ALTO(f)  (((f) >> 16) & 2047u)
#define EMU_F_MIDE (1u << 27)               /* SOMA_1401: medir lo que gasta el juego (solo la Neo Geo): struct ng_medida en EMU_MED_OFF */
#define EMU_MED_OFF 2048u                  /* en la pagina de struct emu_ctl, detras */
#define EMU_F_PON(modo, w, h) ((((uint32_t)(modo) & 15u) << 1) | (((uint32_t)(w) & 2047u) << 5) | (((uint32_t)(h) & 2047u) << 16))

struct emu_ctl {
    uint32_t magic, version;
    volatile uint32_t cmd, seq, hecho;
    volatile int32_t  estado;              /* EMU_E_*: lo escribe el proceso al cargar la ROM */
    volatile uint32_t a[6];                /* argumentos de la orden */
    volatile int32_t  r[8];                /* resultados */
    uint32_t estado_tam;                   /* bytes de un estado guardado de esta consola (al cargar) */
    char titulo[64], region[48];           /* al cargar */
    char err[160];                         /* por que no se puede jugar (al cargar) */
    volatile int32_t fil_w, fil_h;         /* SOMA_695_FILTROS: la imagen filtrada de este cuadro (0 = no hay) */
    volatile uint8_t teclas[32];           /* SOMA_705_MSX: en EMU_C_CUADRO, las teclas del PC pulsadas (256 bits), para emu_sis.teclado */
    volatile uint32_t t_emu, t_fil;        /* SOMA_759_BANCO_SNES: en EMU_C_CUADRO, ciclos del contador del procesador (rdtsc) que
                                            * tardo emularlo y aplicarle el modo de imagen (0 = no se aplico) */
    volatile uint32_t fil_partes;          /* SOMA_797_CRT: en EMU_C_CUADRO, en cuantos nucleos se aplico el modo de imagen (0, 1 o 2) */
    volatile uint32_t depura;              /* SOMA_1419_NEOGEO_DEPURADOR: 1, se ha pasado por un punto de parada y hay foto */
};
_Static_assert(sizeof(struct emu_ctl) <= EMU_MED_OFF && EMU_MED_OFF + sizeof(struct ng_medida) <= EMU_IMG_OFF, "las medidas caben en la pagina de ordenes");
/* EMU_C_CUADRO   a = {b0, b1, seis, dibuja, flags, extra} r = {w, h, ancho_tv, pares de sonido, pal, 1 si fue en un nucleo secundario, cual,
 *                interruptores}  (SOMA_691: extra y interruptores, los de emu_sis: paddles e interruptores del Atari 2600)
 * EMU_C_SALIDA   a = {frecuencia}
 * EMU_C_GUARDA   a = {desplazamiento}                   r = {bytes del estado entero, bytes de este trozo en BUF}
 *                (SOMA_715: con desplazamiento 0 se hace el estado; los trozos siguientes son de ese mismo)
 * EMU_C_CARGA_EST a = {bytes en BUF, desplazamiento, bytes del estado entero}   r = {0 bien}
 *                (SOMA_715: se juntan los trozos y se carga al llegar el ultimo)
 * EMU_C_SRAM_LEE r = {tamano (0 = no tiene), sucia}       BUF = la SRAM
 * EMU_C_SRAM_PON a = {bytes en BUF, rellenar con FF}     (copia en la SRAM; la deja limpia)
 * EMU_C_DEPURA   (SOMA_1419, solo la Neo Geo; ng_depura.h; SOMA_1426_NEOGEO_PASOS: a[0] 4, un paso con el modo a[1]; 5, vigilar a[2] bytes en a[1]; 6, dejar de ir paso a paso)
 *                a = {1, trozos, puntos}   BUF = donde empieza cada trozo y el final, y los puntos de parada (palabras de 32 bits)
 *                a = {2}                   r = {trozos, cuadros medidos}   BUF = ciclos y veces de cada uno (y dos mas), y vuelve a empezar
 *                a = {3}                   r = {1 si la hay}   BUF = la foto (struct ngd_foto) y la RAM; se borra */

struct emu_req {
    uint32_t sis;                          /* indice en EMU_SISTEMAS */
    uint32_t n;                            /* bytes de ROM detras */
    int32_t  region;
    uint32_t res;
    char ruta[224];
};
#endif
