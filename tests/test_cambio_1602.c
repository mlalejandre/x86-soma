/* SOMA_1602_CAMBIO_BUFER: prueba de anfitrion de las cuentas del cambio de bufer (src/drivers/fb_cambio.h) con una pantalla simulada.
 * Se hace lo mismo que hara fb.c: un bufer de dibujo, dos memorias de pantalla, un puntero y un destello que se pintan encima sin
 * tocar el dibujo. Miles de cuadros al azar (dibujar, mover el puntero, no hacer nada, cuadros volcados directamente a la que se ve,
 * mas rectangulos de los que caben), y tras CADA cuadro la memoria que se ve tiene que ser exactamente el dibujo con lo de encima.
 * Tambien se cuenta lo que se copia: con poco cambio, poca copia (no se rehace la pantalla entera en cada cuadro). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "fb_cambio.h"
#define PC_BOCHS_PRUEBA
#include "pc_bochs.c"

/* una tarjeta Bochs simulada. qemu = 1: VIRT_HEIGHT lo calcula ella con toda su memoria (como QEMU); 0: es un registro que se escribe */
struct tarjeta { uint16_t r[16]; int qemu, fija, escrituras; };
static uint16_t tj_lee(void *c, uint16_t reg)
{
    struct tarjeta *t = c;
    if (reg == PB_VIRT_H && t->qemu) return (uint16_t)((uint64_t)t->r[PB_MEM_64K] * 65536u / ((uint64_t)t->r[PB_XRES] * 4u));
    return reg < 16 ? t->r[reg] : 0;
}
static void tj_escribe(void *c, uint16_t reg, uint16_t v)
{
    struct tarjeta *t = c; t->escrituras++;
    if (reg == PB_VIRT_H && (t->qemu || t->fija)) return;
    if (reg < 16) t->r[reg] = v;
}
static struct tarjeta tj_nueva(int qemu, uint16_t w, uint16_t h, uint16_t mem64k)
{
    struct tarjeta t; memset(&t, 0, sizeof t);
    t.qemu = qemu; t.r[PB_ID] = 0xB0C5; t.r[PB_XRES] = w; t.r[PB_YRES] = h; t.r[PB_BPP] = 32; t.r[PB_ENABLE] = 0x41; t.r[PB_VIRT_W] = w; t.r[PB_VIRT_H] = h; t.r[PB_MEM_64K] = mem64k;
    return t;
}

static int fallos, total;
#define CK(c, ...) do { total++; if (!(c)) { fallos++; if (fallos < 12) { printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } } while (0)

enum { W = 96, H = 64, CUR = 7 };
static uint32_t dib[W * H], mem[2][W * H], espera[W * H];
static struct cb_rect sucio[80]; static int nsucio;
static long copiados;
static uint32_t semilla = 12345u;
static uint32_t azar(void) { semilla = semilla * 1664525u + 1013904223u; return semilla >> 8; }

static void ensucia(int32_t x, int32_t y, int32_t w, int32_t h)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > W) w = W - x;
    if (y + h > H) h = H - y;
    if (w <= 0 || h <= 0) return;
    if (nsucio < 80) { sucio[nsucio].x0 = x; sucio[nsucio].y0 = y; sucio[nsucio].x1 = x + w; sucio[nsucio].y1 = y + h; nsucio++; }
}
static void dano(void *ctx, int32_t x, int32_t y, int32_t w, int32_t h) { (void)ctx; ensucia(x, y, w, h); }
static void dibuja(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t c)
{
    for (int32_t j = y; j < y + h; j++) for (int32_t i = x; i < x + w; i++) if (i >= 0 && j >= 0 && i < W && j < H) dib[j * W + i] = c;
    ensucia(x, y, w, h);
}
static void copia(uint32_t *d)                                       /* lo sucio, del dibujo a esa memoria */
{
    for (int k = 0; k < nsucio; k++)
        for (int32_t j = sucio[k].y0; j < sucio[k].y1; j++) for (int32_t i = sucio[k].x0; i < sucio[k].x1; i++) { d[j * W + i] = dib[j * W + i]; copiados++; }
    nsucio = 0;
}
/* lo de encima: el puntero (un cuadrado) y un destello (una tira); se pinta en la memoria, nunca en el dibujo */
static void encima(uint32_t *d, int px, int py, int halo, int hy)
{
    for (int j = 0; j < CUR; j++) for (int i = 0; i < CUR; i++) { int x = px + i, y = py + j; if (x >= 0 && y >= 0 && x < W && y < H) d[y * W + x] = 0xFFFFFFu; }
    if (halo) for (int i = 4; i < W - 4; i++) d[hy * W + i] = 0x00FF00u;
}

int main(void)
{
    struct cb_estado e;
    int px = 10, py = 10, pdx = px, pdy = py, visto = 0, halo = 0, hy = 5, halo_d = 0, hy_d = 0;
    cb_inicia(&e);
    encima(mem[0], px, py, 0, 0);                                    /* antes de empezar ya habia un puntero pintado en la que se ve */
    for (int cuadro = 0; cuadro < 6000; cuadro++) {
        const uint32_t que = azar() % 100u;
        int directo = 0;
        if (que < 45) { int k = 1 + (int)(azar() % 4u); while (k--) dibuja((int32_t)(azar() % W) - 8, (int32_t)(azar() % H) - 8, 1 + (int32_t)(azar() % 30u), 1 + (int32_t)(azar() % 20u), azar()); }
        else if (que < 75) { px = (int)(azar() % (W + 10)) - 5; py = (int)(azar() % (H + 10)) - 5; }
        else if (que < 80) { halo = !halo; hy = 3 + (int)(azar() % (H - 6)); }
        else if (que < 86) { directo = 1; dibuja((int32_t)(azar() % W), (int32_t)(azar() % H), 12, 9, azar()); px = (int)(azar() % W); }
        else if (que < 89) { int k = 70; while (k--) dibuja((int32_t)(azar() % W), (int32_t)(azar() % H), 2, 2, azar()); }   /* mas de los que caben */
        /* (y si no, un cuadro sin cambios) */

        /* lo de siempre con una sola memoria: donde estaba lo de encima se repone */
        if (visto && (pdx != px || pdy != py)) ensucia(pdx, pdy, CUR, CUR);
        if (halo_d) ensucia(4, hy_d, W - 8, 1);
        if (directo) {
            cb_directo(&e);
            copia(mem[e.frente]); encima(mem[e.frente], px, py, halo, hy);
        } else {
            int n = nsucio > CB_PEND ? -1 : nsucio;
            int atras = cb_empieza(&e, sucio, n, W, H, dano, 0);
            CK(atras == 1 - e.frente, "la de atras es la que no se ve");
            copia(mem[atras]); encima(mem[atras], px, py, halo, hy);
            cb_sobre(&e, atras, px, py, CUR, CUR);
            if (halo) cb_sobre(&e, atras, 4, hy, W - 8, 1);
            cb_acaba(&e, atras);
            CK(e.frente == atras, "tras acabar, se ve la que era la de atras");
        }
        pdx = px; pdy = py; visto = 1; halo_d = halo; hy_d = hy;

        /* lo que se ve tiene que ser el dibujo con lo de encima, punto a punto */
        memcpy(espera, dib, sizeof espera); encima(espera, px, py, halo, hy);
        int distintos = 0, primero = -1;
        for (int i = 0; i < W * H; i++) if (mem[e.frente][i] != espera[i]) { distintos++; if (primero < 0) primero = i; }
        CK(distintos == 0, "cuadro %d (caso %u): %d puntos distintos, el primero en %d,%d", cuadro, que, distintos, primero % W, primero / W);
        if (fallos > 10) break;
    }
    /* con poco cambio, poca copia: moviendo solo el puntero, cada cuadro copia como mucho donde estaba en los tres ultimos cuadros (en
     * esta memoria, en la otra y lo que repone el volcado de siempre), nunca la pantalla entera */
    for (int cuadro = 0; cuadro < 300; cuadro++) {
        px = 5 + (cuadro * 3) % (W - 20); py = 5 + (cuadro * 2) % (H - 20);
        if (pdx != px || pdy != py) ensucia(pdx, pdy, CUR, CUR);
        if (halo_d) ensucia(4, hy_d, W - 8, 1);
        halo = 0;
        long antes = copiados;
        int atras = cb_empieza(&e, sucio, nsucio, W, H, dano, 0);
        copia(mem[atras]); encima(mem[atras], px, py, 0, 0); cb_sobre(&e, atras, px, py, CUR, CUR); cb_acaba(&e, atras);
        pdx = px; pdy = py; halo_d = 0;
        if (cuadro >= 4) CK(copiados - antes <= 3 * CUR * CUR, "cuadro %d: mover el puntero copia %ld puntos (el puntero son %d)", cuadro, copiados - antes, CUR * CUR);
        memcpy(espera, dib, sizeof espera); encima(espera, px, py, 0, 0);
        CK(memcmp(mem[e.frente], espera, sizeof espera) == 0, "cuadro %d: la pantalla no es el dibujo con el puntero", cuadro);
    }
    /* y sin ningun cambio, ninguna copia mas que el puntero de esta memoria */
    for (int cuadro = 0; cuadro < 6; cuadro++) {
        long antes = copiados;
        int atras = cb_empieza(&e, sucio, nsucio, W, H, dano, 0);
        copia(mem[atras]); encima(mem[atras], px, py, 0, 0); cb_sobre(&e, atras, px, py, CUR, CUR); cb_acaba(&e, atras);
        if (cuadro >= 2) CK(copiados - antes <= CUR * CUR, "cuadro quieto %d: copia %ld puntos", cuadro, copiados - antes);
    }

    /* la lista de lo pintado encima se queda corta: esa memoria se rehace entera y no queda nada viejo */
    cb_inicia(&e); memset(mem, 0, sizeof mem); memset(dib, 0, sizeof dib); nsucio = 0;
    for (int v = 0; v < 6; v++) {
        int atras = cb_empieza(&e, sucio, nsucio, W, H, dano, 0);
        copia(mem[atras]);
        for (int k = 0; k < CB_SOBRE + 5; k++) { int x = (k * 7 + v * 3) % (W - 2), y = (k * 5 + v) % (H - 2); mem[atras][y * W + x] = 0xABCDEFu; cb_sobre(&e, atras, x, y, 1, 1); }
        cb_acaba(&e, atras);
    }
    { int atras = cb_empieza(&e, sucio, 0, W, H, dano, 0); copia(mem[atras]); cb_acaba(&e, atras);
      int sucios = 0; for (int i = 0; i < W * H; i++) sucios += mem[e.frente][i] != dib[i];
      CK(sucios == 0, "quedan %d puntos de lo pintado encima", sucios); }
    cb_sobre(&e, 0, 1, 1, 0, 5); cb_sobre(&e, 2, 1, 1, 5, 5); cb_sobre(&e, -1, 1, 1, 5, 5);   /* nada de esto se apunta ni rompe */

    /* el controlador de la tarjeta Bochs (pc_bochs.c) con una tarjeta simulada */
    {
        const uint64_t MAPA = 4096ull * 4096ull;
        struct tarjeta t = tj_nueva(1, 1920, 1080, 256); struct pb_puertos pp = { tj_lee, tj_escribe, &t };
        CK(pb_prepara(&pp, 1920, 1080, MAPA) == 0, "QEMU con 16 MB a 1920x1080: caben dos");
        CK(t.escrituras == 0, "y sin escribir nada (%d escrituras)", t.escrituras);
        pb_ensena(&pp, 1080, 1); CK(t.r[PB_Y_OFF] == 1080, "ensenar la segunda es Y_OFFSET = alto (%u)", t.r[PB_Y_OFF]);
        pb_ensena(&pp, 1080, 0); CK(t.r[PB_Y_OFF] == 0, "y la primera, 0");
        t.r[PB_Y_OFF] = 300; CK(pb_prepara(&pp, 1920, 1080, MAPA) == 0 && t.r[PB_Y_OFF] == 0, "si estaba desplazada, se empieza en la primera");
        t = tj_nueva(1, 1920, 1200, 256); CK(pb_prepara(&pp, 1920, 1200, MAPA) == -3, "1920x1200 dos veces no cabe en 16 MB");
        t = tj_nueva(1, 1920, 1200, 512); CK(pb_prepara(&pp, 1920, 1200, MAPA) == -4, "con 32 MB cabe en la tarjeta pero no en lo proyectado");
        CK(pb_prepara(&pp, 1920, 1200, 2 * MAPA) == 0, "y con 32 MB proyectados, si");
        t = tj_nueva(1, 1280, 720, 256); CK(pb_prepara(&pp, 1920, 1080, MAPA) == -2, "la tarjeta esta en otro modo");
        t = tj_nueva(1, 1280, 720, 256); t.r[PB_BPP] = 16; CK(pb_prepara(&pp, 1280, 720, MAPA) == -2, "a 16 bits, no");
        t = tj_nueva(1, 1280, 720, 256); t.r[PB_ENABLE] = 0; CK(pb_prepara(&pp, 1280, 720, MAPA) == -2, "apagada, no");
        t = tj_nueva(1, 1280, 720, 256); t.r[PB_ID] = 0x1234; CK(pb_prepara(&pp, 1280, 720, MAPA) == -1, "no es una Bochs");
        t = tj_nueva(0, 1280, 720, 256); CK(pb_prepara(&pp, 1280, 720, MAPA) == 0 && t.r[PB_VIRT_H] == 1440, "una Bochs de verdad: se le pide la pantalla virtual de dos alturas (%u)", t.r[PB_VIRT_H]);
        t = tj_nueva(0, 1280, 720, 256); t.fija = 1; CK(pb_prepara(&pp, 1280, 720, MAPA) == -5, "y si no la da, no");
        CK(pb_prepara(0, 1280, 720, MAPA) == -6 && pb_prepara(&pp, 0, 0, MAPA) == -2, "sin tarjeta o sin tamano, no");
        pb_ensena(0, 720, 1);
    }

    printf("test_cambio_1602: %d comprobaciones, %d fallos\n", total, fallos);
    return fallos ? 1 : 0;
}
