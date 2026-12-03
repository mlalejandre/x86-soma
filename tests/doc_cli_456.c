/* SOMA_456_INDICE: herramienta de pruebas del indice en los archivos (ODT, DOCX, SOMA-DOC 7, Markdown).
 *   doc_cli_455 demo SALIDA.{docx,odt,sdoc,md}   el ejemplo: un titulo, un parrafo con un vinculo (con una parte en negrita y
 *                                                 una direccion con & y ?) y un correo, otro con una direccion con parentesis y
 *                                                 tildes, uno en una celda de una tabla y otro en el pie de pagina
 *   doc_cli_455 lee ARCHIVO                       lo vuelca en Markdown ([texto](direccion)); el pie, detras de "Z1 " */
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
static void par(struct dc_doc *d, int estilo, const char *s) { struct dc_pos x = dc_fin(d); if (d->p[x.p].n) x = dc_parte(d, x); dc_inserta(d, x, s, (uint32_t)strlen(s), 0); d->p[x.p].estilo = (uint8_t)estilo; }
static void demo(struct dc_doc *d)
{
    dc_nuevo(d);
    par(d, DCE_T1, "Manual de SOMA");
    par(d, DCE_NORMAL, "Contenido:");
    par(d, DCE_T1, "Primeros pasos");
    par(d, DCE_NORMAL, "Texto.");
    par(d, DCE_T2, "Instalar en un USB");
    par(d, DCE_T3, "Con Windows y macOS");
    par(d, DCE_T1, "Preguntas \"frecuentes\"");
    par(d, DCE_NORMAL, "Fin.");
    uint32_t ini; dc_indice_pon(d, 2, 9638, &ini);
    uint32_t pag[64]; for (int i = 0; i < 64; i++) pag[i] = 1 + (uint32_t)i / 4;
    dc_indice_paginas(d, ini, pag);
}
static void vuelca(const struct dc_doc *d, const char *pre)          /* cada parrafo: estilo|texto con [vinculos](direccion), y sus tabuladores */
{
    for (uint32_t i = 0; i < d->np; i++) {
        const struct dc_par *p = &d->p[i];
        printf("%s%u|", pre, p->estilo);
        uint16_t ve = 0;
        for (uint32_t o = 0; o <= p->n; o++) {
            uint16_t e = o < p->n ? dc_atr_de(d, p->f[o])->enl : 0;
            if (e != ve) { if (ve) printf("](%s)", dc_url(ve)); if (e) putchar('['); ve = e; }
            if (o < p->n) { if (p->t[o] == '\t') printf("\\t"); else putchar(p->t[o]); }
        }
        if (p->pf.ntab) printf(" |tab %d %d %d", p->pf.tab[0].pos, p->pf.tab[0].tipo, p->pf.tab[0].relleno);
        putchar('\n');
    }
}
int main(int argc, char **argv)
{
    struct dc_doc d; char err[200];
    if (argc == 3 && !strcmp(argv[1], "demo")) { demo(&d); int r = escribe(&d, argv[2]); dc_libera(&d); return r; }
    if (argc >= 3 && !strcmp(argv[1], "lee")) {
        uint32_t n = 0; uint8_t *b = lee(argv[2], &n); if (!b) { fprintf(stderr, "no puedo leer %s\n", argv[2]); return 2; }
        int t = dc_formato_de(b, n, argv[2]); if (!t) { free(b); fprintf(stderr, "formato desconocido\n"); return 1; }
        int r = dc_lee_archivo(&d, b, n, t, err, sizeof err); free(b);
        if (r) { fprintf(stderr, "error %d: %s\n", r, err); dc_libera(&d); return 1; }
        vuelca(&d, "");
        for (int z = 0; z < DCZ_N; z++) if (d.zona[z]) { char pre[16]; snprintf(pre, sizeof pre, "Z%d ", z); vuelca(d.zona[z], pre); }
        dc_libera(&d); return 0;
    }
    fprintf(stderr, "uso: doc_cli_456 demo SALIDA | lee ARCHIVO\n"); return 2;
}
