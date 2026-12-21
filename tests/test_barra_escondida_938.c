/* SOMA_938_BARRA_ESCONDIDA: prueba del anfitrion de la barra que se esconde como el dock (src/ui/horizonte_geom.h):
 *  - con la barra fija, el area util de siempre (sin la franja); con la que se esconde, toda la pantalla; hz_area_barra no cambia;
 *  - la pestana de cada solapa: centrada en su sitio, pegada al borde, dentro de la pantalla;
 *  - cuando el raton la llama (el borde a lo ancho de su sitio, con margen, o la pestana) y cuando no (mas abajo, o lejos a un lado);
 *  - el dedo la llama cerca del borde (HZB_TOQUE), y no en el titulo de una ventana mas abajo;
 *  - sigue cerca mientras el raton este sobre ella o a menos del margen;
 *  - una ventana la tapa si la pisa, y un cajon pegado debajo de la barra no;
 *  - cuanto se corre: 0 a la vista, del todo fuera de la pantalla escondida, y siempre a menos al salir.
 * Con la barra arriba y abajo, a varias resoluciones. */
#include <stdio.h>
#include <stdlib.h>
#include "../src/ui/horizonte_geom.h"

static int fallos, n;
#define CK(c, ...) do { n++; if (!(c)) { fallos++; if (fallos < 30) { printf("  FALLO: "); printf(__VA_ARGS__); printf("\n"); } } } while (0)

int main(void)
{
    static const uint32_t res[][2] = { { 800, 600 }, { 1024, 768 }, { 1280, 720 }, { 1366, 768 }, { 1920, 1080 }, { 2560, 1440 }, { 3840, 2160 } };
    for (int pos = 0; pos < 2; ++pos)
    for (unsigned r = 0; r < sizeof res / sizeof res[0]; ++r) {
        hz_barra_arriba = pos == 0;
        uint32_t W = res[r][0], H = res[r][1];
        int32_t bh = hz_barra_alto(H);
        /* el area util */
        hz_barra_auto = 0;
        struct hz_rect f = hz_area_util(W, H), b = hz_area_barra(W, H);
        CK(f.x == b.x && f.y == b.y && f.w == b.w && f.h == b.h, "fija: area util = sin la barra %ux%u", W, H);
        CK(f.h == (int32_t)H - bh && f.y == (pos == 0 ? bh : 0), "fija: sin la franja %ux%u", W, H);
        hz_barra_auto = 1;
        struct hz_rect a = hz_area_util(W, H), b2 = hz_area_barra(W, H);
        CK(a.x == 0 && a.y == 0 && a.w == (int32_t)W && a.h == (int32_t)H, "auto: toda la pantalla %ux%u", W, H);
        CK(b2.x == b.x && b2.y == b.y && b2.w == b.w && b2.h == b.h, "auto: hz_area_barra no cambia %ux%u", W, H);
        /* las solapas de la barra de verdad */
        struct hz_barra_g g; hz_barra_geom(W, H, 120, 44, &g);
        struct hz_rect pz[2] = { g.soma, g.estado };
        for (int k = 0; k < 2; ++k) {
            struct hz_rect p = pz[k], t = hz_pieza_pestana(p, H);
            CK(t.w == HZB_PEST_W && t.h == HZB_PEST_H, "pestana de su tamano");
            CK(t.x + t.w / 2 == p.x + p.w / 2, "pestana centrada %d %ux%u", k, W, H);
            CK(pos == 0 ? t.y == 0 : t.y + t.h == (int32_t)H, "pestana pegada al borde %d %ux%u", k, W, H);
            CK(t.x >= -HZB_PEST_W / 2 && t.x + t.w <= (int32_t)W + HZB_PEST_W / 2, "pestana en la pantalla");
            int32_t cx = p.x + p.w / 2, borde = pos == 0 ? 0 : (int32_t)H - 1, lejos = pos == 0 ? bh + 30 : (int32_t)H - bh - 30;
            CK(hz_pieza_llama(p, H, cx, borde), "el borde la llama %d %ux%u", k, W, H);
            CK(hz_pieza_llama(p, H, p.x + 2, pos == 0 ? 2 : (int32_t)H - 3), "el borde, a un lado de su sitio");
            CK(!hz_pieza_llama(p, H, cx, pos == 0 ? 20 : (int32_t)H - 21) || (cx >= t.x - 6 && cx < t.x + t.w + 6 && (pos == 0 ? 20 < t.y + t.h + 6 : (int32_t)H - 21 >= t.y - 6)),
               "a 20 px del borde no la llama (salvo sobre la pestana)");
            CK(hz_pieza_llama(p, H, t.x + 3, pos == 0 ? t.y + t.h + 3 : t.y - 3), "sobre la pestana la llama %d", k);
            CK(!hz_pieza_llama(p, H, p.x - 60, borde) && !hz_pieza_llama(p, H, p.x + p.w + 60, borde), "lejos a un lado no la llama %d", k);
            CK(hz_pieza_toque(p, H, cx, pos == 0 ? HZB_TOQUE - 1 : (int32_t)H - HZB_TOQUE), "el dedo cerca del borde la llama");
            CK(!hz_pieza_toque(p, H, cx, pos == 0 ? HZB_TOQUE + 6 : (int32_t)H - HZB_TOQUE - 7), "el dedo en el titulo de una ventana no");
            CK(hz_pieza_cerca(p, H, cx, pos == 0 ? bh + 10 : (int32_t)H - bh - 10, 24), "sigue cerca a 10 px de la solapa");
            CK(!hz_pieza_cerca(p, H, cx, lejos, 24), "lejos de la solapa ya no");
            /* tapada: una ventana maximizada la pisa; un cajon pegado debajo de la barra (hz_area_barra) no */
            struct hz_rect max = { 0, 0, (int32_t)W, (int32_t)H }, cajon = { p.x, b.y, p.w, 300 };
            if (pos != 0) cajon.y = b.y + b.h - 300;
            CK(hz_pieza_tapa(p, max), "una ventana maximizada la tapa");
            CK(!hz_pieza_tapa(p, cajon), "un cajon pegado debajo no la tapa %d %ux%u", k, W, H);
            struct hz_rect lejana = { 0, (int32_t)H / 2, (int32_t)W, 40 };
            CK(!hz_pieza_tapa(p, lejana), "una ventana en medio no la tapa");
        }
        /* cuanto se corre */
        CK(hz_pieza_corre(bh, 1024) == 0, "a la vista no se corre");
        CK(hz_pieza_corre(bh, 0) >= bh + HZ_SOLAPA_F, "escondida, entera fuera (con sus curvas)");
        int32_t ant = hz_pieza_corre(bh, 0);
        for (int e = 0; e <= 1024; e += 16) { int32_t c = hz_pieza_corre(bh, e); CK(c <= ant, "al salir se corre cada vez menos (%d)", e); ant = c; }
        CK(hz_pieza_corre(bh, -5) == hz_pieza_corre(bh, 0), "fraccion negativa = escondida");
    }
    struct hz_rect vacia = { 10, 0, 0, 40 };
    CK(hz_pieza_pestana(vacia, 1080).w == 0 && !hz_pieza_llama(vacia, 1080, 10, 0) && !hz_pieza_toque(vacia, 1080, 10, 0), "una solapa que no esta (el dock vacio) no hace nada");
    printf("test_barra_escondida_938: %d comprobaciones, %d fallos\n", n, fallos);
    return fallos ? 1 : 0;
}
