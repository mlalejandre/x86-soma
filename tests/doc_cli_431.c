/* SOMA_431_FORMATO: herramienta de pruebas del formato de caracter en los archivos (ODT, DOCX, SOMA-DOC 2).
 *   doc_cli_431 demo SALIDA.{docx,odt,sdoc,md}   escribe el documento de ejemplo (fuentes, tamanos, colores, resaltados, sup/sub)
 *   doc_cli_431 lee ARCHIVO                      lo lee y lo vuelca: una linea por parrafo "estilo|texto|tramos"
 *                                                tramos: "inicio-fin:marcas,fuente,tamano,color,fondo" separados por ';' */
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
static struct dc_pos P(uint32_t p, uint32_t o) { struct dc_pos x = { p, o }; return x; }
static uint32_t pon(struct dc_doc *d, uint32_t p, const char *s, struct dc_atr a)   /* al final del parrafo p, con ese formato */
{
    uint32_t o = d->p[p].n; dc_inserta(d, P(p, o), s, (uint32_t)strlen(s), dc_atr_id(d, &a)); return o;
}
static struct dc_atr AT(int fl, int fu, int tam, uint32_t color, uint32_t fondo) { struct dc_atr a; memset(&a, 0, sizeof a); a.fl = (uint8_t)fl; a.fuente = (uint8_t)fu; a.tam = (uint16_t)tam; a.color = color ? DC_RGB(color) : 0; a.fondo = fondo ? DC_RGB(fondo) : 0; return a; }
static void demo(struct dc_doc *d)
{
    dc_nuevo(d);
    struct dc_atr n0 = AT(0, 0, 0, 0, 0);
    pon(d, 0, "Informe con letra", AT(DCF_B, DCL_SERIF, 40, 0x1F4E79, 0));
    dc_estilo(d, 0, 0, DCE_T1);
    dc_parte(d, dc_fin(d)); dc_estilo(d, 1, 1, DCE_NORMAL);
    pon(d, 1, "Texto normal, ", n0);
    pon(d, 1, "en serif", AT(0, DCL_SERIF, 0, 0, 0));
    pon(d, 1, ", en mono", AT(0, DCL_MONO, 0, 0, 0));
    pon(d, 1, ", en sans", AT(0, DCL_SANS, 0, 0, 0));
    pon(d, 1, ", grande", AT(0, 0, 36, 0, 0));
    pon(d, 1, ", de 10,5", AT(0, 0, 21, 0, 0));
    pon(d, 1, ", rojo", AT(0, 0, 0, 0xC00000, 0));
    pon(d, 1, ", negro puesto", AT(0, 0, 0, DC_RGB(0), 0));
    pon(d, 1, ", resaltado", AT(0, 0, 0, 0, 0xFFFF00));
    pon(d, 1, ", sombreado", AT(0, 0, 0, 0, 0xFCE4D6));
    pon(d, 1, " y todo junto.", AT(DCF_B | DCF_I | DCF_U, DCL_SERIF, 28, 0x7030A0, 0x00FFFF));
    dc_parte(d, dc_fin(d));
    pon(d, 2, "El agua es H", n0); pon(d, 2, "2", AT(DCF_SUB, 0, 0, 0, 0)); pon(d, 2, "O y E = mc", n0); pon(d, 2, "2", AT(DCF_SUP, 0, 0, 0, 0)); pon(d, 2, " (", n0);
    pon(d, 2, "x", AT(DCF_I, 0, 0, 0, 0)); pon(d, 2, "n+1", AT(DCF_SUP | DCF_I, 0, 0, 0x0070C0, 0)); pon(d, 2, ").", n0);
    dc_parte(d, dc_fin(d)); dc_estilo(d, 3, 3, DCE_VINETA);
    pon(d, 3, "vi\303\261eta tachada", AT(DCF_S, 0, 24, 0xFF0000, 0));
}
static void vuelca(const struct dc_doc *d)
{
    for (uint32_t i = 0; i < d->np; i++) {
        const struct dc_par *p = &d->p[i];
        printf("%u|%s|", p->estilo, p->t);
        for (uint32_t q = 0; q < p->n; ) {
            uint32_t e = q; while (e < p->n && dc_atr_igual(dc_atr_de(d, p->f[e]), dc_atr_de(d, p->f[q]))) e++;
            const struct dc_atr *a = dc_atr_de(d, p->f[q]);
            printf("%s%u-%u:%u,%u,%u,%06X%s,%06X%s", q ? ";" : "", q, e, a->fl, a->fuente, a->tam, a->color & 0xFFFFFF, a->color ? "" : "a", a->fondo & 0xFFFFFF, a->fondo ? "" : "n");
            q = e;
        }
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
        vuelca(&d); dc_libera(&d); return 0;
    }
    fprintf(stderr, "uso: doc_cli_431 demo|lee ...\n"); return 2;
}
