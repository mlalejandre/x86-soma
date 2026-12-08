/* SOMA_639_PRES_PRO: PowerPoint con tablas, graficos (los cinco tipos), el patron (logo, pie y numero) y animaciones de entrada,
 * en el anfitrion (ASan): se escribe y se vuelve a leer y todo eso vuelve; 3000 mutaciones al azar no rompen el lector.
 * "escribe <salida.pptx>" deja el PPTX para python-pptx y LibreOffice (tests/prueba_pres_639.py); "lee <x.pptx>" imprime lo leido. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/apps/pres_pptx.h"
#include "../src/apps/hoja_fmt.h"

void *hj_alloc(uint32_t n) { return malloc(n ? n : 1); }
void *kmalloc(size_t n) { return malloc(n ? n : 1); }
void kfree(void *p) { free(p); }
uint64_t web_now_ms(void) { return 0; }
void web_yield(void) {}
void  hj_free(void *p) { free(p); }
static int fallos, comprob;
#define CHECK(c, ...) do { comprob++; if (!(c)) { fallos++; if (fallos < 40) { printf("  FALLO (linea %d): ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } } while (0)
static uint32_t rnd = 639; static uint32_t al(void) { rnd = rnd * 1103515245u + 12345u; return rnd >> 8; }
static const uint8_t PNG[] = { 0x89, 'P', 'N', 'G', 13, 10, 26, 10, 1, 2, 3, 4, 5 };
static const uint8_t *archivo(void *u, const char *ruta, uint32_t *n, char ext[8], uint32_t *w, uint32_t *h)
{ (void)u; if (strcmp(ruta, "/logo.png")) return 0; *n = sizeof PNG; strcpy(ext, "png"); *w = 200; *h = 100; return PNG; }
static const struct pr_pptx_fuente F = { 0, archivo, 0 };

static void construye(struct pr_pres *p)
{
    pr_nueva(p, "Informe con datos", 6, 0);
    pr_texto(p, 0, 0, "Informe trimestral");
    strcpy(p->pie, "Empresa & Cia"); p->pie_num = 1; strcpy(p->logo, "/logo.png");
    int a = pr_diapo_anade(p, 0, PR_D_SOLO_TITULO); pr_texto(p, a, 0, "Regiones");
    int t = pr_elem_anade(p, a, PR_E_TABLA);
    strcpy(p->d[a].e[t].texto, "Regi\xc3\xb3n\tVentas\tCrecimiento\nNorte\t1.250\t+12 %\nSur\t980\t+8 %\nEste & Oeste\t2.190\t-3 %");
    p->d[a].e[t].forma = PR_TB_CABECERA | PR_TB_BANDAS | PR_TB_COL1; p->d[a].e[t].relleno = 0x0B3B8C;
    p->d[a].e[t].anim = PR_AN_FUNDIDO; p->d[a].e[t].anim_orden = 1;
    for (int g = 0; g < PR_G_N; g++) {
        int d = pr_diapo_anade(p, (int)p->n - 1, PR_D_SOLO_TITULO); pr_texto(p, d, 0, pr_titulo_grafico(g));
        int e = pr_elem_anade(p, d, PR_E_GRAFICO); p->d[d].e[e].forma = (uint8_t)g;
        if (g >= PR_G_TARTA) strcpy(p->d[d].e[e].texto, "\tCuota\nA\t40\nB\t35,5\nC\t24,5");
        else strcpy(p->d[d].e[e].texto, "\tVentas\tCostes\nEne\t12\t8\nFeb\t18,25\t11\nMar\t-3\t9");
        if (g == PR_G_COLUMNAS) p->d[d].e[e].flags = PR_NUMERADA;
        p->d[d].e[e].anim = (uint8_t)(1 + g % 4); p->d[d].e[e].anim_orden = 2;
        int x = pr_elem_anade(p, d, PR_E_TEXTO); strcpy(p->d[d].e[x].texto, "Nota"); p->d[d].e[x].anim = PR_AN_SUBE; p->d[d].e[x].anim_orden = 1;
    }
}
static const struct pr_elem *de_tipo(const struct pr_diapo *d, int tipo) { for (int k = 0; k < d->nelem; k++) if (d->e[k].tipo == tipo) return &d->e[k]; return 0; }
static int mismos_numeros(const char *a, const char *b)                /* las celdas: iguales, o el mismo numero */
{
    int fa, ca, fb, cb; pr_celdas(a, &fa, &ca); pr_celdas(b, &fb, &cb); if (fa != fb || ca != cb) return 0;
    for (int f = 0; f < fa; f++) for (int c = 0; c < ca; c++) {
        char x[128], y[128]; pr_celda(a, f, c, x, sizeof x); pr_celda(b, f, c, y, sizeof y);
        int64_t u, v; if (strcmp(x, y) && !(pr_num(x, &u) && pr_num(y, &v) && u == v)) { printf("    [%s] != [%s]\n", x, y); return 0; }
    }
    return 1;
}
int main(int argc, char **argv)
{
    static struct pr_pres p, q; static struct pr_medios m; int av; char err[160];
    construye(&p);
    uint32_t n; uint8_t *z = pr_escribe_pptx(&p, &F, &n);
    if (argc == 3 && !strcmp(argv[1], "escribe")) { if (!z) return 1; FILE *f = fopen(argv[2], "wb"); fwrite(z, 1, n, f); fclose(f); free(z); return 0; }
    if (argc == 3 && !strcmp(argv[1], "lee")) {
        FILE *f = fopen(argv[2], "rb"); if (!f) return 2; static uint8_t b[64 << 20]; uint32_t nn = (uint32_t)fread(b, 1, sizeof b, f); fclose(f);
        if (pr_lee_pptx(&q, b, nn, &m, &av, err, sizeof err)) { printf("ERROR %s\n", err); return 1; }
        static char t[1 << 20]; pr_guarda(&q, t, sizeof t); printf("%s", t); printf("MEDIOS %d AVISOS %d\n", m.n, av); pr_medios_suelta(&m); return 0;
    }
    CHECK(z && n > 1000, "se escribe (%u bytes)", n);
    int r = pr_lee_pptx(&q, z, n, &m, &av, err, sizeof err);
    CHECK(r == 0 && q.n == p.n, "se lee: %d diapositivas (%s)", q.n, err);
    printf("  avisos %d, medios %d\n", av, m.n);
    CHECK(av == 0, "sin avisos (%d)", av);
    CHECK(!strcmp(q.pie, "Empresa & Cia") && q.pie_num == 1 && !strncmp(q.logo, "pptx:", 5), "el patron vuelve: pie [%s], numero %d, logo [%s]", q.pie, q.pie_num, q.logo);
    CHECK(m.n == 1, "el logo una vez (%d medios)", m.n);
    for (uint32_t i = 1; i < q.n; i++) for (int k = 0; k < q.d[i].nelem; k++) CHECK(q.d[i].e[k].tipo != PR_E_IMAGEN && strcmp(q.d[i].e[k].texto, "Empresa & Cia"), "el patron no se queda como elementos (diapo %u)", i + 1);
    const struct pr_elem *ta = de_tipo(&p.d[1], PR_E_TABLA), *tb = de_tipo(&q.d[1], PR_E_TABLA);
    CHECK(tb && !strcmp(tb->texto, ta->texto), "la tabla igual:\n%s\n--\n%s", ta->texto, tb ? tb->texto : "(nada)");
    CHECK(tb && tb->forma == ta->forma && tb->relleno == 0x0B3B8C, "su estilo y la cabecera (%d %06x)", tb ? tb->forma : -1, tb ? tb->relleno : 0);
    CHECK(tb && abs(tb->x - ta->x) <= 1 && abs(tb->y - ta->y) <= 1 && abs(tb->w - ta->w) <= 4 && abs(tb->h - ta->h) <= 4, "en su sitio");
    CHECK(tb && tb->anim == PR_AN_FUNDIDO && tb->anim_orden == 1, "con su animacion (%d %d)", tb ? tb->anim : -1, tb ? tb->anim_orden : -1);
    for (int g = 0; g < PR_G_N; g++) {
        const struct pr_elem *ga = de_tipo(&p.d[2 + g], PR_E_GRAFICO), *gb = de_tipo(&q.d[2 + g], PR_E_GRAFICO);
        CHECK(gb && gb->forma == g, "grafico %s: el tipo (%d)", pr_nombre_grafico(g), gb ? gb->forma : -1);
        CHECK(gb && mismos_numeros(ga->texto, gb->texto), "grafico %s: los datos", pr_nombre_grafico(g));
        CHECK(gb && (gb->flags & PR_NUMERADA) == (ga->flags & PR_NUMERADA), "grafico %s: los valores visibles", pr_nombre_grafico(g));
        CHECK(gb && gb->anim == ga->anim && gb->anim_orden == 2, "grafico %s: animacion %d/%d", pr_nombre_grafico(g), gb ? gb->anim : -1, gb ? gb->anim_orden : -1);
        const struct pr_elem *nt = 0; for (int k = 0; k < q.d[2 + g].nelem; k++) if (!strcmp(q.d[2 + g].e[k].texto, "Nota")) nt = &q.d[2 + g].e[k];
        CHECK(nt && nt->anim == PR_AN_SUBE && nt->anim_orden == 1, "el texto anima antes (%d %d)", nt ? nt->anim : -1, nt ? nt->anim_orden : -1);
    }
    pr_medios_suelta(&m);
    /* ---- mutaciones al azar */
    static uint8_t mu[1 << 20]; int leidos = 0;
    for (int it = 0; it < 3000 && z; it++) {
        memcpy(mu, z, n); int k = 1 + (int)(al() % 8); for (int j = 0; j < k; j++) mu[al() % n] ^= (uint8_t)(1 + al() % 255);
        if (pr_lee_pptx(&q, mu, n, &m, &av, err, sizeof err) == 0) { leidos++; static char t[1 << 20]; int nt = pr_guarda(&q, t, sizeof t); static struct pr_pres q2; CHECK(nt > 0 && pr_lee(&q2, t, (uint32_t)nt) == 0, "mutado %d: lo leido es valido", it); }
        pr_medios_suelta(&m);
    }
    printf("  mutaciones leidas: %d de 3000\n", leidos);
    free(z);
    printf("[pres_639_pptx] %d comprobaciones, %d fallos\n", comprob, fallos);
    return fallos ? 1 : 0;
}
