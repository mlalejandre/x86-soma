/* SOMA_635_PRES_PPTX: PowerPoint en el anfitrion (con ASan). Modo 1 (sin argumentos): una presentacion de SOMA con todo
 * (temas, disenos, vinetas con niveles, numeracion, formas, imagen, linea, transiciones, notas, oculta, 4:3) se escribe a PPTX y
 * se vuelve a leer: lo esencial vuelve igual. Ademas, 2000 mutaciones al azar del PPTX no rompen el lector.
 * Modo 2: "escribe <salida.pptx>" deja el PPTX para que lo abran python-pptx y LibreOffice (tests/prueba_pres_635.py).
 * Modo 3: "lee <entrada.pptx>" imprime lo leido (para comprobar PPTX hechos por otros). */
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
static uint32_t rnd = 635; static uint32_t al(void) { rnd = rnd * 1103515245u + 12345u; return rnd >> 8; }

/* una imagen PNG de 4x2 para meter: la de verdad la lee el nucleo; aqui basta con unos bytes y su tamano */
static const uint8_t PNG[] = { 0x89, 'P', 'N', 'G', 13, 10, 26, 10, 1, 2, 3, 4, 5 };
static const uint8_t *archivo(void *u, const char *ruta, uint32_t *n, char ext[8], uint32_t *w, uint32_t *h)
{ (void)u; if (strcmp(ruta, "/foto.png")) return 0; *n = sizeof PNG; strcpy(ext, "png"); *w = 400; *h = 200; return PNG; }
static const struct pr_pptx_fuente F = { 0, archivo, 0 };

static void construye(struct pr_pres *p, int ancho43)
{
    pr_nueva(p, "Prueba & \"PPTX\" <de SOMA>", 4, ancho43);
    pr_texto(p, 0, 0, "El t\xc3\xadtulo"); pr_texto(p, 0, 1, "Subt\xc3\xadtulo");
    int a = pr_diapo_anade(p, 0, PR_D_TITULO_TEXTO);
    pr_texto(p, a, 0, "Lista"); pr_texto(p, a, 1, "uno\n\tdos\n\t\ttres\ncuatro");
    strcpy(p->d[a].notas, "Hablar despacio\nY sonreir"); p->d[a].trans = PR_T_EMPUJA; p->d[a].trans_ms = 900;
    int b = pr_diapo_anade(p, a, PR_D_BLANCO);
    int e = pr_elem_anade(p, b, PR_E_FORMA); p->d[b].e[e].forma = PR_F_ELIPSE; p->d[b].e[e].relleno = 0x22C55E; strcpy(p->d[b].e[e].texto, "Dentro");
    e = pr_elem_anade(p, b, PR_E_FORMA); p->d[b].e[e].forma = PR_F_ESTRELLA; p->d[b].e[e].relleno = PR_C(PR_CT_ACENTO); p->d[b].e[e].opacidad = 50; p->d[b].e[e].x = 100;
    e = pr_elem_anade(p, b, PR_E_IMAGEN); strcpy(p->d[b].e[e].ruta, "/foto.png"); p->d[b].e[e].x = 1000; p->d[b].e[e].y = 100; p->d[b].e[e].w = 400; p->d[b].e[e].h = 400;
    e = pr_elem_anade(p, b, PR_E_FORMA); p->d[b].e[e].forma = PR_F_LINEA; p->d[b].e[e].x = 100; p->d[b].e[e].y = 900; p->d[b].e[e].w = 800; p->d[b].e[e].h = 0; p->d[b].e[e].borde = 0xFF0000; p->d[b].e[e].grosor = 8;
    e = pr_elem_anade(p, b, PR_E_TEXTO); strcpy(p->d[b].e[e].texto, "Numerado\nOtro"); p->d[b].e[e].flags = PR_NUMERADA | PR_NEGRITA | PR_CURSIVA; p->d[b].e[e].alin = PR_A_DER; p->d[b].e[e].valin = PR_V_ABAJO; p->d[b].e[e].familia = PR_FAM_SERIF; p->d[b].e[e].tam = 50;
    p->d[b].fondo = 0x123456; p->d[b].trans = PR_T_FUNDIDO; p->d[b].oculta = 1;
    int c = pr_diapo_anade(p, b, PR_D_DOS_COLUMNAS); pr_texto(p, c, 0, "Dos"); pr_texto(p, c, 1, "izq"); pr_texto(p, c, 2, "der");
}
static const struct pr_elem *busca(const struct pr_diapo *d, const char *t) { for (int k = 0; k < d->nelem; k++) if (!strcmp(d->e[k].texto, t)) return &d->e[k]; return 0; }
int main(int argc, char **argv)
{
    static struct pr_pres p, q; static struct pr_medios m; int av; char err[160];
    if (argc == 3 && !strcmp(argv[1], "escribe")) {
        construye(&p, 0); uint32_t n; uint8_t *z = pr_escribe_pptx(&p, &F, &n); if (!z) return 1;
        FILE *f = fopen(argv[2], "wb"); fwrite(z, 1, n, f); fclose(f); free(z); return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "lee")) {
        FILE *f = fopen(argv[2], "rb"); if (!f) return 2; static uint8_t b[64 << 20]; uint32_t n = (uint32_t)fread(b, 1, sizeof b, f); fclose(f);
        int r = pr_lee_pptx(&q, b, n, &m, &av, err, sizeof err);
        if (r) { printf("ERROR %s\n", err); return 1; }
        static char t[1 << 20]; int k = pr_guarda(&q, t, sizeof t); printf("%s", t); printf("MEDIOS %d AVISOS %d\n", m.n, av);
        for (int i = 0; i < m.n; i++) printf("MEDIO %d %s %u\n", i, m.m[i].ext, m.m[i].n);
        pr_medios_suelta(&m); (void)k; return 0;
    }
    for (int formato = 0; formato < 2; formato++) {
        construye(&p, formato);
        uint32_t n; uint8_t *z = pr_escribe_pptx(&p, &F, &n);
        CHECK(z && n > 2000 && z[0] == 'P' && z[1] == 'K', "PPTX escrito (%u bytes)", n);
        if (!z) continue;
        int r = pr_lee_pptx(&q, z, n, &m, &av, err, sizeof err);
        CHECK(r == 0, "se vuelve a leer: %s", err);
        CHECK(q.n == p.n && q.ancho43 == formato, "diapositivas %d y formato %d", q.n, q.ancho43);
        CHECK(!strcmp(q.nombre, p.nombre), "el nombre: %s", q.nombre);
        CHECK(m.n == 1 && m.m[0].n == sizeof PNG && !memcmp(m.m[0].d, PNG, sizeof PNG) && !strcmp(m.m[0].ext, "png"), "la imagen vuelve (%d)", m.n);
        if (r == 0 && q.n == 4) {
            const struct pr_elem *e = busca(&q.d[0], "El t\xc3\xadtulo"); CHECK(e && e->papel == PR_P_TITULO && e->tam == 96 && (e->flags & PR_NEGRITA), "titulo de la portada");
            e = busca(&q.d[1], "uno\n\tdos\n\t\ttres\ncuatro"); CHECK(e && (e->flags & PR_VINETAS) && e->papel == PR_P_CUERPO, "vinetas con niveles");
            CHECK(!strcmp(q.d[1].notas, "Hablar despacio\nY sonreir"), "las notas: %s", q.d[1].notas);
            CHECK(q.d[1].trans == PR_T_EMPUJA, "la transicion");
            CHECK(q.d[2].oculta && q.d[2].fondo == 0x123456 && q.d[2].trans == PR_T_FUNDIDO, "oculta, fondo y fundido");
            e = busca(&q.d[2], "Dentro"); CHECK(e && e->tipo == PR_E_FORMA && e->forma == PR_F_ELIPSE && e->relleno == 0x22C55E, "elipse con texto");
            e = busca(&q.d[2], "Numerado\nOtro"); CHECK(e && (e->flags & PR_NUMERADA) && (e->flags & PR_NEGRITA) && (e->flags & PR_CURSIVA) && e->alin == PR_A_DER && e->valin == PR_V_ABAJO && e->familia == PR_FAM_SERIF && e->tam == 50, "numerado, negrita, cursiva, derecha, abajo, serif, 50");
            int est = 0, img = 0, lin = 0;
            for (int k = 0; k < q.d[2].nelem; k++) { const struct pr_elem *x = &q.d[2].e[k];
                if (x->forma == PR_F_ESTRELLA && x->opacidad == 50 && x->x == 100) est = 1;
                if (x->tipo == PR_E_IMAGEN && !strcmp(x->ruta, "pptx:0") && x->x == 1000 && x->w == 400) img = 1;
                if (x->forma == PR_F_LINEA && x->borde == 0xFF0000 && x->grosor == 8 && x->w == 800) lin = 1; }
            CHECK(est && img && lin, "estrella al 50 %% (%d), imagen en su sitio (%d), linea roja de 8 (%d)", est, img, lin);
            CHECK(busca(&q.d[3], "izq") && busca(&q.d[3], "der"), "dos columnas");
            for (uint32_t i = 0; i < p.n; i++) for (int k = 0; k < p.d[i].nelem; k++) {     /* todo en su sitio (+-1 por redondeo) */
                const struct pr_elem *a = &p.d[i].e[k]; if (!a->texto[0] && a->tipo == PR_E_TEXTO) continue;
                const struct pr_elem *b2 = a->texto[0] ? busca(&q.d[i], a->texto) : 0; if (!b2) continue;
                CHECK(abs(a->x - b2->x) <= 1 && abs(a->y - b2->y) <= 1 && abs(a->w - b2->w) <= 1 && abs(a->h - b2->h) <= 1, "sitio de \"%s\": %d,%d %dx%d -> %d,%d %dx%d", a->texto, a->x, a->y, a->w, a->h, b2->x, b2->y, b2->w, b2->h);
            }
        }
        pr_medios_suelta(&m);
        for (int it = 0; it < 1000; it++) {                                  /* mutaciones: nada se rompe */
            uint8_t *y = (uint8_t *)malloc(n); memcpy(y, z, n);
            for (int k = 0; k < 1 + (int)(al() % 8); k++) y[al() % n] = (uint8_t)al();
            r = pr_lee_pptx(&q, y, n, &m, &av, err, sizeof err);
            if (r == 0) { static char t[1 << 20]; int k2 = pr_guarda(&q, t, sizeof t); static struct pr_pres w; int okv = k2 > 0 && pr_lee(&w, t, (uint32_t)k2) == 0; if (!okv && getenv("VUELCA")) { FILE *g = fopen("/tmp/t635/malo.txt", "wb"); fwrite(t, 1, k2 > 0 ? k2 : 0, g); fclose(g); } CHECK(okv, "mutacion %d: lo leido es valido (%d)", it, k2); }
            pr_medios_suelta(&m); free(y);
        }
        free(z);
    }
    CHECK(pr_lee_pptx(&q, (const uint8_t *)"hola", 4, &m, &av, err, sizeof err) != 0, "no es un PPTX");
    printf("[pres_635] %d comprobaciones, %d fallos\n", comprob, fallos);
    return fallos ? 1 : 0;
}
