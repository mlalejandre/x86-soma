/* SOMA_950_MONTAJE_ARRASTRA: donde entra lo que se suelta en la linea de tiempo (mj_hueco, src/apps/montaje_core.c), con y sin
 * transiciones, y que meterlo o moverlo ahi lo deja en ese sitio. Lo de la ventana, en test_montaje_arrastra_950.py. */
#include <stdio.h>
#include <string.h>
#include "../src/apps/montaje_core.h"
static int fallos, n;
#define CK(c, ...) do { n++; if (!(c)) { fallos++; if (fallos < 25) { printf("  FALLO (linea %d): ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } } while (0)

int main(void)
{
    static struct mj_proy p;
    mj_nuevo(&p, "x");
    CK(mj_hueco(&p, 0) == 0 && mj_hueco(&p, 99999) == 0, "vacio: el unico sitio");
    mj_anade(&p, "/a.mp4", MJ_VIDEO, 10000); mj_anade(&p, "/b.mp4", MJ_VIDEO, 6000); mj_anade(&p, "/c.mp4", MJ_VIDEO, 2000);
    CK(mj_hueco(&p, 0) == 0 && mj_hueco(&p, 5000) == 0, "primera mitad del primero: delante");
    CK(mj_hueco(&p, 5001) == 1 && mj_hueco(&p, 12999) == 1, "segunda mitad del primero o primera del segundo: entre los dos");
    CK(mj_hueco(&p, 13001) == 2 && mj_hueco(&p, 16900) == 2, "entre el segundo y el tercero");
    CK(mj_hueco(&p, 17001) == 3 && mj_hueco(&p, 17999) == 3, "al final");
    uint32_t ant = 0; for (uint32_t t = 0; t < 18000; t += 50) { uint32_t k = mj_hueco(&p, t); CK(k >= ant && k <= ant + 1, "nunca salta un sitio (%u: %u tras %u)", t, k, ant); ant = k; }
    CK(mj_transicion(&p, 1, MJ_T_FUNDIDO, 1000) == 0, "fundido");
    ant = 0; for (uint32_t t = 0; t < mj_total(&p); t += 50) { uint32_t k = mj_hueco(&p, t); CK(k >= ant && k <= ant + 1, "con fundido, tampoco"); ant = k; }
    CK(ant == 3, "con fundido, al final");
    /* mover el clip de al lado: de -> hueco, como hace la ventana (quitarlo corre los de detras) */
    for (uint32_t de = 0; de < 3; ++de) for (uint32_t h = 0; h <= 3; ++h) {
        struct mj_proy q = p; char r[64]; strncpy(r, q.c[de].ruta, sizeof r - 1); r[sizeof r - 1] = 0;
        uint32_t a = h > de ? h - 1 : h; if (a >= q.n) a = q.n - 1;
        if (a != de) CK(mj_mueve(&q, de, a) == 0, "mueve %u a %u", de, a);
        CK(!strcmp(q.c[a].ruta, r) && q.n == 3, "el clip %u, soltado en el hueco %u, queda en %u", de, h, a);
    }
    printf("test_montaje_arrastra_950: %d comprobaciones, %d fallos\n", n, fallos);
    return fallos ? 1 : 0;
}
