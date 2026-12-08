/* SOMA_471_HZ_BARRA: prueba del anfitrion de la geometria de la barra (src/ui/horizonte_geom.h):
 * a 640x480, 800x600, 1024x768, 1280x720, 1366x768, 1920x1080, 2560x1440 y 3840x2160, con 0 a 32 fichas de anchos al azar:
 * nada se sale de la pantalla ni de la barra, nada se solapa, el orden es SOMA < fichas < red < hora < ayuda < apagar (SOMA_489: SOMA a la izquierda, sin campo),
 * cada ficha mide entre 72 y 200 px, si no caben aparece «+N» y cabe, ninguna diana mide menos de 24 px de alto,
 * y hz_encaja deja la ventana dentro del area util sin tamanos negativos. */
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
    srand(7);
    for (int bat = 0; bat < 2; ++bat)                                  /* SOMA_615_BATERIA: sin bateria y con ella */
    for (int pos = 0; pos < 2; ++pos)                                  /* SOMA_489_HZ_UNICO: con la barra arriba y abajo */
    for (unsigned r = 0; r < sizeof res / sizeof res[0]; ++r) {
        hz_barra_arriba = pos == 0; hz_geom_bat = bat;
        uint32_t W = res[r][0], H = res[r][1];
        struct hz_barra_g g; hz_barra_geom(W, H, 130, 44, &g);
        struct hz_rect pant = { 0, 0, (int32_t)W, (int32_t)H };
        CK(dentro(g.barra, pant) && (hz_barra_arriba ? g.barra.y == 0 : g.barra.y + g.barra.h == (int32_t)H), "barra arriba o abajo %ux%u", W, H);
        struct hz_rect *e[] = { &g.soma, &g.fichas, &g.avisos, &g.captura, &g.monitor, &g.red, &g.bateria, &g.hora, &g.ayuda, &g.apagar };   /* SOMA_568_BARRA_CAJONES, SOMA_614_CAPTURA_BARRA, SOMA_615_BATERIA */
        int NE = (int)(sizeof e / sizeof e[0]);
        if (!bat) { CK(g.bateria.w == 0, "sin bateria, sin hueco"); for (int i = 6; i + 1 < NE; ++i) e[i] = e[i + 1]; NE--; }
        for (int i = 0; i < NE; ++i) {
            CK(e[i]->w > 0 && e[i]->h >= 24 && dentro(*e[i], g.barra), "elemento %d fuera o pequeno a %ux%u", i, W, H);
            for (int j = i + 1; j < NE; ++j) CK(!solapa(*e[i], *e[j]), "%d y %d se solapan a %ux%u", i, j, W, H);
            if (i) CK(e[i - 1]->x < e[i]->x, "orden %d a %ux%u", i, W, H);
        }
        CK(g.fichas.w >= HZ_MAS_W, "sin sitio para +N a %ux%u", W, H);
        struct hz_rect a = hz_area_util(W, H);
        CK(a.h + g.barra.h == (int32_t)H && !solapa(a, g.barra) && dentro(a, pant), "area util a %ux%u", W, H);
        for (int k = 0; k <= 32; ++k) {
            int32_t des[HZ_FICHAS_MAX]; struct hz_rect out[HZ_FICHAS_MAX], mas;
            for (int i = 0; i < k && i < HZ_FICHAS_MAX; ++i) des[i] = 40 + rand() % 300;
            int vis = hz_fichas_reparto(g.fichas, k, des, out, &mas);
            int kk = k > HZ_FICHAS_MAX ? HZ_FICHAS_MAX : k;
            CK(vis >= 0 && vis <= kk, "visibles %d de %d", vis, kk);
            CK((vis < kk) == (mas.w > 0), "+N cuando no caben (%d de %d a %ux%u)", vis, kk, W, H);
            if (mas.w) CK(dentro(mas, g.fichas), "+N fuera de su zona a %ux%u con %d", W, H, k);
            for (int i = 0; i < vis; ++i) {
                CK(out[i].w >= 72 && out[i].w <= 200, "ficha de %d px", out[i].w);
                CK(dentro(out[i], g.fichas), "ficha %d fuera de su zona a %ux%u con %d", i, W, H, k);
                if (i) CK(!solapa(out[i - 1], out[i]) && out[i - 1].x < out[i].x, "fichas %d solapadas", i);
                if (mas.w) CK(!solapa(out[i], mas), "ficha y +N solapadas");
            }
        }
        for (int t = 0; t < 2000; ++t) {
            int32_t x = rand() % 4000 - 1000, y = rand() % 3000 - 1000, w = rand() % 5000, h = rand() % 4000;
            int32_t mw = 100 + rand() % 900, mh = 100 + rand() % 500;
            hz_encaja(a, mw, mh, &x, &y, &w, &h);
            CK(w >= 0 && h >= 0 && w <= a.w && h <= a.h, "tamano tras encajar");
            CK(x >= a.x && y >= a.y && x + w <= a.x + a.w && y + h <= a.y + a.h, "ventana fuera del area util a %ux%u", W, H);
        }
    }
    printf("test_hz_geom_471: %d comprobaciones, %d fallos\n", n, fallos);
    return fallos ? 1 : 0;
}
