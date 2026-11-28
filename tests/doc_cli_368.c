/* SOMA_368_DOCUMENTOS: herramienta de pruebas de los formatos del procesador de textos.
 *   doc_cli demo SALIDA.{docx,odt,md,txt,sdoc}   escribe el documento de ejemplo
 *   doc_cli lee ARCHIVO                          lo lee y lo vuelca (una linea por parrafo: estilo|alin|texto|formato)
 *   doc_cli conv ENTRADA SALIDA                  lee y escribe en otro formato */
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
    else { uint32_t c = dc_serializa_tam(d) * 3 + 64; b = malloc(c); n = f == DCF_MD ? dc_a_markdown(d, (char *)b, c) : f == DCF_TXT ? dc_a_texto(d, (char *)b, c) : dc_serializa(d, (char *)b, c); }
    if (!b || !n) return 1;
    FILE *o = fopen(r, "wb"); if (!o) return 1;
    fwrite(b, 1, n, o); fclose(o); free(b);
    return 0;
}
static void demo(struct dc_doc *d)
{
    const char *md = "# Informe de prueba\n\nEste texto tiene **negrita**, *cursiva*, <u>subrayado</u> y ~~tachado~~, y tambi\303\251n **_las dos_**.\n\n"
        "## Lista de la compra\n\n- leche\n- pan & caf\303\251\n- \"huevos\" <frescos>\n\n### Pasos\n\n1. primero\n2. segundo\n3. tercero\n\n> Una cita con  dos espacios.\n\n"
        "P\303\241rrafo final con un\ttabulador.\n";
    dc_de_markdown(d, md, (uint32_t)strlen(md));
    dc_alin(d, 0, 0, DCA_CENTRO);
    dc_alin(d, d->np - 1, d->np - 1, DCA_JUST);
}
static void vuelca(const struct dc_doc *d)
{
    for (uint32_t i = 0; i < d->np; i++) {
        const struct dc_par *p = &d->p[i];
        printf("%u|%u|%s|", p->estilo, p->alin, p->t);
        for (uint32_t q = 0; q < p->n; q++) putchar('a' + (p->f[q] & 15));
        putchar('\n');
    }
}
int main(int argc, char **argv)
{
    struct dc_doc d; char err[200];
    if (argc == 3 && !strcmp(argv[1], "demo")) { demo(&d); int r = escribe(&d, argv[2]); dc_libera(&d); return r; }
    if (argc >= 3 && (!strcmp(argv[1], "lee") || !strcmp(argv[1], "conv"))) {
        uint32_t n = 0; uint8_t *b = lee(argv[2], &n); if (!b) { fprintf(stderr, "no puedo leer %s\n", argv[2]); return 2; }
        int t = dc_formato_de(b, n, argv[2]); if (!t) { free(b); fprintf(stderr, "formato desconocido\n"); return 1; }
        int r = dc_lee_archivo(&d, b, n, t, err, sizeof err); free(b);
        if (r) { fprintf(stderr, "error %d: %s\n", r, err); dc_libera(&d); return 1; }
        if (argv[1][0] == 'l') vuelca(&d); else if (argc == 4) r = escribe(&d, argv[3]);
        dc_libera(&d); return r;
    }
    fprintf(stderr, "uso: doc_cli demo|lee|conv ...\n"); return 2;
}
