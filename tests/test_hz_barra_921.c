/* SOMA_921_BARRA_FLOTANTE: prueba del anfitrion de la barra flotante (src/ui/horizonte_geom.h):
 * a varias resoluciones, con la barra arriba y abajo y con o sin bateria: la solapa de SOMA en la esquina izquierda, la del
 * estado en la derecha (toda la barra hasta el borde y con todos sus botones dentro), la zona del dock entre las dos sin tocarlas;
 * y hz_dock_reparto con 0 a 40 iconos: el dock centrado (o arrimado si no cabe), dentro de la zona, iconos del mismo ancho, sin
 * solaparse, en orden, y «+N» solo cuando no caben, cabiendo tambien. */
#include <stdio.h>
#include <stdlib.h>
#include "../src/ui/horizonte_geom.h"

static int fallos, n;
#define CK(c, ...) do { n++; if (!(c)) { fallos++; if (fallos < 30) { printf("  FALLO: "); printf(__VA_ARGS__); printf("\n"); } } } while (0)

static int solapa(struct hz_rect a, struct hz_rect b) { return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h; }
static int dentro(struct hz_rect a, struct hz_rect b) { return a.x >= b.x && a.y >= b.y && a.x + a.w <= b.x + b.w && a.y + a.h <= b.y + b.h; }

int main(void)
{
    static const uint32_t res[][2] = { { 640, 480 }, { 800, 600 }, { 1024, 768 }, { 1280, 720 }, { 1366, 768 }, { 1920, 1080 }, { 2560, 1440 }, { 3840, 2160 } };
    for (int bat = 0; bat < 2; ++bat)
    for (int pos = 0; pos < 2; ++pos)
    for (int tw = -1; tw <= 160; tw += 161)
    for (unsigned r = 0; r < sizeof res / sizeof res[0]; ++r) {
        hz_barra_arriba = pos == 0; hz_geom_bat = bat;
        uint32_t W = res[r][0], H = res[r][1];
        struct hz_barra_g g; hz_barra_geom(W, H, tw, 44, &g);
        CK(g.soma.x == 0 && g.soma.y == g.barra.y && g.soma.h == g.barra.h, "SOMA en la esquina %ux%u", W, H);
        CK(g.estado.x + g.estado.w == (int32_t)W && g.estado.y == g.barra.y && g.estado.h == g.barra.h, "estado hasta el borde %ux%u", W, H);
        struct hz_rect *b[] = { &g.avisos, &g.captura, &g.monitor, &g.red, &g.hora, &g.ayuda, &g.apagar };
        for (unsigned i = 0; i < sizeof b / sizeof b[0]; ++i) CK(dentro(*b[i], g.estado), "boton %u fuera del estado %ux%u", i, W, H);
        if (bat) CK(dentro(g.bateria, g.estado), "bateria fuera %ux%u", W, H);
        CK(g.fichas.x >= g.soma.x + g.soma.w + HZ_SOLAPA_F, "dock pisa la curva de SOMA %ux%u", W, H);
        CK(g.fichas.x + g.fichas.w <= g.estado.x - HZ_SOLAPA_F, "dock pisa la curva del estado %ux%u", W, H);
        if (tw < 0) CK(!g.soma_texto, "sin texto si no hay medida");
        if (tw > 0 && W >= 1280) CK(g.soma_texto, "con texto a %ux%u", W, H);
        int32_t lado = g.fichas.h, cx = (int32_t)W / 2;
        for (int k = 0; k <= 40; ++k) {
            struct hz_rect out[HZ_FICHAS_MAX], mas, dock;
            int vis = hz_dock_reparto(g.fichas, k, lado, cx, out, &mas, &dock);
            int kk = k > HZ_FICHAS_MAX ? HZ_FICHAS_MAX : k;
            if (!k) { CK(vis == 0 && dock.w == 0 && mas.w == 0, "vacio"); continue; }
            CK(dentro(dock, g.fichas), "dock fuera de la zona k=%d %ux%u", k, W, H);
            CK(vis <= kk && (vis == kk ? mas.w == 0 : mas.w > 0), "+N k=%d vis=%d %ux%u", k, vis, W, H);
            if (!mas.w) { int32_t c = dock.x + dock.w / 2; int arrimado = dock.x == g.fichas.x || dock.x + dock.w == g.fichas.x + g.fichas.w;
                          CK((c - cx <= 1 && cx - c <= 1) || arrimado, "ni centrado ni arrimado k=%d %ux%u (%d)", k, W, H, c); }
            for (int i = 0; i < vis; ++i) {
                CK(dentro(out[i], dock) && out[i].w == lado + 8, "icono %d k=%d %ux%u", i, k, W, H);
                if (i) CK(out[i - 1].x + out[i - 1].w <= out[i].x, "orden/solape %d k=%d", i, k);
            }
            if (mas.w) { CK(dentro(mas, dock), "+N fuera k=%d %ux%u", k, W, H); if (vis) CK(!solapa(mas, out[vis - 1]), "+N pisa k=%d", k); }
        }
        /* centro desplazado: se arrima, sin salirse */
        struct hz_rect out[HZ_FICHAS_MAX], mas, dock;
        hz_dock_reparto(g.fichas, 3, lado, 0, out, &mas, &dock);
        CK(dock.x == g.fichas.x, "arrimado a la izquierda %ux%u", W, H);
        hz_dock_reparto(g.fichas, 3, lado, (int32_t)W * 4, out, &mas, &dock);
        CK(dock.x + dock.w == g.fichas.x + g.fichas.w, "arrimado a la derecha %ux%u", W, H);
    }
    printf("test_hz_barra_921: %d comprobaciones, %d fallos\n", n, fallos);
    return fallos != 0;
}
