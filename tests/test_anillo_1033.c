/* SOMA_1033_COMPOSITOR: el anillo de filas del navegador (src/core/web_anillo.h). Se hace el recorrido de una persona por un documento, a saltos y a pasos, y a cada
 * paso se comprueba que la vista esta entera, que cada fila visible lleva lo de su sitio y que una tira nunca pisa lo que se esta viendo.
 *   cc -O1 -Wall -Wextra -Werror tests/test_anillo_1033.c -o build/tests/anillo_1033 && build/tests/anillo_1033 */
#include <stdio.h>
#include <stdlib.h>
#include "../src/core/web_anillo.h"
static int fallos, F[9000];
#define MAL(...) do { if (fallos++ < 10) { printf("FALLO: "); printf(__VA_ARGS__); printf("\n"); } } while (0)
static unsigned s_r = 1; static int al(int n) { s_r = s_r * 1103515245u + 12345u; return n > 0 ? (int)(s_r >> 8) % n : 0; }
int main(void)
{
    long tiras = 0, filas = 0, nuevas = 0, pasos = 0;
    for (int caso = 0; caso < 400; caso++) {
        int vh = 60 + al(900), doc = vh + 1 + al(caso % 4 ? 30000 : 300), cap = vh * 3; if (cap > doc) cap = doc;
        int sy = 0, dir = 0, lo = 0, n = 0, base = 0, tira = vh / 4 < 64 ? 64 : vh / 4;
        for (int p = 0; p < 300; p++) {
            int antes = sy, q = al(20), m = doc - vh; pasos++;
            sy += q < 12 ? al(121) * (caso & 1 ? 1 : -1) : q < 17 ? al(121) - 60 : q == 19 ? al(doc) - sy : 0;
            sy = sy < 0 ? 0 : sy > m ? m : sy;
            if (sy != antes) dir = sy > antes ? 1 : -1;
            for (int v = 0; v < 40; v++) {
                int y0 = 0, y1 = 0, r = an_plan(sy, vh, doc, lo, n, cap, dir, tira, &y0, &y1);
                if (r == 0) break;
                if (r < 0) { base = lo = sy; n = vh; y0 = lo; y1 = lo + n; nuevas++; }
                else {
                    if (y0 < 0 || y1 > doc || y1 <= y0 || y1 - y0 > cap || (y0 != lo + n && y1 != lo)) MAL("tira [%d, %d) con [%d, %d) y doc %d", y0, y1, lo, lo + n, doc);
                    if (r == 1 && !(sy >= lo && sy + vh <= lo + n)) MAL("deja para luego algo que se ve");
                    if (r == 1) for (int y = y0; y < y1; y++) { int k = an_fila(base, cap, y); for (int z = sy; z < sy + vh; z += vh - 1) if (an_fila(base, cap, z) == k) MAL("la tira pisa la fila visible %d", z); }
                    an_pon(y0, y1, cap, &lo, &n); tiras++; filas += y1 - y0;
                }
                int vueltas = 0; for (int y = y0; y < y1;) { int t = an_tramo(base, cap, y, y1), k = an_fila(base, cap, y); if (t <= 0 || k < 0 || k + t > cap) { MAL("tramo %d desde %d de %d", t, k, cap); break; } for (int i = 0; i < t; i++) F[k + i] = y + i; y += t; vueltas++; }
                if (vueltas > 2) MAL("%d tramos", vueltas);
                if (n > cap || lo < 0 || lo + n > doc) MAL("queda [%d, %d) de %d, caben %d", lo, lo + n, doc, cap);
                if (!(sy >= lo && sy + vh <= lo + n)) MAL("la vista [%d, %d) no esta en [%d, %d)", sy, sy + vh, lo, lo + n);
                if (v == 39) MAL("no acaba nunca");
                if (al(3) == 0) break;                                   /* no siempre da tiempo a llenar el margen */
            }
            for (int y = lo; y < lo + n; y++) if (F[an_fila(base, cap, y)] != y) { MAL("la fila %d lleva la %d", y, F[an_fila(base, cap, y)]); break; }
        }
    }
    printf("anillo_1033: %ld pasos, %ld tiras (%ld filas), %ld veces de nuevo, %d fallos\n", pasos, tiras, filas, nuevas, fallos);
    return fallos != 0;
}
