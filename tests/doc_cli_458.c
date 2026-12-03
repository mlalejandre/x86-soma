/* SOMA_458_CONVIERTE: herramienta de pruebas de HTML y LaTeX (los formatos del maquetador).
 *   doc_cli_458 demo SALIDA.{html,tex,sdoc,docx}  el ejemplo: titulos, marcas, color, tamano, vinculos, listas, cita, tabla con
 *                                                  encabezado, una imagen, un salto de pagina, texto centrado y caracteres especiales
 *                                                  (en .tex, la imagen se escribe aparte: SALIDA-img1.png)
 *   doc_cli_458 lee ARCHIVO                        lo vuelca: estilo alineacion [tabla fila col] |texto con {marcas:...}
 *   doc_cli_458 conv ARCHIVO SALIDA                lo lee y lo escribe en otro formato
 *   doc_cli_458 trozos ARCHIVO                     lo lee entero y cortado en cada sitio (para ASan) */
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
static void demo(struct dc_doc *d)
{
    dc_nuevo(d);
    par(d, DCE_T1, DCA_CENTRO, "Informe de prueba");
    par(d, DCE_NORMAL, DCA_IZQ, "Texto con ");
    con(d, "negrita", -1, DCF_B); con(d, ", ", -1, 0); con(d, "cursiva", -1, DCF_I); con(d, ", ", -1, 0); con(d, "subrayado", -1, DCF_U); con(d, ", ", -1, 0);
    con(d, "tachado", -1, DCF_S); con(d, ", H", -1, 0); con(d, "2", -1, DCF_SUB); con(d, "O, x", -1, 0); con(d, "2", -1, DCF_SUP); con(d, " y ", -1, 0);
    con(d, "c\303\263digo", DCC_FUENTE, DCL_MONO); con(d, ".", -1, 0);
    par(d, DCE_NORMAL, DCA_JUST, "Un ");
    con(d, "rojo", DCC_COLOR, DC_RGB(0xC00000)); con(d, " y un ", -1, 0); con(d, "v\303\255nculo", DCC_ENL, dc_url_id("https://soma.example/a?b=1&c=2#x", 32));
    con(d, " con caracteres: # $ % & _ { } ~ ^ \\ < > \303\261 \342\202\254.", -1, 0);
    par(d, DCE_T2, DCA_IZQ, "Listas");
    par(d, DCE_VINETA, DCA_IZQ, "Primero");
    par(d, DCE_VINETA, DCA_IZQ, "Segundo");
    par(d, DCE_NUMERADA, DCA_IZQ, "Uno");
    par(d, DCE_NUMERADA, DCA_IZQ, "Dos");
    par(d, DCE_CITA, DCA_IZQ, "Una cita.");
    par(d, DCE_T3, DCA_DER, "Tabla");
    par(d, DCE_NORMAL, DCA_IZQ, "");
    int t = dc_tabla_nueva(d, d->np - 1, 3, 2, 8504);
    const char *cel[] = { "Nombre", "Valor", "alfa", "1", "beta", "2" };
    for (int k = 0; k < 6; k++) { struct dc_pos x = { (uint32_t)t + (uint32_t)k, 0 }; dc_inserta(d, x, cel[k], (uint32_t)strlen(cel[k]), 0); }
    dc_tabla_cab(d, (uint32_t)t, 1);
    d->p[d->np - 1].pf.marcas |= DCM_SALTO;
    struct dc_pos x = dc_fin(d); dc_inserta(d, x, "Imagen: ", 8, 0);
    int k = dc_img_nueva(d, PNG, sizeof PNG, 1500, 1500);
    if (k >= 0) dc_inserta_img(d, dc_fin(d), k, 0);
    par(d, DCE_NORMAL, DCA_CENTRO, "Fin centrado.");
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
            if (p->t[o] == '\t') printf("\\t"); else putchar(p->t[o]);
        }
        putchar('\n');
    }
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
    fprintf(stderr, "uso: doc_cli_458 demo SALIDA | lee ARCHIVO | conv ARCHIVO SALIDA | trozos ARCHIVO\n"); return 2;
}
