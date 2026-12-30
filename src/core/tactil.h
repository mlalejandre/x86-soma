/* SOMA_617_TACTIL: pantallas tactiles (y punteros absolutos como la tableta de QEMU) por USB HID.
 *
 * 1. El descriptor de informe dice donde va cada cosa: dedos (Tip Switch, Contact ID, X, Y) de una pantalla tactil multitactil
 *    (pagina Digitizer, coleccion Touch Screen, como las que pide Windows: la Melfas/LG del T480s es asi), el numero de contactos
 *    (modo hibrido: varios informes por fotograma) y el «Input Mode» que hay que poner a 2; o un puntero absoluto (botones y X/Y
 *    absolutos) para los que solo emulan un raton.
 * 2. Cada informe se convierte en un fotograma de contactos (0..65535 en X e Y).
 * 3. Los gestos se convierten en lo que entiende el escritorio (posicion absoluta, botones y rueda):
 *      toque                  -> clic izquierdo donde se toca
 *      tocar y arrastrar      -> arrastrar con el boton izquierdo (mover ventanas, seleccionar)
 *      mantener pulsado 0,6 s -> clic derecho (menus)
 *      dos dedos arriba/abajo -> rueda (desplazar)
 *      toque con dos dedos    -> clic derecho
 *      dos dedos que se separan o se juntan -> pinza (SOMA_1334): ampliar o reducir lo que hay entre ellos
 * Puro (sin estado global ni dependencias): tests/test_tactil_617.c lo prueba entero.
 *
 * SOMA_910_TACTIL_DESLIZA: con un dedo, como en un iPad. Si el escritorio dice (zona) que donde se pone el dedo hay contenido
 * que se desplaza (Archivos, el navegador, la biblioteca de Consolas...):
 *      arrastrar con un dedo      -> desplazar en vertical y en horizontal, el contenido pegado al dedo (desx/desy, en pixeles),
 *                                    y al soltar con velocidad sigue solo frenando (inercia); un toque la para sin hacer clic
 *      mantener 0,6 s y soltar    -> clic derecho
 *      mantener 0,6 s y arrastrar -> arrastrar con el boton izquierdo (seleccionar texto, llevar archivos)
 * Donde no (barra de titulo, bordes, la barra de SOMA, Paint, el juego...) todo sigue como arriba. El raton no cambia. */
#ifndef SOMA_TACTIL_H
#define SOMA_TACTIL_H
#include <stdint.h>

#define TAC_DEDOS 10

enum { TAC_NADA = 0, TAC_MULTI = 1, TAC_ABS = 2 };
struct tac_campo { uint16_t off; uint8_t sz; uint8_t ok; };
struct tactil_mapa {
    uint8_t tipo;                                  /* TAC_* */
    uint8_t id;                                    /* Report ID del informe de los dedos (o del puntero); 0 = sin ID */
    uint8_t n;                                     /* dedos por informe */
    struct { struct tac_campo tip, cid, x, y; } d[TAC_DEDOS];
    struct tac_campo cuenta;                       /* Contact Count (si lo hay) */
    struct tac_campo bt, rueda;                    /* puntero absoluto: botones (bt.sz = cuantos) y rueda */
    int32_t xmin, xmax, ymin, ymax;
    uint16_t bytes;                                /* largo del informe sin el Report ID */
    /* «Input Mode» (feature): hay que ponerlo a 2 para que mande los dedos */
    uint8_t modo_ok, modo_id; uint16_t modo_off; uint8_t modo_sz; uint16_t modo_bytes;
    /* SOMA_637_TACTIL_REAL: el raton de emulacion de la misma pantalla (si sigue en modo raton porque no acepto el Input Mode,
     * o porque su firmware manda asi algunos toques): sus informes tambien valen, como puntero absoluto */
    uint8_t alt_ok, alt_id; struct tac_campo alt_x, alt_y, alt_bt; int32_t alt_xmin, alt_xmax, alt_ymin, alt_ymax; uint16_t alt_bytes;
    uint8_t cid_cte;                               /* el Contact ID venia declarado constante (Melfas/LG): se lee igual */
};
int tactil_mapa(const uint8_t *d, uint32_t n, struct tactil_mapa *m);   /* 1 si es una pantalla tactil o un puntero absoluto */
/* el informe feature (con su Report ID delante) que pone el modo multitactil; devuelve sus bytes (0 = no hace falta) */
uint32_t tactil_informe_modo(const struct tactil_mapa *m, uint8_t *out, uint32_t cap);

struct tactil_contacto { uint16_t id; uint8_t toca; uint16_t x, y; };      /* x, y: 0..65535 */
struct tactil_marco { uint8_t n; struct tactil_contacto c[TAC_DEDOS]; uint8_t botones; int8_t rueda; uint8_t absoluto; };
struct tactil_acum { struct tactil_marco f; uint8_t esperados; };            /* modo hibrido: el fotograma en varios informes */
/* un informe (con su Report ID delante si el mapa lo tiene). 1 = fotograma completo en *f; 0 = no es de este mapa o falta algo */
int tactil_informe(const struct tactil_mapa *m, struct tactil_acum *a, const uint8_t *r, uint32_t len, struct tactil_marco *f);

/* ---- gestos -> puntero ---- */
struct tactil_ev { int32_t x, y; uint8_t botones; int8_t rueda; int16_t desx, desy;
    uint8_t pin; int32_t zoom; };          /* SOMA_1334_PINZA: pin: 1 empieza, 2 sigue, 3 acaba una pinza; (x, y): entre los dos dedos; zoom: cuanto se han separado desde que empezo, en 1/65536 (65536 = igual; el doble = el doble de lejos) */   /* pixeles de pantalla; botones: 1 izq, 2 der;
                                                                           * SOMA_910_TACTIL_DESLIZA: desx/desy = cuanto se mueve el contenido
                                                                           * (positivo: a la derecha / hacia abajo, con el dedo) */
/* SOMA_910_TACTIL_DESLIZA: 1 si en (x, y) arrastrar un dedo desplaza el contenido (lo decide el escritorio) */
typedef int (*tactil_zona_fn)(int32_t x, int32_t y);
#define TAC_COLA 32
struct tactil_gesto {
    uint32_t ancho, alto;
    int estado; uint64_t t0; int32_t x0, y0, ux, uy; int32_t cy0, cuy, acc; int movido; uint16_t idp;
    int32_t sep0, sep_u; uint8_t rodado; uint32_t pinzas;      /* SOMA_1334_PINZA: lo que separaba a los dos dedos al ponerlos y en el ultimo aviso; este gesto ya ha desplazado */
    struct tactil_ev cola[TAC_COLA]; uint32_t ini, fin;
    uint32_t toques, arrastres, derechos, ruedas;  /* para la orden tactil */
    /* SOMA_910_TACTIL_DESLIZA */
    tactil_zona_fn zona;                           /* 0 = como antes (sin desplazar con un dedo) */
    uint8_t zdes, eje, parar;                      /* este toque desplaza; eje: 0 libre, 1 solo horizontal, 2 solo vertical; el toque paro la inercia */
    int32_t vx, vy;                                /* velocidad del dedo, px/s * 16 */
    int32_t pdx, pdy;                              /* lo movido desde la ultima medida de velocidad */
    uint64_t tv, ti;                               /* ultima medida de velocidad; ultimo paso de la inercia */
    int32_t frx, fry;                              /* lo que sobra de la inercia (1/16000 de pixel) */
    uint32_t deslizes;                             /* para la orden tactil */
};
int  tactil_muescas(int32_t *resto, int32_t d, int px);              /* SOMA_910: pixeles -> muescas (lo que sobra, en *resto) */
#define TAC_INERCIA_PASO 16u                       /* ms entre pasos de la inercia */
void tactil_gesto_init(struct tactil_gesto *g, uint32_t ancho, uint32_t alto);
void tactil_gesto_marco(struct tactil_gesto *g, const struct tactil_marco *f, uint64_t ms);
void tactil_gesto_reloj(struct tactil_gesto *g, uint64_t ms);          /* pulsacion larga sin informes nuevos */
int  tactil_gesto_saca(struct tactil_gesto *g, struct tactil_ev *e);    /* 1 = un evento */
int  tactil_gesto_activo(const struct tactil_gesto *g);                 /* hay un dedo puesto (el reloj importa) */
int  tactil_gesto_pinza(const struct tactil_gesto *g);                  /* SOMA_1334_PINZA: hay una pinza a medias */
#endif
