/* SOMA_455_VINCULOS: herramienta de pruebas de los vinculos en los archivos (ODT, DOCX, SOMA-DOC 7, Markdown).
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
static void vin(struct dc_doc *d, uint32_t p, const char *texto, const char *url)   /* el texto (que ya esta en el parrafo), vinculo a url */
{
    const char *t = strstr(d->p[p].t, texto); if (!t) return;
    uint32_t a = (uint32_t)(t - d->p[p].t); struct dc_pos x0 = { p, a }, x1 = { p, a + (uint32_t)strlen(texto) };
    dc_pon(d, x0, x1, DCC_ENL, dc_url_id(url, (uint32_t)strlen(url)));
}
static void demo(struct dc_doc *d)
{
    dc_nuevo(d);
    pon(d, 0, "Enlaces de prueba"); dc_estilo(d, 0, 0, DCE_T1);
    struct dc_pos x = dc_parte(d, dc_fin(d)); dc_estilo(d, x.p, x.p, DCE_NORMAL);
    pon(d, x.p, "M\303\241s informaci\303\263n en la web de SOMA o escribe a ana@correo.es hoy.");
    vin(d, x.p, "la web de SOMA", "https://www.soma.es/ayuda?a=1&b=2");
    { const char *t = strstr(d->p[x.p].t, "SOMA"); uint32_t a = (uint32_t)(t - d->p[x.p].t); dc_formato(d, (struct dc_pos){ x.p, a }, (struct dc_pos){ x.p, a + 4 }, DCF_B, 1); }
    vin(d, x.p, "ana@correo.es", "mailto:ana@correo.es");
    x = dc_parte(d, dc_fin(d)); pon(d, x.p, "Art\303\255culo de Espa\303\261a.");
    vin(d, x.p, "Art\303\255culo", "https://es.wikipedia.org/wiki/Espa\303\261a_(pa\303\255s)");
    x = dc_parte(d, dc_fin(d)); pon(d, x.p, "Una tabla:");
    uint32_t t = d->np; dc_tabla_nueva(d, t, 1, 2, 9000);
    pon(d, t, "Buscador"); pon(d, t + 1, "duckduckgo"); vin(d, t + 1, "duckduckgo", "https://duckduckgo.com/");
    struct dc_doc *z = dc_zona(d, DCZ_PIE, 1); pon(z, 0, "Pie: www.soma.es"); vin(z, 0, "www.soma.es", "https://www.soma.es");
}
static void vuelca(const struct dc_doc *d, const char *pre)
{
    uint32_t c = dc_serializa_tam(d) * 3 + 4096; char *o = malloc(c); dc_a_markdown(d, o, c);
    for (char *l = o; *l; ) { char *e = strchr(l, '\n'); if (e) *e = 0; if (*l) printf("%s%s\n", pre, l); if (!e) break; l = e + 1; }
    free(o);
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
    fprintf(stderr, "uso: doc_cli_455 demo SALIDA | lee ARCHIVO\n"); return 2;
}
