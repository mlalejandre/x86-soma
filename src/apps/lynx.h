/* SOMA_712_LYNX: el Atari Lynx. El 65SC02 (w65c02.c), Mikey (los ocho temporizadores encadenados, las interrupciones, la imagen
 * de 160 x 102 con 16 colores de 4096 leida de la RAM linea a linea, con su giro de 180 grados; los cuatro canales de sonido de
 * registro de desplazamiento con su realimentacion, integrador y panorama; el puerto de E/S y el dormir de la CPU), Suzy
 * (lynx_suzy.c: el motor de sprites con sus ocho clases, los datos empaquetados, los cuatro cuadrantes, el tamano, el estirado y la
 * inclinacion, las colisiones; y la unidad de multiplicar y dividir), el cartucho (.lnx: bloques por registro de desplazamiento y
 * contador) y las pantallas giradas.
 * Sin la ROM de arranque de Atari: la propia (lynx.c) descifra el primer cargador del cartucho con la clave publica (RSA, exponente
 * 3, la del Lynx) y lo pone en 0x200, como la de verdad. Puro: sin memoria dinamica ni sistema; se prueba en el anfitrion
 * (tests/test_lynx_712.c). */
#ifndef SOMA_LYNX_H
#define SOMA_LYNX_H
#include <stdint.h>
#include "w65c02.h"

#define LYNX_ANCHO 160
#define LYNX_ALTO 102
#define LYNX_ROM_MAX ((1u << 20) + 64)
enum { LX_A = 1, LX_B = 2, LX_OP2 = 4, LX_OP1 = 8, LX_DCHA = 16, LX_IZQ = 32, LX_ABAJO = 64, LX_ARRIBA = 128, LX_PAUSA = 256 };

struct lynx_tim { uint8_t bkup, ctla, cnt, ctlb; int64_t ult; };
struct lynx_aud { uint8_t vol, fb, sal, lfsr, bkup, ctl, cnt, otro; int64_t ult; };
struct lynx {
    struct w65c02 cpu;
    uint8_t ram[65536];
    uint8_t rom[512];
    uint8_t mapctl;
    /* Mikey */
    struct lynx_tim tim[8];
    struct lynx_aud aud[4];
    uint8_t atten[4], mpan, mstereo;
    uint8_t intst;                 /* las interrupciones pendientes (bit n: temporizador n) */
    uint8_t iodir, iodat, sysctl1, serctl, serdat, dispctl, pbkup;
    uint16_t dispadr;
    uint8_t verde[16], azulrojo[16];
    int linea, lineas_dma; uint16_t dma_dir; int fila;
    int dormida; int64_t despierta;
    /* el cartucho */
    uint8_t desp, contador_alto; uint16_t contador; int estrobo, dato_dir;
    /* Suzy */
    uint16_t sreg[24];             /* 0xFC00-0xFC2F */
    uint8_t mat[0x20];             /* 0xFC50-0xFC6F */
    uint8_t sprctl0, sprctl1, sprcoll, sprinit, busen, sprgo, sprsys, llevada, aviso_mat;
    uint8_t pen[16];
    uint16_t botones;
    /* tiempo (relojes de 16 MHz) */
    int64_t t, t_evento;
    uint64_t cuadros;
    /* lo que no va en las partidas */
    const uint8_t *cart; uint32_t cart_tam, blq0, blq1; int bits0, bits1;
    int giro;                      /* 0 nada, 1 a la izquierda, 2 a la derecha (de la cabecera) */
    int frec; uint64_t frac; int16_t buf[8192]; int n;
    uint32_t pantalla[LYNX_ANCHO * LYNX_ALTO];
    uint32_t girada[LYNX_ANCHO * LYNX_ALTO];
    uint32_t rgb[16];
    uint32_t *destino;
    char titulo[33];
    /* SOMA_789_DECO_LYNX: para el Deconstructor (fuera de la partida guardada; lynx_carga los pone a cero): cada instruccion, cada
     * byte que se lee del cartucho (su sitio, sin la cabecera del .lnx) y cada sprite que pinta Suzy (donde estan sus datos) */
    void (*deco_traza)(void *ctx, uint16_t pc);
    void (*deco_cart)(void *ctx, uint32_t off);
    void (*deco_spr)(void *ctx, uint16_t datos, uint8_t ctl0, uint8_t ctl1);
    void *deco_ctx;
};
int  lynx_carga(struct lynx *l, const uint8_t *rom, uint32_t tam, const char *ruta);
void lynx_reinicia(struct lynx *l);
void lynx_cuadro(struct lynx *l);                   /* 1/60 s */
const uint32_t *lynx_imagen(struct lynx *l, int *w, int *h);
void lynx_pon_salida(struct lynx *l, int frec);
int  lynx_saca(struct lynx *l, int16_t *o, int max);
uint32_t lynx_estado_tam(void);
uint32_t lynx_estado_guarda(const struct lynx *l, uint8_t *b, uint32_t cap);
int  lynx_estado_carga(struct lynx *l, const uint8_t *b, uint32_t n);
/* piezas (pruebas) */
uint8_t lynx_lee(struct lynx *l, uint16_t a);
void lynx_esc(struct lynx *l, uint16_t a, uint8_t v);
void lynx_descifra(const uint8_t *cifrado, uint8_t *claro, int bloques);   /* 51 bytes por bloque -> 50 */
uint8_t lynx_cart(struct lynx *l, int banco);      /* lee el cartucho (y avanza el contador) */
/* lynx_suzy.c */
uint8_t suzy_lee(struct lynx *l, uint16_t a);
void suzy_esc(struct lynx *l, uint16_t a, uint8_t v);
int  suzy_pinta(struct lynx *l);                    /* todos los sprites; devuelve los relojes */
#endif
