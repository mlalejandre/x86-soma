/* SOMA_628_MONTAJE_PRO: lo nuevo del proyecto en el anfitrion: formatos (horizontal, vertical, cuadrado), encaje de cada clip
 * (llenar recorta y no deja bandas; ajustar deja bandas), marcadores (poner, quitar, en orden, ir al siguiente y al anterior),
 * bordes de clip, el imán, el archivo y una tanda al azar (con ASan). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/apps/montaje_core.h"

static int fallos, comprob;
#define CHECK(c, ...) do { comprob++; if (!(c)) { fallos++; if (fallos < 30) { printf("  FALLO (linea %d): ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } } while (0)
static uint32_t rnd = 628; static uint32_t al(void) { rnd = rnd * 1103515245u + 12345u; return rnd >> 8; }

int main(void)
{
    static struct mj_proy p, q; static char t1[65536], t2[65536];
    mj_nuevo(&p, "pro");
    CHECK(mj_formato(&p, 720, 1280, 30) == 0 && p.w == 720 && p.h == 1280, "vertical");
    CHECK(mj_formato(&p, 1080, 1080, 25) == 0 && p.w == 1080 && p.fps == 25, "cuadrado");
    CHECK(mj_formato(&p, 1080, 1920, 30) == 0, "vertical 1080");
    CHECK(mj_formato(&p, 1081, 1920, 30) < 0 && mj_formato(&p, 1080, 1922, 30) < 0 && mj_formato(&p, 100, 100, 30) < 0 && mj_formato(&p, 720, 1280, 60) < 0, "fuera de rango");
    /* encaje: un video 16:9 en un montaje vertical */
    mj_formato(&p, 90 * 2, 160 * 2, 30);
    mj_anade(&p, "/a.mp4", MJ_VIDEO, 5000);
    static uint32_t img[160 * 90], out[180 * 320]; for (int i = 0; i < 160 * 90; i++) img[i] = 0x00FF8000u;
    struct mj_img im = { img, 160, 90, 160 }; struct mj_mom m;
    mj_momento(&p, 1000, &m); mj_compone(&p, &m, &im, 0, out, 180, 320);
    CHECK(out[10 * 180 + 90] == 0 && out[160 * 180 + 90] == 0x00FF8000u, "auto: el video entra entero, con bandas arriba y abajo (%06X %06X)", out[10 * 180 + 90], out[160 * 180 + 90]);
    CHECK(mj_encaje(&p, 0, MJ_E_LLENAR) == 0, "llenar");
    mj_compone(&p, &m, &im, 0, out, 180, 320);
    CHECK(out[2 * 180 + 2] == 0x00FF8000u && out[317 * 180 + 177] == 0x00FF8000u, "llenar: sin bandas (%06X %06X)", out[2 * 180 + 2], out[317 * 180 + 177]);
    mj_anade(&p, "/f.jpg", MJ_FOTO, 0); mj_encaje(&p, 1, MJ_E_AJUSTAR);
    mj_momento(&p, 5500, &m); mj_compone(&p, &m, &im, 0, out, 180, 320);
    CHECK(out[10 * 180 + 90] == 0, "ajustar una foto deja bandas");
    CHECK(mj_encaje(&p, 0, 3) < 0 && mj_encaje(&p, 9, 1) < 0, "encaje fuera de rango");
    /* marcadores */
    mj_formato(&p, 1280, 720, 30);
    CHECK(mj_marca(&p, 3000) == 1 && mj_marca(&p, 1000) == 1 && mj_marca(&p, 2000) == 1 && p.nmarca == 3 && p.marca[0] == 1000 && p.marca[2] == 3000, "en orden");
    CHECK(mj_marca(&p, 2100) == 0 && p.nmarca == 2 && p.marca[1] == 3000, "uno cerca del otro lo quita");
    uint32_t o;
    CHECK(mj_marca_sig(&p, 1500, 1, &o) == 1 && o == 3000 && mj_marca_sig(&p, 1500, -1, &o) == 1 && o == 1000, "siguiente y anterior");
    CHECK(mj_marca_sig(&p, 3000, 1, &o) == 0 && mj_marca_sig(&p, 1000, -1, &o) == 0, "no hay mas");
    for (uint32_t i = 0; i < 40; i++) mj_marca(&p, 10000 + i * 1000);
    CHECK(p.nmarca == MJ_MARCAS && mj_marca(&p, 999999) < 0, "como mucho %d", MJ_MARCAS);
    /* bordes */
    mj_nuevo(&q, "b"); mj_anade(&q, "/a.mp4", MJ_VIDEO, 5000); mj_anade(&q, "/b.mp4", MJ_VIDEO, 4000); mj_transicion(&q, 1, MJ_T_FUNDIDO, 1000);
    CHECK(mj_borde_sig(&q, 0, 1, &o) && o == 4000 && mj_borde_sig(&q, 4000, 1, &o) && o == 5000 && mj_borde_sig(&q, 5000, 1, &o) && o == 8000, "bordes hacia delante (con el solape): %u", o);
    CHECK(mj_borde_sig(&q, 8000, -1, &o) && o == 5000 && !mj_borde_sig(&q, 8000, 1, &o), "y hacia atras");
    /* imán */
    int pg;
    mj_marca(&q, 6000);
    CHECK(mj_iman(&q, 4050, 100, 0xFFFFFFFFu, &pg) == 4000 && pg, "pega al principio del clip 2");
    CHECK(mj_iman(&q, 5950, 100, 0xFFFFFFFFu, &pg) == 6000 && pg, "pega al marcador");
    CHECK(mj_iman(&q, 7100, 100, 7150, &pg) == 7150 && pg, "pega al cabezal");
    CHECK(mj_iman(&q, 2500, 100, 0xFFFFFFFFu, &pg) == 2500 && !pg, "lejos de todo, no");
    /* archivo */
    mj_nuevo(&p, "f"); mj_formato(&p, 1080, 1920, 30); p.calidad = 1; mj_anade(&p, "/a.mp4", MJ_VIDEO, 5000); mj_encaje(&p, 0, MJ_E_LLENAR); mj_marca(&p, 1234); mj_marca(&p, 4321);
    int n1 = mj_guarda(&p, t1, sizeof t1);
    CHECK(n1 > 0 && strstr(t1, "formato 1080 1920 30") && strstr(t1, "encaje llenar") && strstr(t1, "calidad alta") && strstr(t1, "marca 1234\nmarca 4321"), "se guarda:\n%s", t1);
    CHECK(mj_lee(&q, t1, (uint32_t)n1) == 0 && mj_guarda(&q, t2, sizeof t2) == n1 && !memcmp(t1, t2, (size_t)n1), "ida y vuelta");
    const char *malos[] = { "SOMA-MONTAJE 1\nmarca 500\nmarca 400\n", "SOMA-MONTAJE 1\nclip v 0 5000 5000 corte 0 0 /a.mp4\nencaje raro\n", "SOMA-MONTAJE 1\nencaje llenar\n",
        "SOMA-MONTAJE 1\ncalidad maxima\n", "SOMA-MONTAJE 1\nformato 1080 1922 30\n" };
    for (unsigned i = 0; i < sizeof malos / sizeof *malos; i++) CHECK(mj_lee(&q, malos[i], (uint32_t)strlen(malos[i])) < 0, "rechaza el malo %u", i);
    /* al azar */
    mj_nuevo(&p, "z");
    for (int it = 0; it < 4000; it++) {
        uint32_t op = al() % 7, i = p.n ? al() % p.n : 0, tot = mj_total(&p);
        switch (op) {
        case 0: mj_anade(&p, al() & 1 ? "/a.mp4" : "/f.jpg", al() % 3 ? MJ_VIDEO : MJ_FOTO, 500 + al() % 9000); break;
        case 1: mj_borra(&p, i); break;
        case 2: mj_encaje(&p, i, (int)(al() % 4)); break;
        case 3: mj_marca(&p, al() % (tot + 1000)); break;
        case 4: { uint32_t t = al() % (tot + 1000); int d = al() & 1 ? 1 : -1; if (mj_marca_sig(&p, t, d, &o)) CHECK(d > 0 ? o > t : o < t, "marca en su lado"); if (mj_borde_sig(&p, t, d, &o)) CHECK(d > 0 ? o > t : o < t, "borde en su lado"); break; }
        case 5: { uint32_t t = al() % (tot + 1000), v = mj_iman(&p, t, 200, al() % (tot + 1000), &pg); CHECK(pg ? (v > t ? v - t : t - v) <= 200 : v == t, "el iman no pega de lejos"); break; }
        default: { static const uint32_t F[6][2] = { { 1280, 720 }, { 720, 1280 }, { 720, 720 }, { 1920, 1080 }, { 1080, 1920 }, { 480, 854 } }; uint32_t k = al() % 6; mj_formato(&p, F[k][0], F[k][1], 30); }
        }
        for (uint32_t k = 1; k < p.nmarca; k++) CHECK(p.marca[k] > p.marca[k - 1], "marcadores en orden");
        if (it % 100 == 0) { int a = mj_guarda(&p, t1, sizeof t1); if (a > 0) { CHECK(mj_lee(&q, t1, (uint32_t)a) == 0, "se lee lo guardado"); int b = mj_guarda(&q, t2, sizeof t2); CHECK(a == b && !memcmp(t1, t2, (size_t)a), "igual tras guardar y leer"); } }
    }
    printf("[montaje_628] %d comprobaciones, %d fallos\n", comprob, fallos);
    return fallos ? 1 : 0;
}
