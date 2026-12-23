/* SOMA_1060_CAMBIOS: para tests/test_doc_fmt_1060.py. doc_cli_1060 crea <n> salida | marcas archivo : hace un documento con cambios marcados, o
 * dice los de un archivo: +insertado+ -borrado- *las dos* y | (|+ insertado, |- borrado) en los fines de parrafo; en la segunda linea, quien. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "doc_core.h"
#include "doc_fmt.h"
#include "hoja_fmt.h"
void *hj_alloc(uint32_t n) { return malloc(n ? n : 1); }
void hj_free(void *p) { free(p); }
void *kmalloc(size_t n) { return malloc(n ? n : 1); }
void kfree(void *p) { free(p); }
uint64_t web_now_ms(void) { return 0; }
void web_yield(void) {}
static struct dc_pos P(uint32_t p, uint32_t o) { struct dc_pos x = { p, o }; return x; }
static void marca(struct dc_doc *d, const char *au, const char *fe) { d->marcar = 1; d->rastreo = (uint16_t)(dc_rev_nueva(d, au, fe) + 1); }
int main(int c, char **v)
{
    if (c == 4 && !strcmp(v[1], "crea")) {
        struct dc_doc d; int k = atoi(v[2]); uint32_t n = 0; const char *T = "T\303\255tulo\nEl r\303\241pido zorro salta\nsegundo & <bravo>\ntercero\ncuarto";
        dc_de_texto(&d, T, (uint32_t)strlen(T)); d.p[0].estilo = DCE_T1; d.p[3].alin = DCA_CENTRO;
        marca(&d, "", "2026-12-23T17:05:00Z");
        if (k == 0) { dc_inserta(&d, P(1, 3), "muy  bonito \t", 13, DCF_B); dc_borra(&d, P(1, 24), P(1, 30)); dc_borra(&d, P(2, 0), P(2, 8)); }         /* dentro de parrafos */
        if (k == 1) { dc_parte(&d, P(1, 11)); dc_borra(&d, P(3, 7), P(4, 4)); }                                /* fines de parrafo: uno insertado, uno borrado */
        if (k == 2) { marca(&d, "Ana & C\303\255a", "2026-12-20T09:00:00Z"); dc_inserta(&d, P(4, 6), " de Ana", 7, 0); marca(&d, "", "2026-12-23T17:05:00Z"); dc_borra(&d, P(4, 7), P(4, 9)); d.marcar = 0; }   /* dos autores */
        if (k == 3) { dc_inserta(&d, P(4, 6), "\nnuevo uno\nnuevo dos", 20, 0); dc_borra(&d, P(1, 0), P(3, 0)); }                                          /* parrafos enteros */
        if (k == 4) { d.p[2].estilo = d.p[3].estilo = DCE_VINETA; dc_inserta(&d, P(2, 0), "x ", 2, 0); dc_borra(&d, P(3, 0), P(3, 4)); int t = dc_tabla_nueva(&d, 1, 2, 2, 8000); dc_inserta(&d, P((uint32_t)t + 1, 0), "celda", 5, 0); }
        size_t l = strlen(v[3]); uint8_t *b = !strcmp(v[3] + l - 4, ".odt") ? dc_escribe_odt(&d, "x", &n) : dc_escribe_docx(&d, "x", &n);
        FILE *f = fopen(v[3], "wb"); fwrite(b, 1, n, f); fclose(f); free(b); dc_libera(&d); return 0;
    }
    if (c == 3 && !strcmp(v[1], "marcas")) {
        FILE *f = fopen(v[2], "rb"); static uint8_t b[1 << 22]; uint32_t n = (uint32_t)fread(b, 1, sizeof b, f); fclose(f); struct dc_doc d; char e[200] = "";
        int r = dc_lee_archivo(&d, b, n, strstr(v[2], ".odt") ? DCF_ODT : DCF_DOCX, e, sizeof e); if (r) { printf("ERROR %s\n", e); return 1; }
        int q = 0; const char *N[4] = { "", "+", "-", "*" };
        for (uint32_t i = 0; i < d.np; i++) {
            const struct dc_par *p = &d.p[i]; q = 0;
            for (uint32_t o = 0; o <= p->n; o++) { int m = 0; if (o < p->n) { const struct dc_atr *x = dc_atr_de(&d, p->f[o]); m = (x->ins ? 1 : 0) | (x->del ? 2 : 0); }
                if (m != q) { printf("%s%s", N[q], N[m]); q = m; } if (o < p->n) putchar(p->t[o]); }
            if (i + 1 < d.np) printf("|%s%s", p->mins ? "+" : "", p->mdel ? "-" : "");
        }
        printf("\n"); for (uint32_t k = 0; k < d.nrev; k++) printf("%s%s@%s", k ? "; " : "", d.rev[k].autor, d.rev[k].fecha); printf(" marcar=%d\n", d.marcar);
        for (int k = 0; k < 2; k++) { struct dc_doc z; dc_copia(&z, &d); dc_cam_resuelve(&z, P(0, 0), dc_fin(&z), !k); for (uint32_t i = 0; i < z.np; i++) printf("%s%s", i ? "|" : "", z.p[i].t); printf("\n"); dc_libera(&z); }
        dc_libera(&d); return 0;
    }
    return 2;
}
