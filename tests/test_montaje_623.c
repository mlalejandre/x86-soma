/* SOMA_623_MONTAJE_PROYECTO: el proyecto del editor de video (src/apps/montaje_core.c) en el anfitrion: tiempos con transiciones,
 * edicion (cortar, recortar, mover, borrar), el archivo .montaje (ida y vuelta, y que rechace lo mal formado), la composicion de
 * los fotogramas (copia exacta, ajuste con bandas, fundido, deslizar, negro, Ken Burns) y una tanda de operaciones al azar. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/apps/montaje_core.h"

static int fallos, comprob;
#define CHECK(c, ...) do { comprob++; if (!(c)) { fallos++; if (fallos < 25) { printf("  FALLO (linea %d): ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } } while (0)

static uint32_t *solido(uint32_t w, uint32_t h, uint32_t c) { uint32_t *p = malloc((size_t)w * h * 4); for (uint32_t i = 0; i < w * h; i++) p[i] = c; return p; }
static int cerca(uint32_t a, uint32_t b, int tol)
{
    for (int sh = 0; sh <= 16; sh += 8) { int x = (int)((a >> sh) & 255u), y = (int)((b >> sh) & 255u); if (abs(x - y) > tol) return 0; }
    return 1;
}
static uint32_t rnd = 12345; static uint32_t al(void) { rnd = rnd * 1103515245u + 12345u; return rnd >> 8; }

int main(void)
{
    static struct mj_proy p, q;
    mj_nuevo(&p, "Vacaciones");
    CHECK(p.w == 1280 && p.h == 720 && p.fps == 30 && p.n == 0 && !strcmp(p.nombre, "Vacaciones"), "proyecto nuevo");
    CHECK(mj_total(&p) == 0, "vacio dura 0");
    CHECK(mj_anade(&p, "/usuario/Videos/a.mp4", MJ_VIDEO, 10000) == 0 && mj_anade(&p, "/usuario/Videos/b.mp4", MJ_VIDEO, 10000) == 0 &&
          mj_anade(&p, "/usuario/Videos/c.mp4", MJ_VIDEO, 10000) == 0, "anadir 3 videos");
    CHECK(mj_total(&p) == 30000, "tres de 10 s: %u", mj_total(&p));
    CHECK(mj_transicion(&p, 0, MJ_T_FUNDIDO, 1000) < 0, "el primero no tiene transicion de entrada");
    CHECK(mj_transicion(&p, 1, MJ_T_FUNDIDO, 1000) == 0, "fundido en el 2");
    CHECK(mj_total(&p) == 29000 && mj_inicio(&p, 1) == 9000 && mj_inicio(&p, 2) == 19000, "con fundido de 1 s: total %u, inicios %u %u", mj_total(&p), mj_inicio(&p, 1), mj_inicio(&p, 2));
    struct mj_mom m;
    mj_momento(&p, 9500, &m);
    CHECK(m.a == 0 && m.b == 1 && m.mezcla == 500 && m.ta == 9500 && m.tb == 500 && m.tipo == MJ_T_FUNDIDO && m.luz == 1000, "en mitad del fundido: a %d b %d mezcla %u ta %u tb %u", m.a, m.b, m.mezcla, m.ta, m.tb);
    mj_momento(&p, 8999, &m); CHECK(m.a == 0 && m.b == -1 && m.ta == 8999, "justo antes del fundido");
    mj_momento(&p, 10000, &m); CHECK(m.a == 1 && m.b == -1 && m.ta == 1000, "tras el fundido: a %d ta %u", m.a, m.ta);
    CHECK(mj_transicion(&p, 2, MJ_T_NEGRO, 1000) == 0, "negro en el 3");
    CHECK(mj_total(&p) == 29000, "el negro no solapa: %u", mj_total(&p));
    uint32_t s2 = mj_inicio(&p, 2);
    mj_momento(&p, s2 - 250, &m); CHECK(m.a == 1 && m.luz == 500, "negro de salida a 250 ms: luz %u", m.luz);
    mj_momento(&p, s2, &m); CHECK(m.a == 2 && m.luz == 0, "en el corte a negro: luz %u", m.luz);
    mj_momento(&p, s2 + 250, &m); CHECK(m.a == 2 && m.luz == 500, "negro de entrada a 250 ms: luz %u", m.luz);
    mj_momento(&p, 40000, &m); CHECK(m.a == 2 && m.ta == 9999, "pasado el final: el ultimo fotograma (%d, %u)", m.a, m.ta);
    /* cortar, recortar, mover, borrar */
    CHECK(mj_corta(&p, 0, 4000) == 0 && p.n == 4, "cortar");
    CHECK(p.c[0].ent == 0 && p.c[0].sal == 4000 && p.c[1].ent == 4000 && p.c[1].sal == 10000 && p.c[1].trans == MJ_T_CORTE, "los dos trozos");
    CHECK(mj_total(&p) == 29000, "cortar no cambia la duracion: %u", mj_total(&p));
    CHECK(mj_corta(&p, 0, 100) < 0 && mj_corta(&p, 0, 3900) < 0, "no se corta dejando menos de 200 ms");
    CHECK(mj_recorta(&p, 0, 500, 3500) == 0 && mj_dur_clip(&p.c[0]) == 3000, "recortar");
    CHECK(mj_recorta(&p, 0, 3000, 3000) < 0 && mj_recorta(&p, 0, 0, 12000) < 0 && mj_recorta(&p, 9, 0, 100) < 0, "recortes no validos");
    CHECK(mj_mueve(&p, 3, 0) == 0 && !strcmp(p.c[0].ruta, "/usuario/Videos/c.mp4") && p.c[0].trans == MJ_T_CORTE, "mover al principio (pierde la transicion de entrada)");
    CHECK(mj_mueve(&p, 0, 3) == 0 && !strcmp(p.c[3].ruta, "/usuario/Videos/c.mp4"), "y al final");
    CHECK(mj_titulo(&p, 1, "Primer día\nen la playa", MJ_TIT_CENTRO) == 0 && !strcmp(p.c[1].titulo, "Primer día en la playa"), "titulo: %s", p.c[1].titulo);
    char largo[300]; memset(largo, 0, sizeof largo); for (int i = 0; i < 70; i++) strcat(largo, "ñ");
    mj_titulo(&p, 2, largo, MJ_TIT_ABAJO);
    CHECK(strlen(p.c[2].titulo) % 2 == 0 && strlen(p.c[2].titulo) < MJ_TITULO, "un titulo largo no corta una letra a medias (%zu bytes)", strlen(p.c[2].titulo));
    CHECK(mj_anade(&p, "/usuario/Imágenes/Fotos/playa.jpg", MJ_FOTO, 0) == 0 && p.c[4].tipo == MJ_FOTO && mj_dur_clip(&p.c[4]) == MJ_FOTO_MS && p.c[4].kb, "una foto de 4 s con Ken Burns");
    CHECK(mj_recorta(&p, 4, 0, 7000) == 0 && mj_dur_clip(&p.c[4]) == 7000 && mj_recorta(&p, 4, 0, 100) < 0, "la foto dura lo que se diga (desde 0,5 s)");
    CHECK(mj_transicion(&p, 4, MJ_T_DESLIZA, 99999) == 0 && p.c[4].trans_ms == MJ_TRANS_MAX, "transicion hasta 3 s");
    /* el archivo .montaje: ida y vuelta */
    static char a1[16384], a2[16384];
    int n1 = mj_guarda(&p, a1, sizeof a1);
    CHECK(n1 > 0 && mj_lee(&q, a1, (uint32_t)n1) == 0, "guardar y leer");
    int n2 = mj_guarda(&q, a2, sizeof a2);
    CHECK(n1 == n2 && !memcmp(a1, a2, (size_t)n1), "lo leido se guarda igual");
    CHECK(q.n == p.n && mj_total(&q) == mj_total(&p) && !strcmp(q.c[1].titulo, p.c[1].titulo) && q.c[1].tit_pos == MJ_TIT_CENTRO, "el proyecto leido es el mismo");
    CHECK(mj_guarda(&p, a2, 20) < 0, "no cabe: -1");
    const char *malos[] = {
        "SOMA-MONTAJA 1\n", "SOMA-MONTAJE 1\nformato 1281 720 30\n", "SOMA-MONTAJE 1\nformato 1280 720 60\n",
        "SOMA-MONTAJE 1\nclip v 0 10 0 corte 0 0 /a.mp4\n", "SOMA-MONTAJE 1\nclip x 0 1000 0 corte 0 0 /a.mp4\n",
        "SOMA-MONTAJE 1\nclip v 0 1000 0 giro 0 0 /a.mp4\n", "SOMA-MONTAJE 1\nclip v 0 1000 500 corte 0 0 /a.mp4\n",
        "SOMA-MONTAJE 1\nclip v 0 1000 0 corte 0 0 /a\001b.mp4\n", "SOMA-MONTAJE 1\ntitulo abajo hola\n",
        "SOMA-MONTAJE 1\nclip f 0 99999999999 0 corte 0 0 /a.jpg\n", "", "SOMA-MONTAJE 1\nclip v 0 1000 0 corte 0 0 \n" };
    for (unsigned k = 0; k < sizeof malos / sizeof *malos; k++) CHECK(mj_lee(&q, malos[k], (uint32_t)strlen(malos[k])) < 0, "rechaza el mal formado %u", k);
    { char rl[400] = "SOMA-MONTAJE 1\nclip v 0 1000 0 corte 0 0 /"; for (int i = 0; i < 250; i++) strcat(rl, "x"); strcat(rl, "\n"); CHECK(mj_lee(&q, rl, (uint32_t)strlen(rl)) < 0, "ruta demasiado larga"); }
    { const char *ok = "SOMA-MONTAJE 1\r\nnombre Prueba\r\nformato 1920 1080 25\r\nclip v 100 2100 5000 corte 0 0 /usuario/V\xc3\xad" "deos/x.mp4\r\n"; CHECK(mj_lee(&q, ok, (uint32_t)strlen(ok)) == 0 && q.w == 1920 && q.fps == 25 && q.n == 1 && mj_total(&q) == 2000, "con CRLF y 1080p a 25"); }
    /* ---- composicion */
    const uint32_t W = 320, H = 180;
    uint32_t *dst = malloc(W * H * 4);
    struct mj_proy c; mj_nuevo(&c, "c"); c.w = W; c.h = H;
    mj_anade(&c, "/a.mp4", MJ_VIDEO, 4000); mj_anade(&c, "/b.mp4", MJ_VIDEO, 4000);
    uint32_t *rojo = solido(W, H, 0xFF0000), *azul = solido(W, H, 0x0000FF), *gris = solido(160, 160, 0x808080);
    struct mj_img ir = { rojo, W, H, W }, ia = { azul, W, H, W }, ig = { gris, 160, 160, 160 };
    mj_momento(&c, 1000, &m); mj_compone(&c, &m, &ir, 0, dst, W, H);
    int exacto = 1; for (uint32_t i = 0; i < W * H; i++) if (dst[i] != 0xFF0000) exacto = 0;
    CHECK(exacto, "mismo tamano: copia exacta");
    mj_compone(&c, &m, &ig, 0, dst, W, H);
    CHECK(dst[90 * W + 0] == 0 && dst[90 * W + 69] == 0 && cerca(dst[90 * W + 70], 0x808080, 1) && cerca(dst[90 * W + 160], 0x808080, 1) && dst[90 * W + 319] == 0, "cuadrada en 16:9: bandas negras a los lados (%06x %06x)", dst[90 * W + 0], dst[90 * W + 160]);
    mj_transicion(&c, 1, MJ_T_FUNDIDO, 1000);
    mj_momento(&c, mj_inicio(&c, 1) + 500, &m); mj_compone(&c, &m, &ir, &ia, dst, W, H);
    CHECK(cerca(dst[50 * W + 50], 0x800080, 2), "fundido a la mitad: %06x", dst[50 * W + 50]);
    mj_transicion(&c, 1, MJ_T_DESLIZA, 1000);
    mj_momento(&c, mj_inicio(&c, 1) + 500, &m); mj_compone(&c, &m, &ir, &ia, dst, W, H);
    CHECK(dst[50 * W + 10] == 0xFF0000 && dst[50 * W + 310] == 0x0000FF && dst[50 * W + 159] == 0xFF0000 && dst[50 * W + 160] == 0x0000FF, "deslizar a la mitad: rojo a la izquierda, azul a la derecha");
    mj_transicion(&c, 1, MJ_T_NEGRO, 1000);
    mj_momento(&c, mj_inicio(&c, 1) - 250, &m); mj_compone(&c, &m, &ir, 0, dst, W, H);
    CHECK(cerca(dst[50 * W + 50], 0x800000, 2), "a medio camino del negro: %06x", dst[50 * W + 50]);
    /* foto con Ken Burns: llena la imagen y al final esta un 12 % mas cerca */
    struct mj_proy f; mj_nuevo(&f, "f"); f.w = W; f.h = H; mj_anade(&f, "/p.jpg", MJ_FOTO, 0);
    uint32_t *franjas = malloc(320 * 320 * 4); for (uint32_t y = 0; y < 320; y++) for (uint32_t x = 0; x < 320; x++) franjas[y * 320 + x] = (x / 20) & 1 ? 0xFFFFFF : 0x000000;
    struct mj_img ifr = { franjas, 320, 320, 320 };
    mj_momento(&f, 0, &m); mj_compone(&f, &m, &ifr, 0, dst, W, H);
    int sin_bandas = dst[0] != 0x123456 && dst[90 * W + 0] == 0x000000 && dst[90 * W + 30] == 0xFFFFFF;
    uint32_t cambios0 = 0; for (uint32_t x = 1; x < W; x++) if ((dst[90 * W + x] & 0x800000) != (dst[90 * W + x - 1] & 0x800000)) cambios0++;
    #define FRANJA(v) ({ uint32_t c0 = dst[90 * W + 170] & 0x800000, l = 170, r = 170; while (l > 0 && (dst[90 * W + l - 1] & 0x800000) == c0) l--; while (r + 1 < W && (dst[90 * W + r + 1] & 0x800000) == c0) r++; v = r - l + 1; })
    uint32_t a0, a1_; FRANJA(a0);
    mj_momento(&f, 3999, &m); mj_compone(&f, &m, &ifr, 0, dst, W, H);
    FRANJA(a1_);
    CHECK(sin_bandas && cambios0 == 15 && a0 == 20 && a1_ >= 22 && a1_ <= 23, "foto llenando y acercandose (franja de %u px -> %u px)", a0, a1_);
    /* capa con alfa */
    uint32_t capa[4] = { 0xFFFFFFFF, 0x80FFFFFF, 0x00FFFFFF, 0xFF00FF00 };
    for (uint32_t i = 0; i < W * H; i++) dst[i] = 0;
    mj_capa(dst, W, H, capa, 2, 2, 10, 10, 1000);
    CHECK(dst[10 * W + 10] == 0xFFFFFF && cerca(dst[10 * W + 11], 0x808080, 1) && dst[11 * W + 10] == 0 && dst[11 * W + 11] == 0x00FF00, "capa con alfa");
    mj_capa(dst, W, H, capa, 2, 2, -1, -1, 1000); mj_capa(dst, W, H, capa, 2, 2, (int32_t)W - 1, (int32_t)H - 1, 500);
    /* titulos: aparecen y se van con un fundido */
    mj_titulo(&c, 0, "Hola", MJ_TIT_ABAJO);
    mj_momento(&c, 0, &m); CHECK(m.tit == 0 && m.tit_alfa == 0, "el titulo empieza invisible");
    mj_momento(&c, 1500, &m); CHECK(m.tit == 0 && m.tit_alfa == 1000, "y luego se ve entero");
    /* operaciones al azar: siempre coherente, y lo guardado se lee igual */
    for (int it = 0; it < 4000; it++) {
        uint32_t op = al() % 8, i = p.n ? al() % p.n : 0;
        switch (op) {
        case 0: mj_anade(&p, al() & 1 ? "/f.jpg" : "/v.mp4", al() & 1 ? MJ_FOTO : MJ_VIDEO, 500 + al() % 20000); break;
        case 1: mj_borra(&p, i); break;
        case 2: mj_mueve(&p, i, p.n ? al() % p.n : 0); break;
        case 3: mj_corta(&p, i, al() % 15000); break;
        case 4: mj_recorta(&p, i, al() % 8000, al() % 20000); break;
        case 5: mj_transicion(&p, i, (int)(al() % 5), al() % 4000); break;
        case 6: mj_titulo(&p, i, al() & 1 ? "título" : "", (int)(al() % 2)); break;
        default: { uint32_t t = mj_total(&p) ? al() % (mj_total(&p) + 500) : 0; mj_momento(&p, t, &m);
            if (p.n) CHECK(m.a >= 0 && m.a < (int)p.n && (m.b < 0 || m.b == m.a + 1) && m.mezcla <= 1000 && m.luz <= 1000, "momento coherente en %u", t); }
        }
        CHECK(p.n <= MJ_MAX, "como mucho %d clips", MJ_MAX);
        if (p.n) CHECK(p.c[0].trans == MJ_T_CORTE, "el primero sin transicion");
        uint32_t suma = 0; for (uint32_t k = 0; k < p.n; k++) { suma += mj_dur_clip(&p.c[k]) - mj_solape(&p, k); CHECK(mj_dur_clip(&p.c[k]) >= MJ_MIN_MS, "clip demasiado corto"); }
        CHECK(suma == mj_total(&p), "la duracion total cuadra");
        if (it % 50 == 0) { int a = mj_guarda(&p, a1, sizeof a1); if (a > 0) { CHECK(mj_lee(&q, a1, (uint32_t)a) == 0, "se lee lo guardado"); int b = mj_guarda(&q, a2, sizeof a2); CHECK(a == b && !memcmp(a1, a2, (size_t)a), "igual tras guardar y leer"); } }
    }
    /* texto al azar: mj_lee no se sale de la memoria (con ASan) */
    for (int it = 0; it < 3000; it++) {
        char b[600]; uint32_t n = al() % sizeof b;
        int base = al() % 3; const char *pre = base == 0 ? "SOMA-MONTAJE 1\n" : base == 1 ? "SOMA-MONTAJE 1\nclip v " : "";
        uint32_t k = (uint32_t)strlen(pre); memcpy(b, pre, k); for (uint32_t i = k; i < n; i++) b[i] = (char)(" 0123456789vfclipcortefundidotitulo\n/"[al() % 37]);
        (void)mj_lee(&q, b, n > k ? n : k);
    }
    printf("[montaje_623] %d comprobaciones, %d fallos\n", comprob, fallos);
    free(dst); free(rojo); free(azul); free(gris); free(franjas);
    return fallos ? 1 : 0;
}
