/* SOMA_440_PAGINA: herramienta de pruebas de la pagina, el encabezado y el pie en los archivos (ODT, DOCX, SOMA-DOC 4).
 *   doc_cli_440 demo SALIDA.{docx,odt,sdoc}    el documento de ejemplo: Carta horizontal, margenes propios, encabezado y pie con
 *                                              campos, primera pagina distinta (con su propio pie) y numeracion desde el 3
 *   doc_cli_440 simple SALIDA.{docx,odt,sdoc}  A5 vertical, solo pie "Pagina X de Y" centrado, sin primera distinta
 *   doc_cli_440 lee ARCHIVO                    lo vuelca: "G ..." la pagina; "Z<k>|estilo|alin|texto" cada parrafo de cada zona
 *                                              (los campos, como {P} y {N}); "C|n" los parrafos del cuerpo y el primero */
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
    else { uint32_t c = dc_serializa_tam(d) * 3 + 64; b = malloc(c); n = dc_serializa(d, (char *)b, c); }
    if (!b || !n) return 1;
    FILE *o = fopen(r, "wb"); if (!o) return 1;
    fwrite(b, 1, n, o); fclose(o); free(b);
    return 0;
}
/* texto con {P} y {N} -> los campos */
static void pon(struct dc_doc *d, const char *s, uint16_t f)
{
    char b[400]; uint32_t k = 0;
    for (; *s && k + 4 < sizeof b; s++) {
        if (s[0] == '{' && (s[1] == 'P' || s[1] == 'N') && s[2] == '}') { memcpy(b + k, s[1] == 'P' ? DC_CAMPO_PAG : DC_CAMPO_NPAG, 3); k += 3; s += 2; continue; }
        b[k++] = *s;
    }
    struct dc_pos x = dc_fin(d); dc_inserta(d, x, b, k, f);
}
static void zona(struct dc_doc *d, int z, const char *t, int alin)
{
    struct dc_doc *x = dc_zona(d, z, 1);
    const char *s = t;
    for (;;) {                                                     /* "|" parte el parrafo */
        const char *e = strchr(s, '|'); char tmp[300]; size_t n = e ? (size_t)(e - s) : strlen(s); memcpy(tmp, s, n); tmp[n] = 0;
        pon(x, tmp, 0); dc_alin(x, x->np - 1, x->np - 1, alin);
        if (!e) break;
        struct dc_pos f = dc_fin(x); dc_parte(x, f); s = e + 1;
    }
}
static void demo(struct dc_doc *d, int simple)
{
    dc_nuevo(d);
    struct dc_pos x = { 0, 0 };
    x = dc_inserta(d, x, "Portada del informe", 19, 0); dc_estilo(d, 0, 0, DCE_T1);
    for (int i = 0; i < 70; i++) { x = dc_parte(d, x); char t[120]; snprintf(t, sizeof t, "Parrafo %d del cuerpo, con texto suficiente para que el documento tenga varias paginas.", i + 1); x = dc_inserta(d, x, t, (uint32_t)strlen(t), 0); }
    struct dc_pag g; dc_pag_de(d, &g);
    if (simple) {
        g.ancho = 8391; g.alto = 11906; g.sup = g.inf = 1134; g.izq = g.der = 1134; g.pie = 567;
        dc_pag_pon(d, &g);
        zona(d, DCZ_PIE, "P\303\241gina {P} de {N}", DCA_CENTRO);
        return;
    }
    g.ancho = 15840; g.alto = 12240; g.sup = 1701; g.inf = 1417; g.izq = 1134; g.der = 851; g.cab = 567; g.pie = 454; g.inicio = 3; g.marcas = DCG_PRIMERA;
    dc_pag_pon(d, &g);
    zona(d, DCZ_CAB, "Informe anual\tConfidencial|Segunda l\303\255nea del encabezado", DCA_IZQ);
    { struct dc_doc *c = dc_zona(d, DCZ_CAB, 0); struct dc_atr a; memset(&a, 0, sizeof a); a.fl = DCF_B; a.color = DC_RGB(0x1F4E79); struct dc_pos p0 = { 0, 0 }, p1 = { 0, 13 }; dc_aplica(c, p0, p1, &a);
      dc_pfmt_tab(c, 0, 0, 13855, DCT_DER, DCR_NADA); }
    zona(d, DCZ_PIE, "{P}", DCA_DER);
    zona(d, DCZ_PIE1, "Portada \342\200\224 {N} p\303\241ginas", DCA_CENTRO);
}
static void texto(const struct dc_par *p)
{
    for (uint32_t o = 0; o < p->n; ) {
        int k = dc_campo(p, o);
        if (k) { fputs(k == DCK_PAG ? "{P}" : "{N}", stdout); o += 3; continue; }
        putchar(p->t[o]); o++;
    }
}
static void vuelca(const struct dc_doc *d)
{
    struct dc_pag g; dc_pag_de(d, &g);
    printf("G %u %u %u %u %u %u %u %u %u %u\n", g.ancho, g.alto, g.sup, g.inf, g.izq, g.der, g.cab, g.pie, g.inicio, g.marcas);
    for (int z = 0; z < DCZ_N; z++) {
        const struct dc_doc *x = d->zona[z]; if (dc_zona_vacia(x)) continue;
        for (uint32_t i = 0; i < x->np; i++) {
            const struct dc_par *p = &x->p[i]; printf("Z%d|%u|%u|", z, p->estilo, p->alin); texto(p);
            for (uint32_t o = 0; o < p->n; o++) if (p->f[o] && (!o || p->f[o] != p->f[o - 1])) { const struct dc_atr *a = dc_atr_de(x, p->f[o]); printf("|@%u:%u,%06X", o, a->fl, a->color & 0xFFFFFFu); }
            struct dc_pfmt f; dc_pfmt_efectivo(p, &f); for (uint32_t k = 0; k < f.ntab; k++) printf("|T%d/%u", f.tab[k].pos, f.tab[k].tipo);
            putchar('\n');
        }
    }
    printf("C|%u|", d->np); texto(&d->p[0]); printf("|%u\n", d->p[0].estilo);
}
int main(int argc, char **argv)
{
    struct dc_doc d; char err[200];
    if (argc == 3 && (!strcmp(argv[1], "demo") || !strcmp(argv[1], "simple"))) { demo(&d, argv[1][0] == 's'); int r = escribe(&d, argv[2]); dc_libera(&d); return r; }
    if (argc >= 3 && !strcmp(argv[1], "lee")) {
        uint32_t n = 0; uint8_t *b = lee(argv[2], &n); if (!b) { fprintf(stderr, "no puedo leer %s\n", argv[2]); return 2; }
        int t = dc_formato_de(b, n, argv[2]); if (!t) { free(b); fprintf(stderr, "formato desconocido\n"); return 1; }
        int r = dc_lee_archivo(&d, b, n, t, err, sizeof err); free(b);
        if (r) { fprintf(stderr, "error %d: %s\n", r, err); dc_libera(&d); return 1; }
        vuelca(&d); dc_libera(&d); return 0;
    }
    fprintf(stderr, "uso: doc_cli_440 demo|simple|lee ...\n"); return 2;
}
