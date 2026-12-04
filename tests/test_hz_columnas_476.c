/* SOMA_476_HZ_COLUMNAS: geometria de las columnas de Horizonte (anfitrion). Todas las combinaciones de minimos reales a 1024, 1280 y
 * 1920 px: columnas dentro del area, sin solaparse, con su hueco, y los cortes arrastrados nunca dejan una columna bajo su minimo. */
#include <stdio.h>
#include <stdlib.h>
#include "ui/horizonte_geom.h"

static int fallos, compr;
#define OK(c, ...) do { compr++; if (!(c)) { fallos++; if (fallos < 20) { printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } } while (0)

int main(void)
{
    /* minimos de ancho de las aplicaciones (her_app_min_w: 320..1000) y 0 = columna libre */
    static const int32_t mins[] = { 0, 320, 360, 420, 480, 520, 560, 600, 640, 700, 760, 820, 900, 1000 };
    const int nm = (int)(sizeof mins / sizeof mins[0]);
    static const uint32_t res[][2] = { { 1024, 768 }, { 1280, 720 }, { 1280, 1024 }, { 1920, 1080 }, { 2560, 1440 }, { 800, 600 } };
    for (unsigned r = 0; r < sizeof res / sizeof res[0]; ++r) {
        struct hz_rect a = hz_area_util(res[r][0], res[r][1]);
        int n = hz_col_num(a);
        OK(n == (res[r][0] >= 1920 ? 3 : 2), "num %u", res[r][0]);
        int32_t corte[HZ_COL_MAX];
        hz_col_cortes_iguales(a, n, corte);
        for (int c = 0; c < n; ++c) {
            struct hz_rect q = hz_col_rect(a, n, corte, c);
            OK(q.x >= a.x + 4 && q.x + q.w <= a.x + a.w - 4 && q.y >= a.y && q.y + q.h <= a.y + a.h, "dentro %u c%d", res[r][0], c);
            if (c > 0) { struct hz_rect p = hz_col_rect(a, n, corte, c - 1); int32_t hueco = q.x - (p.x + p.w); OK(hueco >= 4 && hueco <= 8, "hueco %d", hueco); }
            if (c == n - 1) OK(a.x + a.w - (q.x + q.w) >= 4 && a.x + a.w - (q.x + q.w) <= 8, "margen");
        }
        /* cada combinacion de minimos: caben o no, y si se arrastran los cortes a cualquier sitio nunca queda una columna bajo su minimo */
        for (int i = 0; i < nm; ++i) for (int j = 0; j < nm; ++j) for (int k = 0; k < (n == 3 ? nm : 1); ++k) {
            int32_t mn[3] = { mins[i], mins[j], n == 3 ? mins[k] : 0 };
            int32_t cc[HZ_COL_MAX]; hz_col_cortes_iguales(a, n, cc);
            int caben = hz_col_caben(a, n, cc, mn);
            int esperado = 1; for (int c = 0; c < n; ++c) if (mn[c] && hz_col_rect(a, n, cc, c).w < mn[c]) esperado = 0;
            OK(caben == esperado, "caben");
            if (!caben) continue;
            for (int32_t x = a.x - 50; x < a.x + a.w + 50; x += 37) {
                int kk = (int)(((x < 0 ? -x : x) / 37) % (n - 1));
                hz_col_mueve_corte(a, n, cc, kk, x, mn);
                OK(hz_col_caben(a, n, cc, mn), "tras mover el corte %d a %d (%dx%d)", kk, x, res[r][0], res[r][1]);
                for (int c = 0; c < n; ++c) OK(hz_col_rect(a, n, cc, c).w >= 120 || hz_col_rect(a, n, cc, c).w >= mn[c], "columna estrecha");
                for (int c = 0; c + 1 < n - 1; ++c) OK(cc[c] < cc[c + 1], "orden de cortes");
                OK(hz_col_mueve_corte(a, n, cc, -1, x, mn) == 0 && hz_col_mueve_corte(a, n, cc, n - 1, x, mn) == 0, "corte fuera de rango");
            }
        }
    }
    printf("test_hz_columnas_476: %d comprobaciones, %d fallos\n", compr, fallos);
    return fallos ? 1 : 0;
}
