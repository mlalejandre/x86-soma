/* SOMA_378_MASTER_SYSTEM: lo que la aplicacion Consolas (md_app.c) necesita de cada sistema que emula: reconocer la ROM, cargarla,
 * hacer un cuadro, dar la imagen y el sonido, los mandos, las partidas guardadas y la memoria del cartucho. Cada consola es un
 * struct emu_sis con sus funciones; la aplicacion no sabe nada mas de ellas. */
#ifndef SOMA_EMU_SIS_H
#define SOMA_EMU_SIS_H
#include <stdint.h>

/* botones comunes (los de la Mega Drive tienen el mismo valor que en md_core.h) */
enum { EB_ARRIBA = 1, EB_ABAJO = 2, EB_IZQ = 4, EB_DCHA = 8, EB_B = 16, EB_C = 32, EB_A = 64, EB_START = 128,
       EB_Z = 256, EB_Y = 512, EB_X = 1024, EB_MODO = 2048, EB_L = 4096, EB_R = 8192, EB_MONEDA = 16384, EB_SELECT = 32768 };

struct emu_sis {
    const char *nombre;                /* "Master System" */
    const char *carpeta;               /* donde van sus partidas: "/md", "/sms"... */
    uint32_t tam;                      /* bytes de su estado (lo reserva la aplicacion) */
    uint32_t rom_max;
    int seis;                          /* tiene el mando de 6 botones */
    int region;                        /* se puede elegir la region */
    /* 2 = seguro que es suya (cabecera), 1 = por la extension, 0 = no */
    int  (*reconoce)(const char *ruta, const uint8_t *cab, uint32_t n, uint32_t tam);
    int  (*carga)(void *e, uint8_t *rom, uint32_t tam, int region, const char *ruta);   /* 0 bien */
    void (*reinicia)(void *e);
    void (*cuadro)(void *e, int dibuja);
    const uint32_t *(*imagen)(void *e, int *w, int *h, int *stride);
    int  (*ancho_tv)(void *e, int w);  /* ancho en pantalla a escala 1 (la Mega Drive estira los 256 a 320) */
    int  aspecto_w, aspecto_h;         /* proporcion de la imagen en "Ajustar" (0 = la de los pixeles) */
    void (*mandos)(void *e, uint32_t b0, uint32_t b1, int seis);
    void (*salida)(void *e, int frec);
    int  (*saca)(void *e, int16_t *out, int max);
    int  (*pal)(void *e);
    const char *(*titulo)(void *e);
    const char *(*region_txt)(void *e);
    uint32_t (*estado_tam)(void);
    uint32_t (*estado_guarda)(void *e, uint8_t *b, uint32_t cap);
    int  (*estado_carga)(void *e, const uint8_t *b, uint32_t n);
    uint8_t *(*sram)(void *e, uint32_t *tam, int *sucia);   /* la memoria de partidas del cartucho (0 si no tiene) */
    void (*sram_limpia)(void *e);
    const char *const (*controles)[2]; /* { "Accion", "Tecla" }... terminado en { 0, 0 } */
    /* SOMA_380_SNES: (opcional) por que no se puede jugar esa ROM, para el aviso; 0 si no hay nada que decir */
    const char *(*no_juega)(const uint8_t *rom, uint32_t tam);
    /* SOMA_691_ATARI_MANDOS: (opcionales) lo que no cabe en los botones, antes de cada cuadro (el Atari 2600: los paddles), y el
     * estado de los interruptores de la consola despues (EI_*) para que la ventana los ensene */
    void (*extra)(void *e, uint32_t x);
    uint32_t (*interruptores)(void *e);
    /* SOMA_692_NEOGEO: (opcionales) consolas con BIOS aparte y ROM grande. trozos: la ROM llega a trozos al proceso (no cabe en
     * su entrada); piezas[k]: los nombres de archivo de la pieza k de la BIOS ("a.bin|b.rom"), terminado en 0; carga_piezas: como
     * carga, con las piezas (las que no se encontraron, a 0) */
    int trozos;
    const char *const *piezas;
    int (*carga_piezas)(void *e, uint8_t *rom, uint32_t tam, const uint8_t *const *pz, const uint32_t *ptam, int region, const char *ruta);
    /* SOMA_703_SG1000: (opcional) que es cada funcion del mando en esta consola (MF_N textos, como mandos.h; 0 = no se usa), para la
     * pantalla de Mandos */
    const char *const *mando_txt;
    /* SOMA_705_MSX: (opcional) las teclas del PC que hay pulsadas (256 bits; los codigos de teclado_pulsada), antes de cada cuadro, para
     * las consolas con teclado (el MSX) */
    void (*teclado)(void *e, const uint8_t *pulsadas);
};
/* SOMA_694_NEOGEO_ZIP: memoria para lo que se monta al cargar (un .zip de MAME descomprimido). La pone quien enlaza emu_sis.c (el
 * proceso de las consolas, el nucleo de AArch64, las pruebas); sin ella, no se leen .zip */
extern void *(*emu_reserva)(uint32_t n);
extern int64_t emu_hora_s;   /* SOMA_724_BARRAS_NEOGEO: la hora local (segundos desde 1970) para los relojes de las consolas; 0 = no se sabe */
extern void (*emu_libera)(void *p);
#define EMU_VARIANTE 0x100   /* SOMA_692: en la region de carga_piezas: la pieza 0 que se encontro lleva * en su nombre (Neo Geo: MVS);
                              * entonces la region va en los 8 bits de abajo (0xFF = automatica) */
#define EMU_NG_AES 0x200     /* SOMA_724_BARRAS_NEOGEO: en la region de la Neo Geo: el usuario quiere AES (consola) */
#define EMU_NG_MVS 0x400     /* o MVS (recreativa); sin ninguna, el modo es el de la BIOS que se encontro */
#define EMU_NG_SOMA 0x800    /* SOMA_1402_NEOGEO_BIOS: la BIOS de SOMA aunque haya otra (sin ninguna, se usa siempre) */
#define EMU_NG_CART2 0x1000  /* SOMA_1406_NEOGEO_CHIPS: el otro cartucho de Garou o Metal Slug 3 (ng_cartucho) */
enum { EI_DIF1 = 1, EI_DIF2 = 2, EI_BN = 4, EI_PADDLES = 8, EI_HAY = 16 };     /* EI_HAY: la consola tiene interruptores */
#define EX_PADDLES 0x100u                                    /* extra del 2600: paddles en el puerto 1; bits 0-7, su posicion */
#define EX_TECLA   0x200u                                    /* SOMA_704: bits 16-19, la tecla del teclado numerico (0-9, 10 *, 11 #, 15 nada) */
extern const struct emu_sis EMU_MD, EMU_SMS, EMU_GG, EMU_NES, EMU_SNES, EMU_A26, EMU_NG, EMU_SG, EMU_CV, EMU_MSX, EMU_PCE, EMU_GB, EMU_GBC, EMU_A78, EMU_WS, EMU_WSC, EMU_GBA, EMU_32X, EMU_LYNX, EMU_NGP, EMU_NGPC, EMU_NGCD, EMU_MCD, EMU_CPC, EMU_C64;   /* SOMA_703_SG1000 ... SOMA_716_MEGACD, SOMA_736_AMSTRAD_CPC */
/* SOMA_379_NES, SOMA_380_SNES, SOMA_690_ATARI2600, SOMA_692_NEOGEO */
extern const struct emu_sis *const EMU_SISTEMAS[];          /* terminado en 0 */
const struct emu_sis *emu_detecta(const char *ruta, const uint8_t *cab, uint32_t n, uint32_t tam);
/* SOMA_738_ZIP: una ROM dentro de un .zip. emu_por_ext: la consola por la extension ("juego.sfc"); emu_zip_rom: mirando solo el
 * directorio central (cola = los ultimos cn bytes de un archivo de total bytes): el nombre, el tamano y la consola de la primera ROM
 * que hay dentro (y, si ent, lo que hace falta para sacarla); 0 bien. emu_zip_saca (el proceso de las consolas): la saca entera
 * (memoria de emu_reserva; comprueba el CRC); 0 si no se puede */
struct ngz_ent;
const struct emu_sis *emu_por_ext(const char *nombre);
int emu_zip_rom(const uint8_t *cola, uint32_t cn, uint64_t total, char *nombre, uint32_t cap, uint32_t *tam, const struct emu_sis **sis, struct ngz_ent *ent);
uint8_t *emu_zip_saca(const uint8_t *zip, uint32_t n, uint32_t *tam);
int  emu_es_rom(const char *nombre);                        /* por la extension: de alguna consola */
const char *emu_extensiones(void);                          /* ".md .bin .gen .smd .sms .gg .nes .sfc .smc .a26" (para los avisos) */
#endif
