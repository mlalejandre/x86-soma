/* SOMA_445_IMAGENES: herramienta de pruebas de las imagenes en los archivos (ODT, DOCX, SOMA-DOC 6, Markdown).
 *   doc_cli_445 demo SALIDA.{docx,odt,sdoc,md} A.png B.jpg   el ejemplo: un titulo, un parrafo con una imagen en medio del texto
 *                                                           (A a 3 x 2 cm), otra sola y centrada (B, a su tamano), una en una
 *                                                           celda de una tabla, y A otra vez en el pie de pagina
 *   doc_cli_445 lee ARCHIVO                                 lo vuelca: "I k formato pw ph ancho alto bytes firma" por imagen
 *                                                           (las del pie con "Z1 "), y cada parrafo con "{k}" donde va la k */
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
static int escribe(const struct dc_doc *d, const char *r)
{
    int f = dc_formato_nombre(r); uint8_t *b = 0; uint32_t n = 0;
    if (f == DCF_DOCX) b = dc_escribe_docx(d, "Prueba", &n);
    else if (f == DCF_ODT) b = dc_escribe_odt(d, "Prueba", &n);
    else { uint32_t c = dc_serializa_tam(d) * 3 + 64; b = malloc(c); n = f == DCF_MD ? dc_a_markdown_img(d, (char *)b, c) : dc_serializa(d, (char *)b, c); }
    if (!b || !n) return 1;
    FILE *o = fopen(r, "wb"); if (!o) return 1;
    fwrite(b, 1, n, o); fclose(o); free(b);
    return 0;
}
static void pon(struct dc_doc *d, uint32_t p, const char *s) { struct dc_pos x = { p, d->p[p].n }; dc_inserta(d, x, s, (uint32_t)strlen(s), 0); }
static void img(struct dc_doc *d, uint32_t p, int k) { struct dc_pos x = { p, d->p[p].n }; dc_inserta_img(d, x, k, 0); }
static int demo(struct dc_doc *d, const char *a, const char *b)
{
    uint32_t na, nb; uint8_t *A = lee(a, &na), *B = lee(b, &nb); if (!A || !B) return 1;
    dc_nuevo(d);
    pon(d, 0, "Informe con fotos"); dc_estilo(d, 0, 0, DCE_T1);
    struct dc_pos x = dc_parte(d, dc_fin(d)); dc_estilo(d, x.p, x.p, DCE_NORMAL);
    int ka = dc_img_nueva(d, A, na, 1701, 1134), kb = dc_img_nueva(d, B, nb, 0, 0);
    pon(d, x.p, "Antes "); img(d, x.p, ka); pon(d, x.p, " y despues de la imagen.");
    x = dc_parte(d, dc_fin(d)); img(d, x.p, kb); dc_alin(d, x.p, x.p, DCA_CENTRO);
    x = dc_parte(d, dc_fin(d)); dc_alin(d, x.p, x.p, DCA_IZQ); pon(d, x.p, "Una tabla:");
    uint32_t t = d->np; dc_tabla_nueva(d, t, 1, 2, 9000);
    pon(d, t, "Logo"); int kc = dc_img_copia(d, d, ka); (void)kc; img(d, t + 1, dc_img_nueva(d, A, na, 567, 567));
    struct dc_doc *z = dc_zona(d, DCZ_PIE, 1); int kz = dc_img_nueva(z, A, na, 567, 378); pon(z, 0, "Pie "); img(z, 0, kz);
    free(A); free(B);
    dc_img_limpia(d);
    return 0;
}
static uint32_t firma(const struct dc_imgdat *x) { uint32_t h = 2166136261u; for (uint32_t i = 0; i < x->n; i++) { h ^= x->b[i]; h *= 16777619u; } return h; }
static void vuelca(const struct dc_doc *d, const char *pre)
{
    static const char *const F[] = { "?", "png", "jpeg", "gif" };
    for (uint32_t k = 0; k < d->nimg; k++) { const struct dc_img *m = &d->img[k];
        printf("%sI %u %s %u %u %d %d %u %08X\n", pre, k, F[m->fmt], m->pw, m->ph, m->ancho, m->alto, m->dat->n, firma(m->dat)); }
    for (uint32_t i = 0; i < d->np; i++) {
        const struct dc_par *p = &d->p[i];
        printf("%s%s%u|%u|", pre, p->tabla ? "C|" : "|", p->estilo, p->alin);
        for (uint32_t o = 0; o < p->n; ) { int k = dc_img_en(p, o); if (k) { printf("{%d}", k - 1); o += 3; } else putchar(p->t[o++]); }
        putchar('\n');
    }
}
int main(int argc, char **argv)
{
    struct dc_doc d; char err[200];
    if (argc == 5 && !strcmp(argv[1], "demo")) { if (demo(&d, argv[3], argv[4])) { fprintf(stderr, "no puedo leer las imagenes\n"); return 3; } int r = escribe(&d, argv[2]); dc_libera(&d); return r; }
    if (argc >= 3 && !strcmp(argv[1], "lee")) {
        uint32_t n = 0; uint8_t *b = lee(argv[2], &n); if (!b) { fprintf(stderr, "no puedo leer %s\n", argv[2]); return 2; }
        int t = dc_formato_de(b, n, argv[2]); if (!t) { free(b); fprintf(stderr, "formato desconocido\n"); return 1; }
        int r = dc_lee_archivo(&d, b, n, t, err, sizeof err); free(b);
        if (r) { fprintf(stderr, "error %d: %s\n", r, err); dc_libera(&d); return 1; }
        dc_img_limpia(&d);
        vuelca(&d, "");
        for (int z = 0; z < DCZ_N; z++) if (d.zona[z]) { char pre[16]; snprintf(pre, sizeof pre, "Z%d ", z); vuelca(d.zona[z], pre); }
        dc_libera(&d); return 0;
    }
    fprintf(stderr, "uso: doc_cli_445 demo SALIDA A.png B.jpg | lee ARCHIVO\n"); return 2;
}
