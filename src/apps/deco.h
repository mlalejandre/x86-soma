/* SOMA_731_DECONSTRUCTOR: el Deconstructor de Consolas. De la ROM de un juego saca una carpeta con todo lo que lo forma, y de esa
 * carpeta vuelve a montar la ROM:
 *
 *   juego.txt      los datos del juego (cabecera, tamano, CRC32, SHA-256, su ficha de la Juegoteca, que se hizo)
 *   mapa.txt       el mapa de la ROM: cada trozo, que es (codigo, datos, graficos, paleta, onda) y en que archivo esta. Es lo que
 *                  lee el Deconstructor para volver a montarla
 *   LEEME.txt      que hay en cada carpeta y como se edita
 *   codigo/        el programa en ensamblador, un archivo por banco: lo que se ejecuto (y lo que se sigue de ahi) como
 *                  instrucciones con etiquetas; el resto, como datos (db). Los graficos, paletas y ondas que estan en la ROM no
 *                  van como numeros: el ensamblador los incluye de sus archivos (incpng, incpal, incwave)
 *   tiles/         los graficos que estan en la ROM, en PNG (16 tiles por fila). Editables: se vuelven a meter
 *   sprites/       los sprites que se vieron al jugar, montados, en PNG
 *   fondos/        los fondos que se vieron al jugar (el mapa de tiles entero), en PNG
 *   paletas/       las paletas (texto editable y un PNG con las muestras)
 *   musica/        lo que sono al jugar: VGM (las ordenes al chip de sonido) y WAV
 *   sonidos/       las ondas del canal de muestras (texto editable y WAV)
 *   vistas.txt     de que tile de la ROM sale cada trozo de 8x8 de los sprites y los fondos: si se edita un sprite o un fondo,
 *                  sus cambios van a esos tiles
 *
 * Reversible: sin tocar nada, la carpeta vuelve a dar la ROM identica byte a byte (el Deconstructor lo comprueba antes de dar la
 * carpeta por buena). Con cambios en el codigo, en los PNG, en las paletas o en las ondas, la ROM sale con esos cambios.
 *
 * Para saber que es codigo y que graficos, el juego se juega solo unos segundos (con pulsaciones de mando a ratos): se apunta
 * que bytes de la ROM se ejecutan, que tiles, sprites, fondos y paletas aparecen en la memoria de video y que se manda al chip
 * de sonido. Los tiles que aparecen se buscan en la ROM; los que no estan (comprimidos o hechos por el programa) se guardan
 * aparte para verlos, pero no son editables (siguen en el codigo, como datos).
 *
 * Puro: la memoria la da quien lo usa (deco_alloc), los archivos tambien (struct deco_es). En x86_64 corre en el proceso
 * aislado decosvc (ring 3); en AArch64, en un hilo del nucleo. Se prueba en el anfitrion: tests/test_deco_731.c. */
#ifndef SOMA_DECO_H
#define SOMA_DECO_H
#include <stdint.h>

#define DECO_FORMATO 1
enum { DECO_GB = 1, DECO_GBC = 2, DECO_MD = 3, DECO_NES = 4, DECO_SMS = 5, DECO_GG = 6, DECO_SNES = 7, DECO_PCE = 8, DECO_GBA = 9, DECO_A26 = 10, DECO_SG = 11, DECO_MSX = 12, DECO_CV = 13, DECO_A78 = 14, DECO_NG = 15, DECO_WS = 16, DECO_LYNX = 17, DECO_32X = 18, DECO_C64 = 19, DECO_CPC = 20, DECO_NGP = 21 };   /* SOMA_777_DECO_NES: la NES; SOMA_778: Master System y Game Gear; SOMA_779: Super Nintendo; SOMA_780: PC Engine; SOMA_781: Game Boy Advance; SOMA_782: Atari 2600 */
/* las fases, para la barra de progreso */
enum { DECO_F_LEE = 1, DECO_F_JUEGA, DECO_F_GRAFICOS, DECO_F_CODIGO, DECO_F_SONIDO, DECO_F_COMPRUEBA, DECO_F_GUARDA, DECO_F_MONTA, DECO_F_N };
/* errores */
#define DECO_E_ROM      (-1)    /* no es una ROM de esa consola */
#define DECO_E_MEMORIA  (-2)
#define DECO_E_ESCRIBE  (-3)
#define DECO_E_LEE      (-4)    /* falta un archivo de la carpeta */
#define DECO_E_FORMATO  (-5)    /* la carpeta no es del Deconstructor, o un archivo esta mal */
#define DECO_E_ENSAMBLA (-6)    /* el ensamblador encontro un error (err dice donde) */
#define DECO_E_VUELTA   (-7)    /* la carpeta no vuelve a dar la ROM (no deberia pasar) */
#define DECO_E_CANCELA  (-8)
#define DECO_E_BIOS     (-9)    /* SOMA_784: falta la BIOS que necesita la consola */

/* la memoria y los archivos los da quien lo usa */
void *deco_alloc(uint32_t n);
void  deco_free(void *p);
struct deco_es {
    void *ctx;
    /* escribe un archivo de la carpeta del juego (ruta relativa: "codigo/banco_00.asm"; las carpetas se crean solas). 0 bien */
    int  (*escribe)(void *ctx, const char *ruta, const uint8_t *d, uint32_t n);
    /* lee un archivo de la carpeta: sus bytes en *d (de deco_alloc; los libera quien llama). Bytes, o <0 si no esta */
    int  (*lee)(void *ctx, const char *ruta, uint8_t **d);
    void (*fase)(void *ctx, int fase, int pct);                       /* puede ser 0 */
    int  (*cancela)(void *ctx);                                       /* puede ser 0; 1 = que lo deje */
    /* SOMA_1408_NEOGEO_PROYECTO: un trozo de un archivo, directo a d (hasta n bytes desde off); en *total, lo que mide entero. Bytes, o <0 si no esta.
     * Puede ser 0. Los archivos de 128 MiB no caben dos veces en la memoria del proceso */
    int  (*trozo)(void *ctx, const char *ruta, uint32_t off, uint8_t *d, uint32_t n, uint32_t *total);
};

struct deco_res {
    uint32_t codigo_archivos, instrucciones, datos;                   /* archivos de codigo, instrucciones, bytes como datos */
    uint32_t graficos, tiles_rom, tiles_vistos, tiles_fuera;          /* regiones de graficos en la ROM y sus tiles; tiles vistos y
                                                                         los que no estan en la ROM */
    uint32_t sprites, fondos, paletas, musicas, ondas;
    uint32_t archivos; uint32_t bytes;                                /* lo que se escribio */
    uint32_t ejecutado;                                               /* bytes de la ROM que se ejecutaron al jugar */
    int identica;                                                     /* deshace: la carpeta vuelve a dar la ROM. rehace: 1 si la ROM
                                                                         es la original (el SHA-256 de juego.txt) */
    uint32_t cambios;                                                 /* rehace: trozos de 8x8 de sprites y fondos que cambiaron */
    uint32_t rom_tam;
    uint32_t prev_w, prev_h; uint32_t *previa;                        /* una vista previa (ARGB, de deco_alloc; 0 si no hay) */
    char rom_nombre[64];                                              /* rehace: el archivo que se escribio ("reconstruida.gb") */
    uint8_t *rom_hecha;                                               /* rehace: la ROM montada (de deco_alloc; deco_res_libera) */
    uint32_t ips_tam;                                                 /* SOMA_901_DECO_IPS: rehace con cambios: bytes de mod.ips (0 sin) */
};
void deco_res_libera(struct deco_res *r);
/* SOMA_901_DECO_IPS: el parche IPS de a a b (bytes, o -1), y aplicarlo (el tamano de b, o -1) */
int deco_ips_hace(const uint8_t *a, uint32_t na, const uint8_t *b, uint32_t nb, uint8_t *o, uint32_t cap);
int deco_ips_aplica(const uint8_t *a, uint32_t na, const uint8_t *p, uint32_t np, uint8_t *b, uint32_t cap);

/* SOMA_784_DECO_MSX: de donde saca el Deconstructor una BIOS libre ("cbios_main_msx1.rom"...): cada sitio pone la suya (decosvc,
 * las incrustadas en SOMA; las pruebas, de third_party). 0: no hay */
extern const uint8_t *(*deco_pide_bios)(const char *nombre, uint32_t *n);
/* la ROM -> la carpeta. nombre: el del juego (para juego.txt); ficha: texto de la Juegoteca o 0. 0 bien, o DECO_E_* (err) */
int deco_deshace(int sis, const uint8_t *rom, uint32_t n, const char *nombre, const char *ficha, const struct deco_es *es,
                 struct deco_res *r, char *err, uint32_t cap);
/* la carpeta -> la ROM ("reconstruida.<ext>" en la misma carpeta). 0 bien, o DECO_E_* (err: el archivo y la linea) */
int deco_rehace(const struct deco_es *es, struct deco_res *r, char *err, uint32_t cap);
/* la extension de la ROM de una consola ("gb", "gbc", "md", "nes", "sms", "gg", "sfc", "pce", "gba", "a26", "sg", "rom", "col", "a78", "neo", "ws", "lnx", "32x", "prg", "sna", "ngp") */
const char *deco_ext(int sis);
/* de juego.txt o mapa.txt de una carpeta ya hecha, el resumen ("12 archivos de codigo, 340 tiles..."); 0 si no lo es */
int deco_resumen_de(const char *mapa, uint32_t n, struct deco_res *r);

/* ---------------------------------------------------------------- piezas (pruebas) */
/* el procesador de la Game Boy (deco_lr.c) */
typedef const char *(*deco_etiq_fn)(void *ctx, uint16_t destino, int es_salto);   /* la etiqueta de una direccion, o 0 */
typedef int (*deco_sim_fn)(void *ctx, const char *nombre, int32_t *valor);       /* el valor de una etiqueta; 0 si existe */
enum { DECO_FL_SIGUE = 0, DECO_FL_SALTO, DECO_FL_SI, DECO_FL_LLAMA, DECO_FL_FIN };
int lr_largo(const uint8_t *p, uint32_t n);                        /* 0 si no es una instruccion */
int lr_dis(const uint8_t *p, uint32_t n, uint16_t pc, char *o, uint32_t cap, deco_etiq_fn et, void *ctx);
int lr_flujo(const uint8_t *p, uint32_t n, uint16_t pc, uint16_t *destino);
int lr_ensambla(const char *linea, uint16_t pc, deco_sim_fn sim, void *ctx, uint8_t *o, const char **err);
int deco_expr(const char **ps, deco_sim_fn sim, void *ctx, int32_t *v, int *sin_resolver);
/* PNG (deco_png.c): RGB o RGBA de 8 bits, gris, paleta de 1-8 bits; sin entrelazado. Los pixeles (ARGB) de deco_alloc */
uint32_t *deco_png_lee(const uint8_t *d, uint32_t n, uint32_t *w, uint32_t *h, const char **err);
uint8_t  *deco_png_hace(const uint32_t *argb, uint32_t w, uint32_t h, uint32_t *n);   /* de deco_alloc */
/* sumas */
uint32_t deco_crc32(const uint8_t *d, uint32_t n);
void     deco_sha256(const uint8_t *d, uint32_t n, uint8_t o[32]);
#endif
