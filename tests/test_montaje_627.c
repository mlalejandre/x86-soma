/* SOMA_627_MONTAJE_FILTROS: filtros, ajustes de color y velocidad (src/apps/montaje_core.c) en el anfitrion: lo que hace cada ajuste
 * a colores conocidos, cada filtro, la vineta, que la composicion los aplique al clip que toca (y no al otro en un fundido), la
 * velocidad (duracion, instante en el archivo, cortar, el sonido que cambia de tono), el archivo y una tanda al azar (con ASan). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "../src/apps/montaje_core.h"

static int fallos, comprob;
#define CHECK(c, ...) do { comprob++; if (!(c)) { fallos++; if (fallos < 30) { printf("  FALLO (linea %d): ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } } while (0)
static uint32_t rnd = 4242; static uint32_t al(void) { rnd = rnd * 1103515245u + 12345u; return rnd >> 8; }
#define R(v) (((v) >> 16) & 255u)
#define G(v) (((v) >> 8) & 255u)
#define B(v) ((v) & 255u)
static uint32_t con(struct mj_clip *c, uint32_t px) { uint32_t a[64]; for (int i = 0; i < 64; i++) a[i] = px; mj_colorea(c, a, 8, 8); return a[3 * 8 + 3]; }   /* el centro (sin vineta) */
static struct mj_clip limpio(void) { struct mj_clip c; memset(&c, 0, sizeof c); strcpy(c.ruta, "/a.mp4"); c.tipo = MJ_VIDEO; c.sal = 10000; c.fuente_ms = 10000; return c; }

/* sonido: un tono de 1000 Hz */
static int16_t buf[2 * 8192];
static const int16_t *fuente(void *u, const char *ruta, uint64_t m, uint32_t *n)
{
    (void)u; (void)ruta;
    if (m >= 20u * 48000u) { *n = 4096; return 0; }
    uint32_t k = 4096; for (uint32_t i = 0; i < k; i++) { int16_t v = (int16_t)(10000.0 * sin(2 * M_PI * 1000.0 * (double)(m + i) / 48000.0)); buf[2 * i] = v; buf[2 * i + 1] = v; }
    *n = k; return buf;
}
static double goertzel(const int16_t *x, int n, double f) { double w = 2 * M_PI * f / 48000.0, c = 2 * cos(w), s1 = 0, s2 = 0; for (int i = 0; i < n; i++) { double s0 = x[2 * i] + c * s1 - s2; s2 = s1; s1 = s0; } return sqrt(fmax(s1 * s1 + s2 * s2 - c * s1 * s2, 0)) / n * 2; }

int main(void)
{
    struct mj_clip c = limpio();
    CHECK(!mj_tiene_color(&c) && con(&c, 0x00336699u) == 0x00336699u, "sin ajustes no cambia nada");
    c.brillo = 50; { uint32_t v = con(&c, 0x00404040u); CHECK(R(v) > 0x40 + 40 && R(v) == G(v) && G(v) == B(v), "brillo +50 aclara el gris: %06X", v); }
    c.brillo = -50; { uint32_t v = con(&c, 0x00404040u); CHECK(R(v) < 0x40 - 40, "brillo -50 oscurece: %06X", v); }
    c.brillo = 0; c.contraste = 60; { uint32_t a = con(&c, 0x00A0A0A0u), b = con(&c, 0x00606060u); CHECK(R(a) > 0xA0 + 20 && R(b) < 0x60 - 20 && con(&c, 0x00808080u) == 0x00808080u, "contraste: claros mas claros, oscuros mas oscuros, el gris medio igual: %06X %06X", a, b); }
    c.contraste = -100; { uint32_t a = con(&c, 0x00F0F0F0u); CHECK(R(a) < 0xA0, "contraste -100 aplana: %06X", a); }
    c.contraste = 0; c.satur = -100; { uint32_t v = con(&c, 0x00FF0000u); CHECK(R(v) == G(v) && G(v) == B(v) && R(v) > 60 && R(v) < 90, "saturacion -100: gris (%06X)", v); }
    c.satur = 60; { uint32_t v = con(&c, 0x00C08080u); CHECK(R(v) > 0xC0 && G(v) < 0x80, "saturacion +60 aviva: %06X", v); }
    c.satur = 0; c.temp = 80; { uint32_t v = con(&c, 0x00808080u); CHECK(R(v) > 0x90 && B(v) < 0x70, "calido: mas rojo y menos azul: %06X", v); }
    c.temp = -80; { uint32_t v = con(&c, 0x00808080u); CHECK(B(v) > 0x90 && R(v) < 0x70, "frio: al reves: %06X", v); }
    c.temp = 0;
    /* filtros */
    c.filtro = MJ_F_BN; { uint32_t v = con(&c, 0x0020C040u); CHECK(R(v) == G(v) && G(v) == B(v), "B/N es gris: %06X", v); }
    c.filtro = MJ_F_SEPIA; { uint32_t v = con(&c, 0x00808080u); CHECK(R(v) > G(v) && G(v) > B(v), "sepia: tostado: %06X", v); }
    c.filtro = MJ_F_VIVO; { uint32_t v = con(&c, 0x00B07070u); CHECK(R(v) > 0xB0 && G(v) < 0x70, "vivo: mas color: %06X", v); }
    c.filtro = MJ_F_CALIDO; { uint32_t v = con(&c, 0x00808080u); CHECK(R(v) > B(v) + 30, "calido: %06X", v); }
    c.filtro = MJ_F_FRIO; { uint32_t v = con(&c, 0x00808080u); CHECK(B(v) > R(v) + 30, "frio: %06X", v); }
    c.filtro = MJ_F_CINE; { uint32_t s = con(&c, 0x00303030u), h = con(&c, 0x00D0D0D0u); CHECK(B(s) > R(s) && R(h) > B(h), "cine: sombras azuladas %06X, luces anaranjadas %06X", s, h); }
    c.filtro = MJ_F_ANTIGUO; { uint32_t k = con(&c, 0x00000000u); CHECK(R(k) > 15 && R(k) >= B(k), "antiguo: el negro se lava y amarillea: %06X", k); }
    c.filtro = MJ_F_DRAMA; { uint32_t v = con(&c, 0x00C02020u); CHECK(R(v) == G(v) && G(v) == B(v), "drama: blanco y negro: %06X", v); }
    for (int f = 0; f < MJ_F_N; f++) { CHECK(mj_nombre_filtro(f)[0] && mj_titulo_filtro(f)[0], "nombres"); }
    /* vineta: el centro igual, las esquinas mas oscuras */
    c.filtro = 0; c.vineta = 100;
    { static uint32_t im[64 * 36]; for (int i = 0; i < 64 * 36; i++) im[i] = 0x00C0C0C0u; mj_colorea(&c, im, 64, 36);
      CHECK(R(im[18 * 64 + 32]) >= 0xBE && R(im[0]) < 0x70 && R(im[18 * 64]) > R(im[0]) && R(im[18 * 64]) < 0xC0, "vineta: centro %02X, borde %02X, esquina %02X", R(im[18 * 64 + 32]), R(im[18 * 64]), R(im[0])); }
    c.vineta = 0;
    /* en la composicion: se aplica al clip que toca */
    static struct mj_proy p; mj_nuevo(&p, "f"); p.w = 64; p.h = 36;
    mj_anade(&p, "/a.mp4", MJ_VIDEO, 4000); mj_anade(&p, "/b.mp4", MJ_VIDEO, 4000); mj_transicion(&p, 1, MJ_T_FUNDIDO, 1000);
    mj_filtro(&p, 0, MJ_F_BN);
    static uint32_t rojo[64 * 36], azul[64 * 36], out[64 * 36];
    for (int i = 0; i < 64 * 36; i++) { rojo[i] = 0x00E02020u; azul[i] = 0x002020E0u; }
    struct mj_img ia = { rojo, 64, 36, 64 }, ib = { azul, 64, 36, 64 }; struct mj_mom m;
    mj_momento(&p, 1000, &m); mj_compone(&p, &m, &ia, 0, out, 64, 36);
    CHECK(R(out[600]) == G(out[600]) && G(out[600]) == B(out[600]), "el clip 1 sale en B/N: %06X", out[600]);
    mj_momento(&p, 3500, &m); mj_compone(&p, &m, &ia, &ib, out, 64, 36);
    CHECK(B(out[600]) > R(out[600]) + 40, "en el fundido, el clip 2 conserva su azul: %06X", out[600]);
    mj_momento(&p, 6000, &m); mj_compone(&p, &m, &ib, 0, out, 64, 36);
    CHECK(out[600] == 0x002020E0u, "despues, el clip 2 sin tocar: %06X", out[600]);
    /* velocidad */
    mj_nuevo(&p, "v"); mj_anade(&p, "/a.mp4", MJ_VIDEO, 10000);
    CHECK(mj_velocidad(&p, 0, 200) == 0 && mj_dur_clip(&p.c[0]) == 5000 && mj_total(&p) == 5000, "a 2x dura la mitad: %u", mj_total(&p));
    mj_momento(&p, 1000, &m); CHECK(m.ta == 2000, "a 2x, el segundo 1 es el 2 del archivo: %u", m.ta);
    CHECK(mj_velocidad(&p, 0, 50) == 0 && mj_total(&p) == 20000, "a 0,5x dura el doble");
    mj_momento(&p, 1000, &m); CHECK(m.ta == 500, "a 0,5x, el segundo 1 es el medio segundo del archivo: %u", m.ta);
    CHECK(mj_velocidad(&p, 0, 401) < 0 && mj_velocidad(&p, 0, 24) < 0, "fuera de rango");
    CHECK(mj_corta(&p, 0, 4000) == 0 && p.c[0].sal == 2000 && p.c[1].ent == 2000 && p.c[1].vel == 50 && mj_total(&p) == 20000, "cortar a 0,5x en el segundo 4 del montaje parte el archivo en el 2: %u %u", p.c[0].sal, p.c[1].ent);
    mj_nuevo(&p, "c"); mj_anade(&p, "/a.mp4", MJ_VIDEO, 10000); mj_recorta(&p, 0, 0, 500);
    CHECK(mj_velocidad(&p, 0, 400) < 0 && mj_velocidad(&p, 0, 200) == 0, "a 4x, 0,5 s se quedaria en menos de 0,2 s");
    mj_anade(&p, "/f.jpg", MJ_FOTO, 0); CHECK(mj_velocidad(&p, 1, 200) < 0 && mj_vel(&p.c[1]) == 100, "las fotos no tienen velocidad");
    /* sonido a otra velocidad: 1000 Hz a 2x suena a 2000 Hz; a 0,5x, a 500 Hz */
    mj_nuevo(&p, "s"); mj_anade(&p, "/a.mp4", MJ_VIDEO, 10000);
    static int16_t o[2 * 9600];
    mj_mezcla(&p, 48000, 9600, o, fuente, 0); { double a = goertzel(o, 9600, 1000), b = goertzel(o, 9600, 2000); CHECK(a > 9000 && b < 300, "a 1x: 1000 Hz (%.0f %.0f)", a, b); }
    mj_velocidad(&p, 0, 200); mj_mezcla(&p, 48000, 9600, o, fuente, 0); { double a = goertzel(o, 9600, 1000), b = goertzel(o, 9600, 2000); CHECK(b > 9000 && a < 300, "a 2x: 2000 Hz (%.0f %.0f)", a, b); }
    mj_velocidad(&p, 0, 50); mj_mezcla(&p, 48000, 9600, o, fuente, 0); { double a = goertzel(o, 9600, 500), b = goertzel(o, 9600, 1000); CHECK(a > 9000 && b < 300, "a 0,5x: 500 Hz (%.0f %.0f)", a, b); }
    { static int16_t o2[2 * 9600]; uint32_t h = 0; while (h < 9600) { uint32_t n = 1 + al() % 2000; if (n > 9600 - h) n = 9600 - h; mj_mezcla(&p, 48000 + h, n, o2 + 2 * h, fuente, 0); h += n; }
      CHECK(!memcmp(o, o2, sizeof o), "a otra velocidad, igual pidiendo a trozos"); }
    /* archivo */
    static char t1[65536], t2[65536]; static struct mj_proy q;
    mj_nuevo(&p, "a"); mj_anade(&p, "/a.mp4", MJ_VIDEO, 10000); mj_anade(&p, "/f.jpg", MJ_FOTO, 0);
    mj_filtro(&p, 0, MJ_F_CINE); mj_color(&p, 0, -20, 30, -100, 100, 40); mj_velocidad(&p, 0, 150); mj_color(&p, 1, 10, 0, 0, -5, 0);
    int n1 = mj_guarda(&p, t1, sizeof t1);
    CHECK(n1 > 0 && strstr(t1, "color cine 80 130 0 200 40") && strstr(t1, "velocidad 150") && strstr(t1, "color ninguno 110 100 100 95 0"), "se guarda:\n%s", t1);
    CHECK(mj_lee(&q, t1, (uint32_t)n1) == 0 && mj_guarda(&q, t2, sizeof t2) == n1 && !memcmp(t1, t2, (size_t)n1), "ida y vuelta");
    CHECK(q.c[0].brillo == -20 && q.c[0].satur == -100 && q.c[0].temp == 100 && q.c[0].vel == 150 && q.c[0].filtro == MJ_F_CINE, "lo leido");
    const char *malos[] = { "SOMA-MONTAJE 1\nclip v 0 5000 5000 corte 0 0 /a.mp4\ncolor raro 100 100 100 100 0\n", "SOMA-MONTAJE 1\nclip v 0 5000 5000 corte 0 0 /a.mp4\ncolor bn 201 100 100 100 0\n",
        "SOMA-MONTAJE 1\nclip v 0 5000 5000 corte 0 0 /a.mp4\ncolor bn 100 100 100 100 101\n", "SOMA-MONTAJE 1\nclip v 0 5000 5000 corte 0 0 /a.mp4\nvelocidad 401\n",
        "SOMA-MONTAJE 1\nclip f 0 4000 0 corte 0 1 /f.jpg\nvelocidad 200\n", "SOMA-MONTAJE 1\nclip v 0 300 5000 corte 0 0 /a.mp4\nvelocidad 400\n", "SOMA-MONTAJE 1\ncolor bn 1 1 1 1 1\n" };
    for (unsigned i = 0; i < sizeof malos / sizeof *malos; i++) CHECK(mj_lee(&q, malos[i], (uint32_t)strlen(malos[i])) < 0, "rechaza el malo %u", i);
    /* al azar */
    static uint32_t img[48 * 27], dst[48 * 27]; for (int i = 0; i < 48 * 27; i++) img[i] = al() & 0xFFFFFFu;
    struct mj_img im = { img, 48, 27, 48 };
    mj_nuevo(&p, "z");
    for (int it = 0; it < 4000; it++) {
        uint32_t op = al() % 8, i = p.n ? al() % p.n : 0;
        switch (op) {
        case 0: mj_anade(&p, al() & 1 ? "/a.mp4" : "/f.jpg", al() % 3 ? MJ_VIDEO : MJ_FOTO, 300 + al() % 20000); break;
        case 1: mj_borra(&p, i); break;
        case 2: mj_filtro(&p, i, (int)(al() % 10)); break;
        case 3: mj_color(&p, i, (int)(al() % 241) - 120, (int)(al() % 241) - 120, (int)(al() % 241) - 120, (int)(al() % 241) - 120, (int)(al() % 130)); break;
        case 4: mj_velocidad(&p, i, al() % 450); break;
        case 5: mj_corta(&p, i, al() % 20000); break;
        case 6: { uint32_t t = mj_total(&p) ? al() % mj_total(&p) : 0; mj_momento(&p, t, &m); mj_compone(&p, &m, &im, &im, dst, 48, 27); int16_t so[2 * 300]; mj_mezcla(&p, (uint64_t)t * 48u, 300, so, fuente, 0); break; }
        default: mj_transicion(&p, i, (int)(al() % 4), al() % 3000);
        }
        uint32_t suma = 0; for (uint32_t k = 0; k < p.n; k++) { suma += mj_dur_clip(&p.c[k]) - mj_solape(&p, k); CHECK(mj_dur_clip(&p.c[k]) >= MJ_MIN_MS, "clip demasiado corto (%u ms a %u %%)", mj_dur_clip(&p.c[k]), mj_vel(&p.c[k])); }
        CHECK(suma == mj_total(&p), "la duracion total cuadra");
        if (it % 100 == 0) { int a = mj_guarda(&p, t1, sizeof t1); if (a > 0) { int rl = mj_lee(&q, t1, (uint32_t)a); CHECK(rl == 0, "se lee lo guardado (%d)", it); if (rl && fallos < 3) printf("%s\n", t1); int b = mj_guarda(&q, t2, sizeof t2); CHECK(a == b && !memcmp(t1, t2, (size_t)a), "igual tras guardar y leer"); } }
    }
    printf("[montaje_627] %d comprobaciones, %d fallos\n", comprob, fallos);
    return fallos ? 1 : 0;
}
