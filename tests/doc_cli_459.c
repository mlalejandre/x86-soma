/* SOMA_459_NOTAS: herramienta de pruebas de las notas al pie en los archivos (SOMA-DOC 8, DOCX, ODT, Markdown, HTML, LaTeX).
 *   doc_cli_459 demo SALIDA.{sdoc,docx,odt,md,html,tex}   el ejemplo: un titulo y tres notas (una con negrita, un vinculo y dos
 *                                                          parrafos; otra en una lista; otra en una celda), un vinculo en el cuerpo
 *   doc_cli_459 lee ARCHIVO                        lo vuelca: estilo alineacion [tabla fila col] |texto con {marcas:...} y [^n]; detras,
 *                                                  cada nota ("N1 ...", sus parrafos igual)
 *   doc_cli_459 conv ARCHIVO SALIDA                lo lee y lo escribe en otro formato
 *   doc_cli_459 trozos ARCHIVO                     lo lee entero y cortado en cada sitio (para ASan) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "doc_fmt.h"

void *hj_alloc(uint32_t n) { return malloc(n ? n : 1); }
void hj_free(void *p) { free(p); }
void *kmalloc(size_t n) { return malloc(n ? n : 1); }
void kfree(void *p) { free(p); }
uint64_t web_now_ms(void) { return 0; }
void web_yield(void) { }

static uint8_t *lee(const char *r, uint32_t *n)
{
    FILE *f = fopen(r, "rb"); if (!f) return 0;
    fseek(f, 0, SEEK_END); long t = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc((size_t)t + 1); if (fread(b, 1, (size_t)t, f) != (size_t)t) { fclose(f); free(b); return 0; }
    fclose(f); b[t] = 0; *n = (uint32_t)t; return b;
}
static int graba(const char *r, const void *b, uint32_t n) { FILE *o = fopen(r, "wb"); if (!o) return 1; fwrite(b, 1, n, o); fclose(o); return 0; }
static int escribe(const struct dc_doc *d, const char *r)
{
    int f = dc_formato_nombre(r); uint8_t *b = 0; uint32_t n = 0;
    if (f == DCF_DOCX) b = dc_escribe_docx(d, "Prueba", &n);
    else if (f == DCF_ODT) b = dc_escribe_odt(d, "Prueba", &n);
    else if (f == DCF_HTML) b = dc_escribe_html(d, "Prueba de SOMA", &n);
    else if (f == DCF_TEX) {
        char base[256]; snprintf(base, sizeof base, "%s", r); char *pt = strrchr(base, '.'); if (pt) *pt = 0;
        const char *bn = strrchr(base, '/'); bn = bn ? bn + 1 : base;
        b = dc_escribe_latex(d, "Prueba de SOMA", bn, &n);
        for (uint32_t k = 0; k < d->nimg; k++) if (d->img[k].dat) {
            char ri[300]; snprintf(ri, sizeof ri, "%s-img%u.%s", base, k + 1, d->img[k].fmt == DCIM_PNG ? "png" : d->img[k].fmt == DCIM_GIF ? "gif" : "jpg");
            graba(ri, d->img[k].dat->b, d->img[k].dat->n);
        }
    }
    else { uint32_t c = dc_serializa_tam(d) * 3 + 64; b = malloc(c); n = f == DCF_MD ? dc_a_markdown(d, (char *)b, c) : dc_serializa(d, (char *)b, c); }
    if (!b || !n) return 1;
    int r2 = graba(r, b, n); free(b);
    return r2;
}
static void par(struct dc_doc *d, int estilo, int alin, const char *s) { struct dc_pos x = dc_fin(d); if (d->p[x.p].n || d->np > 1 || d->p[0].estilo) x = dc_parte(d, x); dc_inserta(d, x, s, (uint32_t)strlen(s), 0); d->p[x.p].estilo = (uint8_t)estilo; d->p[x.p].alin = (uint8_t)alin; }
static void con(struct dc_doc *d, const char *s, int campo, uint32_t v)   /* anade s al ultimo parrafo con ese campo */
{
    struct dc_pos a = dc_fin(d); dc_inserta(d, a, s, (uint32_t)strlen(s), 0); struct dc_pos b = dc_fin(d);
    if (campo < 0) dc_formato(d, a, b, (uint8_t)v, 1); else dc_pon(d, a, b, campo, v);
}
static const uint8_t PNG[] = {   /* 2x2 */
    0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x02,0x00,0x00,0x00,0x02,0x08,0x02,0x00,0x00,0x00,0xFD,0xD4,0x9A,
    0x73,0x00,0x00,0x00,0x13,0x49,0x44,0x41,0x54,0x78,0x9C,0x63,0xF8,0xCF,0xC0,0xC0,0xC0,0x00,0x21,0xFE,0xFF,0x67,0x00,0x00,0x1F,0xEF,0x04,0xFC,0x04,0x21,0x2B,0xA4,
    0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82 };
static int nota(struct dc_doc *d, const char *texto) { int k = dc_nota_nueva(d); if (k < 0) return -1; struct dc_pos z = { 0, 0 }; dc_inserta(d->nota[k], z, texto, (uint32_t)strlen(texto), 0); dc_inserta_nota(d, dc_fin(d), k, 0); return k; }
static void demo(struct dc_doc *d)
{
    dc_nuevo(d);
    par(d, DCE_T1, DCA_IZQ, "Notas al pie");
    par(d, DCE_NORMAL, DCA_IZQ, "La primera llamada");
    int k = nota(d, "Una nota con ");
    { struct dc_doc *z = d->nota[k]; struct dc_pos a = dc_fin(z); dc_inserta(z, a, "negrita", 7, 0); struct dc_pos b = dc_fin(z); dc_formato(z, a, b, DCF_B, 1);
      dc_inserta(z, b, " y un ", 6, 0); a = dc_fin(z); dc_inserta(z, a, "vinculo", 7, 0); b = dc_fin(z); dc_pon(z, a, b, DCC_ENL, dc_url_id("https://soma.example/n", 22));
      dc_inserta(z, b, ".", 1, 0); b = dc_fin(z); b = dc_parte(z, b); dc_inserta(z, b, "Segundo parrafo de la nota.", 27, 0); }
    con(d, " y la segunda", -1, 0);
    nota(d, "Nota & <dos> con caracteres # $ % _ ~ ^.");
    con(d, ". Un ", -1, 0); con(d, "enlace", DCC_ENL, dc_url_id("https://soma.example/c", 22)); con(d, " en el cuerpo.", -1, 0);
    par(d, DCE_VINETA, DCA_IZQ, "En una lista");
    { int k3 = nota(d, "Nota de la lista "); struct dc_doc *z = d->nota[k3]; int im = dc_img_nueva(z, PNG, sizeof PNG, 600, 600); dc_inserta_img(z, dc_fin(z), im, 0); }
    par(d, DCE_NORMAL, DCA_IZQ, "Fin");
}
static void vuelca(const struct dc_doc *d)
{
    for (uint32_t i = 0; i < d->np; i++) {
        const struct dc_par *p = &d->p[i];
        printf("%u %u", p->estilo, p->alin);
        if (p->tabla) printf(" [%u %u %u%s]", p->tabla, p->fila, p->col, dc_tabla_de(d, i) && (dc_tabla_de(d, i)->marcas & DCT_CAB) ? " cab" : "");
        if (p->pf.marcas & DCM_SALTO) printf(" salto");
        printf(" |");
        uint16_t va = 0;
        for (uint32_t o = 0; o <= p->n; o++) {
            uint16_t f = o < p->n ? p->f[o] : 0;
            const struct dc_atr *a = dc_atr_de(d, f), *b = dc_atr_de(d, va);
            int cambia = a->fl != b->fl || a->fuente != b->fuente || a->color != b->color || a->enl != b->enl || a->tam != b->tam || a->fondo != b->fondo;
            if (cambia) {
                if (b->fl || b->fuente || b->color || b->enl || b->tam || b->fondo) putchar('}');
                if (o < p->n && (a->fl || a->fuente || a->color || a->enl || a->tam || a->fondo)) {
                    printf("{");
                    if (a->fl) printf("f%u", a->fl);
                    if (a->fuente) printf("m%u", a->fuente);
                    if (a->color) printf("c%06X", a->color & 0xFFFFFF);
                    if (a->fondo) printf("r%06X", a->fondo & 0xFFFFFF);
                    if (a->tam) printf("t%u", a->tam);
                    if (a->enl) printf("<%s>", dc_url(a->enl));
                    printf(":");
                }
                va = f;
            }
            if (o >= p->n) break;
            int im = dc_img_en(p, o);
            if (im) { printf("[img %d bytes %ux%u]", (int)d->img[im - 1].dat->n, (unsigned)d->img[im - 1].ancho, (unsigned)d->img[im - 1].alto); o += 2; continue; }
            int nk = dc_nota_en(p, o);
            if (nk) { printf("[^%d]", dc_nota_orden(d, nk - 1)); o += 2; continue; }
            if (p->t[o] == '\t') printf("\\t"); else putchar(p->t[o]);
        }
        putchar('\n');
    }
    for (uint32_t n = 1; n <= dc_notas_hay(d); n++)
        for (uint32_t k = 0; k < d->nnota; k++) if (dc_nota_orden(d, (int)k) == (int)n) { printf("N%u\n", n); vuelca(d->nota[k]); }
}
int main(int argc, char **argv)
{
    struct dc_doc d; char err[200];
    if (argc == 3 && !strcmp(argv[1], "demo")) { demo(&d); int r = escribe(&d, argv[2]); dc_libera(&d); return r; }
    if (argc >= 3 && (!strcmp(argv[1], "lee") || !strcmp(argv[1], "conv") || !strcmp(argv[1], "trozos"))) {
        uint32_t n = 0; uint8_t *b = lee(argv[2], &n); if (!b) { fprintf(stderr, "no puedo leer %s\n", argv[2]); return 2; }
        int t = dc_formato_de(b, n, argv[2]); if (!t) { free(b); fprintf(stderr, "formato desconocido\n"); return 1; }
        if (!strcmp(argv[1], "trozos")) {
            for (uint32_t k = 0; k <= n; k += (n > 4000 ? 7 : 1)) { uint8_t *c = malloc(k + 1); memcpy(c, b, k); if (dc_lee_archivo(&d, c, k, t, err, sizeof err) == 0 && !dc_tablas_ok(&d)) { printf("tablas mal en %u\n", k); return 1; } dc_libera(&d); free(c); }
            free(b); printf("ok\n"); return 0;
        }
        int r = dc_lee_archivo(&d, b, n, t, err, sizeof err); free(b);
        if (r) { fprintf(stderr, "error %d: %s\n", r, err); dc_libera(&d); return 1; }
        if (!dc_tablas_ok(&d)) { fprintf(stderr, "tablas mal formadas\n"); return 1; }
        if (argv[1][0] == 'c' && argc == 4) r = escribe(&d, argv[3]); else vuelca(&d);
        dc_libera(&d); return r;
    }
    fprintf(stderr, "uso: doc_cli_459 demo SALIDA | lee ARCHIVO | conv ARCHIVO SALIDA | trozos ARCHIVO\n"); return 2;
}
