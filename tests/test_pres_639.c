/* SOMA_639_PRES_PRO: tablas, graficos, el patron (logo, pie y numero) y alinear, en el anfitrion (ASan): celdas (leer, poner,
 * anadir y quitar filas y columnas), numeros a la espanola, el archivo (ida y vuelta), el dibujo (colores donde tocan) y al azar. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/apps/pres_core.h"
#include "../src/apps/pres_ia_core.h"

static int fallos, comprob;
#define CHECK(c, ...) do { comprob++; if (!(c)) { fallos++; if (fallos < 40) { printf("  FALLO (linea %d): ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } } while (0)
static uint32_t rnd = 639; static uint32_t al(void) { rnd = rnd * 1103515245u + 12345u; return rnd >> 8; }
static int ancho(void *u, const char *s, uint32_t n, int px, int fl) { (void)u; (void)fl; int w = 0; for (uint32_t i = 0; i < n; i++) if (((unsigned char)s[i] & 0xC0) != 0x80) w += px / 2; return w; }
static int ntextos; static char ultimo[256];
static void pinta_txt(void *u, uint32_t *buf, int W, int H, int x, int y, const char *s, uint32_t n, int px, uint32_t rgb, int fl, int alpha)
{
    (void)u; (void)fl; (void)alpha; ntextos++; uint32_t k = n < 255 ? n : 255; memcpy(ultimo, s, k); ultimo[k] = 0;
    int w = ancho(0, s, n, px, 0);
    for (int yy = y - px * 7 / 10; yy < y; yy++) for (int xx = x; xx < x + w; xx++) if (yy >= 0 && yy < H && xx >= 0 && xx < W) buf[yy * W + xx] = rgb;
}
static int asc(void *u, int px) { (void)u; return px * 8 / 10; }
static uint32_t logo_px[40 * 20];
static const uint32_t *img(void *u, const char *ruta, uint32_t *w, uint32_t *h) { (void)u; if (strcmp(ruta, "/logo.png")) return 0; *w = 40; *h = 20; return logo_px; }
static const struct pr_lienzo LZ = { 0, ancho, pinta_txt, asc, img };
static uint32_t buf[960 * 540];
static int cerca(uint32_t a, uint32_t b) { for (int s = 0; s < 24; s += 8) { int d = (int)((a >> s) & 255) - (int)((b >> s) & 255); if (d < -40 || d > 40) return 0; } return 1; }
static int cuenta_color(int x0, int y0, int x1, int y1, uint32_t c) { int n = 0; for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) if (cerca(buf[y * 960 + x], c)) n++; return n; }

int main(void)
{
    static struct pr_pres p, q; static char t1[1 << 20], t2[1 << 20];
    char c[64]; int f, k;
    /* ---- celdas */
    char t[PR_TEXTO]; strcpy(t, "A\tB\tC\n1\t2\n3\t4\t5");
    CHECK(pr_celdas(t, &f, &k) == 3 && f == 3 && k == 3, "3x3 (%d %d)", f, k);
    pr_celda(t, 1, 1, c, sizeof c); CHECK(!strcmp(c, "2"), "celda 1,1 [%s]", c);
    pr_celda(t, 1, 2, c, sizeof c); CHECK(!strcmp(c, ""), "celda que falta: vacia");
    CHECK(pr_pon_celda(t, sizeof t, 1, 2, "x\ty") == 0 && !strcmp(t, "A\tB\tC\n1\t2\tx y\n3\t4\t5"), "poner (sin tabuladores dentro) [%s]", t);
    CHECK(pr_pon_celda(t, sizeof t, 4, 0, "Z") == 0 && pr_celdas(t, &f, &k) == 5 && !strcmp(t + strlen(t) - 4, "\nZ\t\t"), "poner mas alla: crece [%s]", t);
    pr_celda(t, 4, 0, c, sizeof c); CHECK(!strcmp(c, "Z"), "la nueva [%s]", c);
    strcpy(t, "A\tB\n1\t2");
    CHECK(pr_tabla_cambia(t, sizeof t, PR_TC_FILA_MAS, 0) == 0 && !strcmp(t, "A\tB\n\t\n1\t2"), "fila detras de la 0 [%s]", t);
    CHECK(pr_tabla_cambia(t, sizeof t, PR_TC_FILA_MENOS, 1) == 0 && !strcmp(t, "A\tB\n1\t2"), "quitar fila 1 [%s]", t);
    CHECK(pr_tabla_cambia(t, sizeof t, PR_TC_COL_MAS, 1) == 0 && !strcmp(t, "A\tB\t\n1\t2\t"), "columna al final [%s]", t);
    CHECK(pr_tabla_cambia(t, sizeof t, PR_TC_COL_MENOS, 0) == 0 && !strcmp(t, "B\t\n2\t"), "quitar la primera [%s]", t);
    strcpy(t, "a"); for (int i = 0; i < 30; i++) pr_tabla_cambia(t, sizeof t, PR_TC_FILA_MAS, 0);
    CHECK(pr_celdas(t, &f, &k) == PR_TAB_FIL, "como mucho %d filas (%d)", PR_TAB_FIL, f);
    for (int i = 0; i < 30; i++) pr_tabla_cambia(t, sizeof t, PR_TC_COL_MAS, 0);
    pr_celdas(t, &f, &k); CHECK(k == PR_TAB_COL, "como mucho %d columnas (%d)", PR_TAB_COL, k);
    CHECK(pr_tabla_cambia(t, sizeof t, PR_TC_FILA_MENOS, 99) < 0 && pr_tabla_cambia(t, sizeof t, 9, 0) < 0, "lo que no se puede");
    { char ch[24]; memset(ch, 'x', 23); ch[23] = 0; strcpy(t, "a\tb"); int r = pr_pon_celda(t, 20, 0, 0, ch); CHECK(r < 0 && !strcmp(t, "a\tb"), "no cabe: sin cambios"); }
    /* ---- numeros */
    int64_t v;
    CHECK(pr_num("12", &v) && v == 1200, "12"); CHECK(pr_num("1.234,5", &v) && v == 123450, "1.234,5 (%lld)", (long long)v);
    CHECK(pr_num("1234.5", &v) && v == 123450, "1234.5"); CHECK(pr_num("1.234", &v) && v == 123400, "1.234 = mil doscientos");
    CHECK(pr_num("-3,25", &v) && v == -325, "-3,25"); CHECK(pr_num("45 %", &v) && v == 4500, "45 por ciento"); CHECK(pr_num("12 \xe2\x82\xac", &v) && v == 1200, "12 euros");
    CHECK(!pr_num("hola", &v) && !pr_num("", &v) && !pr_num("1,2,3", &v), "no son numeros");
    pr_num_txt(123450, c, sizeof c); CHECK(!strcmp(c, "1234,5"), "1234,5 [%s]", c);
    pr_num_txt(1234567800, c, sizeof c); CHECK(!strcmp(c, "12.345.678"), "miles [%s]", c);
    pr_num_txt(-5, c, sizeof c); CHECK(!strcmp(c, "-0,05"), "[%s]", c);
    pr_num_txt(0, c, sizeof c); CHECK(!strcmp(c, "0"), "cero [%s]", c);
    /* ---- elementos nuevos, archivo y patron */
    pr_nueva(&p, "Datos", 1, 0);
    int d1 = pr_diapo_anade(&p, 0, PR_D_SOLO_TITULO), d2 = pr_diapo_anade(&p, d1, PR_D_SOLO_TITULO);
    int et = pr_elem_anade(&p, d1, PR_E_TABLA), eg = pr_elem_anade(&p, d2, PR_E_GRAFICO);
    CHECK(et >= 0 && eg >= 0 && p.d[d1].e[et].forma == (PR_TB_CABECERA | PR_TB_BANDAS) && pr_celdas(p.d[d1].e[et].texto, &f, &k) == 4 && k == 3, "tabla nueva 4x3");
    CHECK(pr_celdas(p.d[d2].e[eg].texto, &f, &k) == 5 && k == 3, "grafico nuevo: 4 meses, 2 series");
    strcpy(p.pie, "Empresa \\ pie"); p.pie_num = 1; strcpy(p.logo, "/logo.png");
    int eg2 = pr_elem_anade(&p, d2, PR_E_GRAFICO); p.d[d2].e[eg2].forma = PR_G_ANILLO; p.d[d2].e[eg2].flags = PR_NUMERADA;
    int n1 = pr_guarda(&p, t1, sizeof t1); CHECK(n1 > 0 && strstr(t1, "elem tabla 0 ") && strstr(t1, " e3 ") && strstr(t1, " anillo ") && strstr(t1, "pienum 1\n") && strstr(t1, "logo /logo.png\n"), "se guarda");
    CHECK(pr_lee(&q, t1, (uint32_t)n1) == 0, "se lee");
    int n2 = pr_guarda(&q, t2, sizeof t2); CHECK(n2 == n1 && !memcmp(t1, t2, (size_t)n1), "ida y vuelta identica");
    CHECK(!strcmp(q.pie, "Empresa \\ pie") && q.pie_num == 1 && q.d[d2].e[eg2].forma == PR_G_ANILLO && !strcmp(q.d[d1].e[et].texto, p.d[d1].e[et].texto), "lo mismo");
    { char m[4096]; strcpy(m, t1); char *x = strstr(m, " e3 "); x[2] = '9'; CHECK(pr_lee(&q, m, (uint32_t)strlen(m)) < 0, "estilo de tabla malo: no"); }
    { char m[4096]; strcpy(m, t1); char *x = strstr(m, " anillo "); memcpy(x, " xnillo ", 8); CHECK(pr_lee(&q, m, (uint32_t)strlen(m)) < 0, "tipo de grafico malo: no"); }
    { char m[128]; strcpy(m, "SOMA-PRES 1\nnombre x\ntema 0\nformato 16:9\ndiapo portada corte 0 - 0\n"); CHECK(pr_lee(&q, m, (uint32_t)strlen(m)) == 0 && !q.pie[0] && !q.pie_num, "los archivos de antes valen"); }
    /* ---- alinear */
    struct pr_elem *e = &p.d[d1].e[et];
    CHECK(pr_elem_alinea(&p, d1, et, PR_AL_CENTRO) == 0 && e->x == (1920 - e->w) / 2, "centrar");
    CHECK(pr_elem_alinea(&p, d1, et, PR_AL_ABAJO) == 0 && e->y + e->h == PR_ALTO - 70, "abajo");
    CHECK(pr_elem_alinea(&p, d1, et, PR_AL_DER) == 0 && e->x + e->w == 1920 - 120, "derecha");
    CHECK(pr_elem_alinea(&p, d1, et, 9) < 0 && pr_elem_alinea(&p, d1, 99, 0) < 0, "malo: no");
    pr_elem_alinea(&p, d1, et, PR_AL_CENTRO); pr_elem_alinea(&p, d1, et, PR_AL_MEDIO);
    /* ---- dibujo: la cabecera de la tabla del color del acento (Claro: 2563EB) y las columnas del grafico */
    for (int i = 0; i < 40 * 20; i++) logo_px[i] = 0x00FF00;
    pr_pinta(&p, d1, buf, 960, 540, &LZ, 0, 0);
    int tx = e->x / 2, ty = e->y / 2, tw = e->w / 2, th = e->h / 2;
    CHECK(cuenta_color(tx + 4, ty + 4, tx + tw - 4, ty + th / 4 - 4, 0x2563EB) > tw * th / 4 / 2, "cabecera azul");
    CHECK(cuenta_color(0, 500, 200, 540, 0x00FF00) > 100, "el logo, abajo a la izquierda");
    ntextos = 0; pr_pinta(&p, 0, buf, 960, 540, &LZ, 0, 0); int sin = cuenta_color(0, 500, 200, 540, 0x00FF00);
    CHECK(sin == 0, "en la portada no hay patron (%d)", sin);
    pr_pinta(&p, d2, buf, 960, 540, &LZ, 0, 0);
    const struct pr_elem *g = &p.d[d2].e[eg];
    CHECK(cuenta_color(g->x / 2, g->y / 2, (g->x + g->w) / 2, (g->y + g->h) / 2, 0x2563EB) > 400 && cuenta_color(g->x / 2, g->y / 2, (g->x + g->w) / 2, (g->y + g->h) / 2, 0x10B981) > 300, "columnas de las dos series");
    p.d[d2].e[eg].forma = PR_G_TARTA; memset(buf, 0, sizeof buf); pr_pinta(&p, d2, buf, 960, 540, &LZ, 0, 0);
    CHECK(cuenta_color(g->x / 2, g->y / 2, (g->x + g->w) / 2, (g->y + g->h) / 2, 0x2563EB) > 1500, "tarta");
    p.d[d2].e[eg].forma = PR_G_BARRAS; pr_pinta(&p, d2, buf, 960, 540, &LZ, 0, 0);
    p.d[d2].e[eg].forma = PR_G_LINEAS; p.d[d2].e[eg].flags = PR_NUMERADA; pr_pinta(&p, d2, buf, 960, 540, &LZ, 0, 0);
    CHECK(cuenta_color(g->x / 2, g->y / 2, (g->x + g->w) / 2, (g->y + g->h) / 2, 0x10B981) > 100, "lineas");
    /* negativos y vacios */
    strcpy(p.d[d2].e[eg].texto, "\tA\nx\t-5\ny\t\nz\t3"); p.d[d2].e[eg].forma = PR_G_COLUMNAS; pr_pinta(&p, d2, buf, 960, 540, &LZ, 0, 0);
    strcpy(p.d[d2].e[eg].texto, "\tA\nx\t0\ny\t0"); p.d[d2].e[eg].forma = PR_G_TARTA; pr_pinta(&p, d2, buf, 960, 540, &LZ, 0, 0);
    strcpy(p.d[d2].e[eg].texto, ""); pr_pinta(&p, d2, buf, 960, 540, &LZ, 0, 0);
    CHECK(1, "graficos raros sin romper");
    /* ---- del guion (Markdown) a tablas y graficos */
    {
        static const char MD[] = "# Ventas 2026\nResumen\n\n## Por region\n| Region | Ventas | Cambio |\n|---|---:|---|\n| Norte | 1.250 | +12 % |\n| Sur | 980 | +8 % |\n\n"
                                 "## Por mes\n- Una idea antes\n```grafico lineas\n| | Ventas | Costes |\n| Ene | 12 | 8 |\n| Feb | 18 | 11 |\n```\n## Reparto\n```grafico tarta\nCategoria; Cuota\nA; 40\nB; 60\n```\n";
        struct pr_ia_pide qq; memset(&qq, 0, sizeof qq); qq.tema_visual = -1; static struct pr_pres o;
        CHECK(pr_ia_markdown(MD, &qq, &o) == 0, "el guion se lee");
        int nt = 0, ng = 0, tl = 0, tt = 0; const struct pr_elem *tab = 0, *lin = 0;
        for (uint32_t i = 0; i < o.n; i++) for (int k = 0; k < o.d[i].nelem; k++) { const struct pr_elem *x = &o.d[i].e[k];
            if (x->tipo == PR_E_TABLA) { nt++; tab = x; } if (x->tipo == PR_E_GRAFICO) { ng++; if (x->forma == PR_G_LINEAS) { tl = 1; lin = x; } if (x->forma == PR_G_TARTA) tt = 1; } }
        CHECK(nt == 1 && tab && !strcmp(tab->texto, "Region\tVentas\tCambio\nNorte\t1.250\t+12 %\nSur\t980\t+8 %"), "una tabla, sin la raya [%s]", tab ? tab->texto : "-");
        CHECK(ng == 2 && tl && tt && lin && !strcmp(lin->texto, "\tVentas\tCostes\nEne\t12\t8\nFeb\t18\t11"), "dos graficos: lineas y tarta [%s]", lin ? lin->texto : "-");
        int con_tabla_sola = 0; for (uint32_t i = 0; i < o.n; i++) { int t2 = pr_hueco(&o.d[i], PR_P_TITULO); if (t2 >= 0 && !strcmp(o.d[i].e[t2].texto, "Por region") && o.d[i].diseno == PR_D_SOLO_TITULO) con_tabla_sola = 1; }
        CHECK(con_tabla_sola, "la diapositiva de la tabla es solo titulo + tabla");
        int nn = pr_guarda(&o, t1, sizeof t1); CHECK(nn > 0 && pr_lee(&q, t1, (uint32_t)nn) == 0, "y se guarda");
    }
    /* ---- al azar: datos, tamanos y tipos cualquiera */
    for (int it = 0; it < 3000; it++) {
        struct pr_elem *x = &p.d[d2].e[eg];
        int L = (int)(al() % 200); for (int i = 0; i < L; i++) { uint32_t r = al() % 10; x->texto[i] = r < 2 ? '\t' : r < 3 ? '\n' : r < 6 ? (char)('0' + al() % 10) : r < 7 ? '-' : r < 8 ? ',' : (char)('a' + al() % 26); }
        x->texto[L] = 0;
        x->tipo = al() & 1 ? PR_E_TABLA : PR_E_GRAFICO; x->forma = (uint8_t)(al() % (x->tipo == PR_E_TABLA ? 8 : PR_G_N)); x->flags = (uint8_t)(al() & 31);
        x->x = (int16_t)((int)(al() % 2400) - 200); x->y = (int16_t)((int)(al() % 1400) - 200); x->w = (int16_t)(1 + al() % 2000); x->h = (int16_t)(al() % 1300); x->tam = (uint16_t)(6 + al() % 120);
        pr_pinta(&p, d2, buf, 960, 540, &LZ, it & 1 ? PR_MODO_EDITAR : 0, 0);
        int fi = (int)(al() % 20) - 2, co = (int)(al() % 10) - 1; pr_pon_celda(x->texto, PR_TEXTO, fi, co, "7,5");
        pr_tabla_cambia(x->texto, PR_TEXTO, (int)(al() % 4), (int)(al() % 20) - 2);
        int nn = pr_guarda(&p, t1, sizeof t1); CHECK(nn > 0 && pr_lee(&q, t1, (uint32_t)nn) == 0, "al azar: se guarda y se lee (%d)", it);
    }
    printf("[pres_639] %d comprobaciones, %d fallos\n", comprob, fallos);
    return fallos ? 1 : 0;
}
