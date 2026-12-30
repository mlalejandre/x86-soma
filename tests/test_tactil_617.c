/* SOMA_617_TACTIL: pantallas tactiles (src/core/tactil.c): descriptores (multitactil al estilo Windows con modo hibrido, la
 * tableta de QEMU, un raton normal que NO debe valer), informes y gestos. */
#include <stdio.h>
#include <string.h>
#include "../src/core/tactil.h"
static int fallos;
#define CK(c, ...) do { if (!(c)) { fallos++; printf("FALLO %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* pantalla tactil: ID 1 = dos dedos por informe + Contact Count; ID 3 = Input Mode; ID 4 = raton de emulacion */
#define DEDO 0x09, 0x22, 0xA1, 0x02, 0x09, 0x42, 0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x01, 0x81, 0x02, \
             0x09, 0x32, 0x81, 0x02, 0x95, 0x06, 0x81, 0x03, 0x75, 0x08, 0x09, 0x51, 0x95, 0x01, 0x25, 0x0A, 0x81, 0x02, \
             0x05, 0x01, 0x26, 0xFF, 0x7F, 0x75, 0x10, 0x95, 0x01, 0x09, 0x30, 0x81, 0x02, 0x09, 0x31, 0x81, 0x02, 0x05, 0x0D, 0xC0
static const uint8_t TS[] = {
    0x05, 0x0D, 0x09, 0x04, 0xA1, 0x01, 0x85, 0x01, DEDO, DEDO,
    0x05, 0x0D, 0x09, 0x54, 0x25, 0x7F, 0x95, 0x01, 0x75, 0x08, 0x81, 0x02,
    0x85, 0x02, 0x09, 0x55, 0x25, 0x0A, 0xB1, 0x02, 0xC0,
    0x09, 0x0E, 0xA1, 0x01, 0x85, 0x03, 0x09, 0x23, 0xA1, 0x02, 0x09, 0x52, 0x09, 0x53, 0x15, 0x00, 0x25, 0x0A, 0x75, 0x08, 0x95, 0x02, 0xB1, 0x02, 0xC0, 0xC0,
    0x05, 0x01, 0x09, 0x02, 0xA1, 0x01, 0x85, 0x04, 0x09, 0x01, 0xA1, 0x00, 0x05, 0x09, 0x19, 0x01, 0x29, 0x02, 0x15, 0x00, 0x25, 0x01,
    0x95, 0x02, 0x75, 0x01, 0x81, 0x02, 0x95, 0x06, 0x81, 0x03, 0x05, 0x01, 0x09, 0x30, 0x09, 0x31, 0x26, 0xFF, 0x7F, 0x75, 0x10, 0x95, 0x02, 0x81, 0x02, 0xC0, 0xC0,
};
static const uint8_t TABLETA[] = {   /* la de QEMU (usb-tablet) */
    0x05, 0x01, 0x09, 0x02, 0xa1, 0x01, 0x09, 0x01, 0xa1, 0x00, 0x05, 0x09, 0x19, 0x01, 0x29, 0x03, 0x15, 0x00, 0x25, 0x01, 0x95, 0x03,
    0x75, 0x01, 0x81, 0x02, 0x95, 0x01, 0x75, 0x05, 0x81, 0x01, 0x05, 0x01, 0x09, 0x30, 0x09, 0x31, 0x15, 0x00, 0x26, 0xff, 0x7f,
    0x35, 0x00, 0x46, 0xff, 0x7f, 0x75, 0x10, 0x95, 0x02, 0x81, 0x02, 0x05, 0x01, 0x09, 0x38, 0x15, 0x81, 0x25, 0x7f, 0x35, 0x00,
    0x45, 0x00, 0x75, 0x08, 0x95, 0x01, 0x81, 0x06, 0xc0, 0xc0 };
static const uint8_t RATON[] = {     /* un raton normal (relativo) */
    0x05, 0x01, 0x09, 0x02, 0xA1, 0x01, 0x09, 0x01, 0xA1, 0x00, 0x05, 0x09, 0x19, 0x01, 0x29, 0x03, 0x15, 0x00, 0x25, 0x01, 0x95, 0x03,
    0x75, 0x01, 0x81, 0x02, 0x95, 0x01, 0x75, 0x05, 0x81, 0x03, 0x05, 0x01, 0x09, 0x30, 0x09, 0x31, 0x09, 0x38, 0x15, 0x81, 0x25, 0x7F,
    0x75, 0x08, 0x95, 0x03, 0x81, 0x06, 0xC0, 0xC0 };

/* un informe de la pantalla: hasta dos dedos (id, toca, x, y en 0..32767) y la cuenta */
static uint32_t inf(uint8_t *r, int n, const int *id, const int *tip, const int *x, const int *y, int cuenta)
{
    memset(r, 0, 16); r[0] = 1;
    for (int k = 0; k < n; k++) {
        uint8_t *p = r + 1 + k * 6;
        p[0] = (uint8_t)(tip[k] | (tip[k] << 1)); p[1] = (uint8_t)id[k];
        p[2] = (uint8_t)x[k]; p[3] = (uint8_t)(x[k] >> 8); p[4] = (uint8_t)y[k]; p[5] = (uint8_t)(y[k] >> 8);
    }
    r[13] = (uint8_t)cuenta;
    return 14;
}
/* el gesto con un dedo en (x, y) de pantalla de 1920x1080 */
static int X(int px) { return px * 32767 / 1919; }
static int Y(int py) { return py * 32767 / 1079; }
static struct tactil_mapa M; static struct tactil_acum A; static struct tactil_gesto G;
static void dedos(int n, const int *id, const int *x, const int *y, uint64_t ms)
{
    uint8_t r[16]; int tip[2] = { 1, 1 }, xx[2], yy[2], ii[2] = { 0, 0 };
    for (int k = 0; k < n; k++) { xx[k] = X(x[k]); yy[k] = Y(y[k]); ii[k] = id[k]; }
    uint32_t l = inf(r, n, ii, tip, xx, yy, n);
    struct tactil_marco f; if (tactil_informe(&M, &A, r, l, &f)) tactil_gesto_marco(&G, &f, ms);
}
static void suelta(uint64_t ms) { uint8_t r[16]; int z[2] = { 0, 0 }; uint32_t l = inf(r, 0, z, z, z, z, 0); struct tactil_marco f; if (tactil_informe(&M, &A, r, l, &f)) tactil_gesto_marco(&G, &f, ms); }
static int saca(struct tactil_ev *e, int max) { int n = 0; while (n < max && tactil_gesto_saca(&G, &e[n])) n++; return n; }

static int zona_si(int32_t x, int32_t y) { (void)x; (void)y; return 1; }
int main(void)
{
    CK(tactil_mapa(TS, sizeof TS, &M) && M.tipo == TAC_MULTI && M.id == 1 && M.n == 2 && M.cuenta.ok && M.xmax == 32767, "mapa multitactil (tipo %d id %d n %d)", M.tipo, M.id, M.n);
    CK(M.d[0].tip.off == 0 && M.d[0].cid.off == 8 && M.d[0].x.off == 16 && M.d[0].y.off == 32 && M.d[1].x.off == 64 && M.cuenta.off == 96 && M.bytes == 13, "posiciones de los campos");
    uint8_t mo[8]; uint32_t mn = tactil_informe_modo(&M, mo, sizeof mo);
    CK(M.modo_ok && M.modo_id == 3 && mn == 3 && mo[0] == 3 && mo[1] == 2 && mo[2] == 0, "informe de Input Mode (%u bytes: %02x %02x %02x)", mn, mo[0], mo[1], mo[2]);
    struct tactil_mapa T; CK(tactil_mapa(TABLETA, sizeof TABLETA, &T) && T.tipo == TAC_ABS && T.id == 0 && T.bt.ok && T.bt.sz == 3 && T.rueda.ok && T.bytes == 6, "tableta de QEMU: puntero absoluto");
    struct tactil_mapa R; CK(!tactil_mapa(RATON, sizeof RATON, &R), "un raton normal no es tactil");
    {   /* informe de la tableta */
        uint8_t r[6] = { 1, 0xFF, 0x3F, 0xFF, 0x7F, 0xFF }; struct tactil_marco f; struct tactil_acum a = { 0 };
        CK(tactil_informe(&T, &a, r, 6, &f) && f.absoluto && f.botones == 1 && f.c[0].x > 32700 && f.c[0].x < 32800 && f.c[0].y == 65535 && f.rueda == -1, "tableta: x %u y %u bt %u rueda %d", f.c[0].x, f.c[0].y, f.botones, f.rueda);
    }
    {   /* modo hibrido: tres dedos en dos informes */
        uint8_t r[16]; struct tactil_marco f; struct tactil_acum a = { 0 };
        int id[2] = { 5, 6 }, tip[2] = { 1, 1 }, x[2] = { 100, 200 }, y[2] = { 300, 400 };
        uint32_t l = inf(r, 2, id, tip, x, y, 3);
        CK(!tactil_informe(&M, &a, r, l, &f), "con 3 contactos, el primer informe no basta");
        int id2[2] = { 7, 0 }, tip2[2] = { 1, 0 };
        l = inf(r, 2, id2, tip2, x, y, 0);
        CK(tactil_informe(&M, &a, r, l, &f) && f.n == 3 && f.c[2].id == 7, "y el segundo lo completa (%d dedos)", f.n);
        int idl[2] = { 5, 6 }, tipl[2] = { 0, 1 };
        l = inf(r, 2, idl, tipl, x, y, 2);
        CK(tactil_informe(&M, &a, r, l, &f) && f.n == 1 && f.c[0].id == 6, "un dedo levantado no cuenta");
    }
    struct tactil_ev e[32]; int n;
    tactil_gesto_init(&G, 1920, 1080);
    {   int id[1] = { 1 }, x[1] = { 500 }, y[1] = { 300 };
        dedos(1, id, x, y, 1000); dedos(1, id, x, y, 1050); suelta(1100);
        n = saca(e, 32);
        CK(n == 3 && e[0].x == 500 && e[0].y == 300 && e[0].botones == 0 && e[1].botones == 1 && e[2].botones == 0 && e[2].x == 500, "toque = clic izquierdo donde se toca (%d eventos)", n);
    }
    {   int id[1] = { 2 }, x[1] = { 100 }, y[1] = { 100 };
        dedos(1, id, x, y, 2000); x[0] = 105; dedos(1, id, x, y, 2020); x[0] = 300; y[0] = 200; dedos(1, id, x, y, 2040); x[0] = 400; dedos(1, id, x, y, 2060); suelta(2080);
        n = saca(e, 32);
        int ok = n >= 5 && e[0].botones == 0 && e[1].botones == 1 && e[1].x == 100 && e[2].botones == 1 && e[2].x == 300 && e[n - 2].x == 400 && e[n - 1].botones == 0;
        CK(ok, "arrastrar = boton izquierdo pulsado desde donde empezo (%d eventos)", n);
    }
    {   int id[1] = { 3 }, x[1] = { 800 }, y[1] = { 600 };
        dedos(1, id, x, y, 3000); tactil_gesto_reloj(&G, 3300); n = saca(e, 32);
        CK(n == 1 && tactil_gesto_activo(&G), "a los 300 ms aun nada");
        tactil_gesto_reloj(&G, 3650); n = saca(e, 32);
        CK(n == 2 && e[0].botones == 2 && e[1].botones == 0 && e[0].x == 800, "mantener 0,6 s = clic derecho (%d)", n);
        dedos(1, id, x, y, 3700); suelta(3800); n = saca(e, 32);
        CK(n == 0 && !tactil_gesto_activo(&G), "y al soltar, nada mas (%d)", n);
    }
    {   int id[2] = { 4, 5 }, x[2] = { 900, 1000 }, y[2] = { 500, 500 };
        dedos(2, id, x, y, 4000);
        for (int k = 1; k <= 10; k++) { y[0] = y[1] = 500 + k * 20; dedos(2, id, x, y, 4000 + (uint64_t)k * 16); }
        suelta(4200); n = saca(e, 32);
        int r = 0; for (int i = 0; i < n; i++) r += e[i].rueda;
        int clics = 0; for (int i = 0; i < n; i++) clics += e[i].botones != 0;
        CK(r == 5 && clics == 0, "dos dedos bajando 200 px = 5 muescas hacia arriba, sin clics (rueda %d, clics %d)", r, clics);
    }
    {   int id[2] = { 6, 7 }, x[2] = { 700, 760 }, y[2] = { 400, 420 };
        dedos(2, id, x, y, 5000); suelta(5120); n = saca(e, 32);
        CK(n == 3 && e[1].botones == 2 && e[2].botones == 0, "toque con dos dedos = clic derecho (%d)", n);
    }
    {   int id[2] = { 8, 9 }, x[2] = { 700, 760 }, y[2] = { 400, 420 };
        dedos(2, id, x, y, 6000); suelta(6600); n = saca(e, 32);
        CK(n == 0, "dos dedos mucho rato sin moverse: nada (%d)", n);
    }
    {   /* SOMA_1334_PINZA: dos dedos que se separan de 100 a 300 px alrededor de (960, 540) */
        int id[2] = { 10, 11 }, x[2] = { 910, 1010 }, y[2] = { 540, 540 }; struct tactil_ev q[64]; int m = 0, ini = 0, fin = 0, rueda = 0, clics = 0; int32_t z = 0, cx = 0, cy = 0;
        dedos(2, id, x, y, 7000); m += saca(q + m, 64 - m);
        for (int k = 1; k <= 20; k++) { x[0] = 910 - k * 5; x[1] = 1010 + k * 5; dedos(2, id, x, y, 7000 + (uint64_t)k * 16); m += saca(q + m, 64 - m); }
        suelta(7400); m += saca(q + m, 64 - m);
        for (int i = 0; i < m; i++) { ini += q[i].pin == 1; fin += q[i].pin == 3; rueda += q[i].rueda != 0; clics += q[i].botones != 0; if (q[i].pin) { z = q[i].zoom; cx = q[i].x; cy = q[i].y; } }
        CK(ini == 1 && fin == 1 && !rueda && !clics, "pinza: empieza una vez y acaba una vez, sin rueda ni clics (%d %d %d %d)", ini, fin, rueda, clics);
        CK(z > 163840 - 2000 && z < 163840 + 2000, "pinza: se reconoce a los 120 px; de ahi a 300 es 2,5 veces (%d)", (int)z);
        CK(cx >= 958 && cx <= 962 && cy >= 538 && cy <= 542, "pinza: entre los dos dedos (%d, %d)", (int)cx, (int)cy);
    }
    {   /* juntarlos de 400 a 100 px, en diagonal */
        int id[2] = { 12, 13 }, x[2] = { 600, 883 }, y[2] = { 300, 583 }; struct tactil_ev q[64]; int m = 0; int32_t z = 0;
        dedos(2, id, x, y, 8000);
        for (int k = 1; k <= 15; k++) { x[0] = 600 + k * 7; y[0] = 300 + k * 7; x[1] = 883 - k * 7; y[1] = 583 - k * 7; dedos(2, id, x, y, 8000 + (uint64_t)k * 16); m += saca(q + m, 64 - m); }
        suelta(8400); m += saca(q + m, 64 - m);
        for (int i = 0; i < m; i++) if (q[i].pin) z = q[i].zoom;
        CK(m > 2 && q[m - 1].pin == 3 && z > 17000 && z < 18500, "pinza al reves: se reconoce a los 380 px; de ahi a 103, poco mas de la cuarta parte (%d)", (int)z);
    }
    {   /* dos dedos que bajan juntos, con la separacion bailando un poco: sigue siendo desplazar */
        int id[2] = { 14, 15 }, x[2] = { 900, 1000 }, y[2] = { 300, 300 }; struct tactil_ev q[64]; int m = 0, pin = 0, r = 0;
        dedos(2, id, x, y, 9000);
        for (int k = 1; k <= 12; k++) { y[0] = 300 + k * 20; y[1] = 300 + k * 20 + (k % 3) * 4; x[1] = 1000 + (k % 2) * 9; dedos(2, id, x, y, 9000 + (uint64_t)k * 16); m += saca(q + m, 64 - m); }
        for (int k = 1; k <= 6; k++) { x[1] = 1000 + k * 15; dedos(2, id, x, y, 9300 + (uint64_t)k * 16); m += saca(q + m, 64 - m); }      /* y luego se separan: ya no cambia de gesto */
        suelta(9500); m += saca(q + m, 64 - m);
        for (int i = 0; i < m; i++) { pin += q[i].pin != 0; r += q[i].rueda; }
        CK(!pin && r >= 5, "dos dedos bajando no son una pinza (pinza %d, rueda %d)", pin, r);
    }
    {   /* un dedo desplazando y luego otro: pinza, como en una tableta */
        tactil_zona_fn antes = G.zona; G.zona = zona_si;
        int id[2] = { 16, 17 }, x[2] = { 800, 1000 }, y[2] = { 500, 500 }; struct tactil_ev q[96]; int m = 0, ini = 0, fin = 0;
        dedos(1, id, x, y, 10000); for (int k = 1; k <= 5; k++) { y[0] = 500 + k * 10; dedos(1, id, x, y, 10000 + (uint64_t)k * 16); m += saca(q + m, 96 - m); }
        dedos(2, id, x, y, 10100); for (int k = 1; k <= 10; k++) { x[1] = 1000 + k * 12; dedos(2, id, x, y, 10100 + (uint64_t)k * 16); m += saca(q + m, 96 - m); }
        suelta(10400); m += saca(q + m, 96 - m);
        for (int i = 0; i < m; i++) { ini += q[i].pin == 1; fin += q[i].pin == 3; }
        CK(ini == 1 && fin == 1, "un dedo desplazando y despues otro: pinza (%d %d)", ini, fin); G.zona = antes;
    }
    {   /* tableta: tal cual */
        struct tactil_gesto g2; tactil_gesto_init(&g2, 1000, 500); struct tactil_marco f; memset(&f, 0, sizeof f);
        f.absoluto = 1; f.n = 1; f.c[0].x = 65535; f.c[0].y = 0; f.botones = 1; tactil_gesto_marco(&g2, &f, 1);
        struct tactil_ev q; CK(tactil_gesto_saca(&g2, &q) && q.x == 999 && q.y == 0 && q.botones == 1, "tableta: posicion y boton tal cual");
    }
    printf("test_tactil_617: %s\n", fallos ? "FALLOS" : "TODO BIEN");
    return fallos ? 1 : 0;
}
