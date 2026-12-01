/* SOMA_444_TABLAS: herramienta de pruebas de las tablas en los archivos (ODT, DOCX, SOMA-DOC 5, Markdown).
 *   doc_cli_444 demo SALIDA.{docx,odt,sdoc,md}   el ejemplo: una tabla de precios con encabezado sombreado y repetido, columnas
 *                                                de anchos distintos, una celda con dos parrafos y una lista, alineaciones;
 *                                                otra con solo el borde de fuera; y una sin bordes que abre el documento
 *   doc_cli_444 lee ARCHIVO                      lo vuelca: "T<k> ncol bordes cab anchos..." y "fila,col|estilo|alin|fondo|texto"
 *                                                por parrafo de celda; "|texto" los de fuera */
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
    else { uint32_t c = dc_serializa_tam(d) * 3 + 64; b = malloc(c); n = f == DCF_MD ? dc_a_markdown(d, (char *)b, c) : dc_serializa(d, (char *)b, c); }
    if (!b || !n) return 1;
    FILE *o = fopen(r, "wb"); if (!o) return 1;
    fwrite(b, 1, n, o); fclose(o); free(b);
    return 0;
}
static void pon(struct dc_doc *d, uint32_t p, const char *s) { struct dc_pos x = { p, d->p[p].n }; dc_inserta(d, x, s, (uint32_t)strlen(s), 0); }
static uint32_t par(struct dc_doc *d, const char *t)                /* un parrafo nuevo al final, fuera de las tablas */
{
    struct dc_pos x = dc_fin(d);
    if (d->np > 1 || d->p[0].n || d->p[0].tabla) { x = dc_parte(d, x); }
    uint32_t i = x.p; d->p[i].tabla = 0; d->p[i].fila = 0; d->p[i].col = 0; d->p[i].fondo = 0; dc_pfmt_quita(d, i, i); dc_estilo(d, i, i, DCE_NORMAL);
    pon(d, i, t); return i;
}
static void demo(struct dc_doc *d)
{
    dc_nuevo(d);
    /* una sin bordes que abre el documento */
    dc_tabla_nueva(d, 0, 1, 2, 9000); dc_tabla_bordes(d, 0, DCB_NADA);
    pon(d, 0, "Empresa S.L."); pon(d, 1, "Factura 2026/12"); dc_alin(d, 1, 1, DCA_DER);
    uint32_t i = par(d, "Lista de precios");
    dc_estilo(d, i, i, DCE_T1);
    /* la de precios */
    uint32_t t = d->np; i = par(d, "Despues de los precios");
    dc_tabla_nueva(d, t, 4, 3, 9000);
    dc_tabla_ancho(d, t, 0, 4500); dc_tabla_ancho(d, t, 1, 2250);
    dc_tabla_cab(d, t, 1);
    const char *C[4][3] = { { "Producto", "Precio", "Unidades" }, { "Pan", "1,20", "3" }, { "Leche entera", "0,95", "12" }, { "Aceite", "6,40", "1" } };
    for (int f = 0; f < 4; f++) for (int c = 0; c < 3; c++) {
        uint32_t k = dc_celda_busca(d, t, f, c); pon(d, k, C[f][c]);
        if (c > 0) dc_alin(d, k, k, DCA_DER);
        if (f == 0) { struct dc_pos a = { k, 0 }, b = { k, d->p[k].n }; dc_formato(d, a, b, DCF_B, 1); }
    }
    dc_celda_fondo(d, t, t + 2, DC_RGB(0xD9E2F3));
    { uint32_t k = dc_celda_busca(d, t, 2, 0); struct dc_pos x = { k, d->p[k].n }; struct dc_pos y = dc_parte(d, x); pon(d, y.p, "Sin lactosa");
      struct dc_pos z = dc_parte(d, dc_fin(d)); (void)z; }
    { uint32_t k = dc_celda_busca(d, t, 3, 0); struct dc_pos x = { k, d->p[k].n }; struct dc_pos y = dc_parte(d, x); pon(d, y.p, "de oliva"); dc_estilo(d, y.p, y.p, DCE_VINETA);
      x.p = y.p; x.o = d->p[y.p].n; y = dc_parte(d, x); pon(d, y.p, "virgen extra"); }
    /* la de solo el borde de fuera, al final */
    uint32_t u = d->np; dc_tabla_nueva(d, u, 2, 2, 6000); dc_tabla_bordes(d, u, DCB_FUERA);
    pon(d, u, "a"); pon(d, u + 1, "b"); pon(d, u + 2, "c"); pon(d, u + 3, "d");
    (void)i;
}
static void vuelca(const struct dc_doc *d)
{
    for (uint32_t i = 0; i < d->np; i++) {
        const struct dc_par *p = &d->p[i];
        if (p->tabla && (i == 0 || d->p[i - 1].tabla != p->tabla)) {
            const struct dc_tbl *t = dc_tabla_de(d, i);
            printf("T %u %u %u", t->ncol, t->marcas & 3, (t->marcas & DCT_CAB) ? 1 : 0);
            for (uint32_t c = 0; c < t->ncol; c++) printf(" %u", t->ancho[c]);
            putchar('\n');
        }
        if (p->tabla) printf("%u,%u|%u|%u|%06X|", p->fila, p->col, p->estilo, p->alin, p->fondo & 0xFFFFFFu); else printf("|%u|%u|", p->estilo, p->alin);
        for (uint32_t o = 0; o < p->n; o++) { if (p->f[o] && dc_atr_de(d, p->f[o])->fl & DCF_B && (!o || !(dc_atr_de(d, p->f[o - 1])->fl & DCF_B))) putchar('*'); putchar(p->t[o]); }
        putchar('\n');
    }
}
int main(int argc, char **argv)
{
    struct dc_doc d; char err[200];
    if (argc == 3 && !strcmp(argv[1], "demo")) { demo(&d); if (!dc_tablas_ok(&d)) { fprintf(stderr, "el ejemplo esta mal\n"); return 3; } int r = escribe(&d, argv[2]); dc_libera(&d); return r; }
    if (argc >= 3 && !strcmp(argv[1], "lee")) {
        uint32_t n = 0; uint8_t *b = lee(argv[2], &n); if (!b) { fprintf(stderr, "no puedo leer %s\n", argv[2]); return 2; }
        int t = dc_formato_de(b, n, argv[2]); if (!t) { free(b); fprintf(stderr, "formato desconocido\n"); return 1; }
        int r = dc_lee_archivo(&d, b, n, t, err, sizeof err); free(b);
        if (r) { fprintf(stderr, "error %d: %s\n", r, err); dc_libera(&d); return 1; }
        if (!dc_tablas_ok(&d)) { fprintf(stderr, "tablas mal formadas\n"); dc_libera(&d); return 4; }
        vuelca(&d); dc_libera(&d); return 0;
    }
    fprintf(stderr, "uso: doc_cli_444 demo|lee ...\n"); return 2;
}
