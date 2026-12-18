/* SOMA_870_MONTAJE_NUCLEOS: componer un fotograma por franjas (como al exportar con varios nucleos) da EXACTAMENTE lo mismo que
 * componerlo de una vez. Un montaje con dos videos y una foto (Ken Burns), fundido, deslizamiento y fundido a negro, filtros de
 * color y vineta; para muchos instantes se compone de una vez y repartido en 2, 3 y 7 trozos hechos al reves (si una franja
 * dependiera de otra, se veria), a 640x360 y a 1920x1080, con imagenes de tamanos que no encajan (bandas). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/apps/montaje_core.h"

static int fallos, total;
#define CHECK(c, m) do { total++; if (!(c)) { fallos++; printf("  FALLO %s\n", m); } } while (0)

static int g_n = 1;
static void al_reves(void (*fn)(int, int, void *), void *arg) { for (int i = g_n - 1; i >= 0; i--) fn(i, g_n, arg); }

static uint32_t azar = 7;
static uint32_t rnd(void) { azar = azar * 1103515245u + 12345u; return azar >> 8; }
static uint32_t *imagen(uint32_t w, uint32_t h)
{
    uint32_t *p = malloc((size_t)w * h * 4);
    for (uint32_t y = 0; y < h; y++) for (uint32_t x = 0; x < w; x++) p[y * w + x] = ((x * 255u / w) << 16) | ((y * 255u / h) << 8) | (rnd() & 255u);
    return p;
}

int main(void)
{
    static struct mj_proy p; mj_nuevo(&p, "nucleos");
    mj_anade(&p, "/a.mp4", MJ_VIDEO, 3000); mj_anade(&p, "/b.mp4", MJ_VIDEO, 3000); mj_anade(&p, "/c.jpg", MJ_FOTO, 3000); mj_anade(&p, "/d.mp4", MJ_VIDEO, 3000);
    mj_transicion(&p, 1, MJ_T_FUNDIDO, 1000); mj_transicion(&p, 2, MJ_T_DESLIZA, 1000); mj_transicion(&p, 3, MJ_T_NEGRO, 1000);
    p.c[0].filtro = MJ_F_CINE; p.c[1].brillo = 20; p.c[1].satur = -30; p.c[2].kb = 1; p.c[2].vineta = 60; p.c[3].filtro = MJ_F_SEPIA;
    uint32_t dims[2][2] = { { 640, 360 }, { 1920, 1080 } };
    for (int d = 0; d < 2; d++) {
        uint32_t W = dims[d][0], H = dims[d][1];
        uint32_t *ra = imagen(320, 240), *rb = imagen(1280, 720), *uno = malloc((size_t)W * H * 4), *otro = malloc((size_t)W * H * 4);
        struct mj_img ia = { ra, 320, 240, 320 }, ib = { rb, 1280, 720, 1280 };
        int distintos = 0, casos = 0;
        for (uint32_t t = 0; t < 12000; t += d ? 997 : 131) {
            struct mj_mom m; mj_momento(&p, t, &m);
            for (int quien = 0; quien < 2; quien++) {                  /* a o b con la imagen pequena */
                const struct mj_img *A = quien ? &ib : &ia, *B = quien ? &ia : &ib;
                mj_pon_reparte(0); mj_compone(&p, &m, m.a >= 0 ? A : 0, m.b >= 0 ? B : 0, uno, W, H);
                int ns[3] = { 2, 3, 7 };
                for (int k = 0; k < 3; k++) {
                    g_n = ns[k]; mj_pon_reparte(al_reves);
                    memset(otro, 0xAB, (size_t)W * H * 4);
                    mj_compone(&p, &m, m.a >= 0 ? A : 0, m.b >= 0 ? B : 0, otro, W, H);
                    casos++; if (memcmp(uno, otro, (size_t)W * H * 4)) distintos++;
                }
            }
        }
        mj_pon_reparte(0);
        char msg[160]; snprintf(msg, sizeof msg, "%ux%u: %d composiciones por franjas iguales a la de una vez (%d distintas)", W, H, casos, distintos);
        CHECK(distintos == 0 && casos > 0, msg);
        if (!distintos) printf("  ok   %s\n", msg);
        free(ra); free(rb); free(uno); free(otro);
    }
    printf("test_montaje_870: %d comprobaciones, %d fallos\n", total, fallos);
    return fallos ? 1 : 0;
}
