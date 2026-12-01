/* SOMA_439_PARRAFO: herramienta de pruebas del formato de parrafo en los archivos (ODT, DOCX, SOMA-DOC 3).
 *   doc_cli_439 demo SALIDA.{docx,odt,sdoc}   escribe el documento de ejemplo (sangrias, espaciado, interlineado, saltos, tabulaciones)
 *   doc_cli_439 lee ARCHIVO                   lo vuelca: una linea por parrafo "estilo|alin|texto|formato"
 *   doc_cli_439 vale ARCHIVO                  igual, pero lo que vale (lo puesto o lo del estilo; pon = 0)
 *                                             formato: "pon,marcas,modo,izq,der,pri,antes,despues,inter;tab pos/tipo/relleno..." */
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
static uint32_t par(struct dc_doc *d, const char *t, int estilo)    /* un parrafo nuevo al final */
{
    struct dc_pos x = dc_fin(d);
    if (d->np > 1 || d->p[0].n) x = dc_parte(d, x);
    dc_inserta(d, x, t, (uint32_t)strlen(t), 0);
    uint32_t i = d->np - 1; dc_estilo(d, i, i, estilo); dc_alin(d, i, i, DCA_IZQ); dc_pfmt_quita(d, i, i); return i;
}
static void demo(struct dc_doc *d)
{
    dc_nuevo(d);
    uint32_t i = par(d, "Informe con formato de parrafo", DCE_T1); dc_pfmt_marca(d, i, i, DCM_JUNTO, 1); dc_alin(d, i, i, DCA_CENTRO);
    i = par(d, "Sangria de primera linea de 1,25 cm, interlineado 1,5 y 12 pt despues.", DCE_NORMAL);
    dc_pfmt_pon(d, i, i, DCP_PRI, 709); dc_pfmt_inter(d, i, i, DCI_MULT, 150); dc_pfmt_pon(d, i, i, DCP_DESPUES, 240);
    i = par(d, "Sangria francesa: la primera linea sale 1 cm y el resto entra 2 cm; derecha 1 cm; doble.", DCE_NORMAL);
    dc_pfmt_pon(d, i, i, DCP_IZQ, 1134); dc_pfmt_pon(d, i, i, DCP_PRI, -567); dc_pfmt_pon(d, i, i, DCP_DER, 567); dc_pfmt_inter(d, i, i, DCI_MULT, 200);
    i = par(d, "Interlineado exacto de 18 pt y 6 pt antes.", DCE_NORMAL); dc_pfmt_inter(d, i, i, DCI_EXACTO, 360); dc_pfmt_pon(d, i, i, DCP_ANTES, 120);
    i = par(d, "Interlineado minimo de 20 pt, sin partir.", DCE_NORMAL); dc_pfmt_inter(d, i, i, DCI_MINIMO, 400); dc_pfmt_marca(d, i, i, DCM_ENTERO, 1);
    i = par(d, "Capitulo\tPagina", DCE_NORMAL); dc_pfmt_tab(d, i, i, 4536, DCT_DER, DCR_PUNTOS);
    i = par(d, "Nombre\tCentro\tImporte\t12,50", DCE_NORMAL);
    dc_pfmt_tab(d, i, i, 2268, DCT_IZQ, DCR_NADA); dc_pfmt_tab(d, i, i, 4536, DCT_CENTRO, DCR_GUIONES); dc_pfmt_tab(d, i, i, 7371, DCT_DECIMAL, DCR_RAYA);
    i = par(d, "En una pagina nueva.", DCE_NORMAL); dc_pfmt_marca(d, i, i, DCM_SALTO, 1);
    i = par(d, "Elemento de lista con sangria propia", DCE_VINETA); dc_pfmt_pon(d, i, i, DCP_IZQ, 851); dc_pfmt_pon(d, i, i, DCP_PRI, -284);
    i = par(d, "Cita con la sangria derecha a 0 (puesta)", DCE_CITA); dc_pfmt_pon(d, i, i, DCP_DER, 0);
    i = par(d, "Justificado con 0,5 cm a cada lado y sangria de 0,75 cm en la primera linea: un parrafo algo mas largo para que tenga varias lineas.", DCE_NORMAL);
    dc_alin(d, i, i, DCA_JUST); dc_pfmt_pon(d, i, i, DCP_IZQ, 284); dc_pfmt_pon(d, i, i, DCP_DER, 284); dc_pfmt_pon(d, i, i, DCP_PRI, 425);
    i = par(d, "Normal, sin nada.", DCE_NORMAL);
}
static void vuelca(const struct dc_doc *d, int vale)
{
    for (uint32_t i = 0; i < d->np; i++) {
        const struct dc_par *p = &d->p[i]; struct dc_pfmt ef; const struct dc_pfmt *f = &p->pf;
        if (vale) { dc_pfmt_efectivo(p, &ef); ef.pon = 0; f = &ef; }
        printf("%u|%u|%s|%u,%u,%u,%d,%d,%d,%u,%u,%u", p->estilo, p->alin, p->t, f->pon, f->marcas, f->inter_modo, f->izq, f->der, f->pri, f->antes, f->despues, f->inter);
        for (uint32_t k = 0; k < f->ntab; k++) printf("%s%d/%u/%u", k ? " " : ";", f->tab[k].pos, f->tab[k].tipo, f->tab[k].relleno);
        putchar('\n');
    }
}
int main(int argc, char **argv)
{
    struct dc_doc d; char err[200];
    if (argc == 3 && !strcmp(argv[1], "demo")) { demo(&d); int r = escribe(&d, argv[2]); dc_libera(&d); return r; }
    if (argc >= 3 && (!strcmp(argv[1], "lee") || !strcmp(argv[1], "vale"))) {
        uint32_t n = 0; uint8_t *b = lee(argv[2], &n); if (!b) { fprintf(stderr, "no puedo leer %s\n", argv[2]); return 2; }
        int t = dc_formato_de(b, n, argv[2]); if (!t) { free(b); fprintf(stderr, "formato desconocido\n"); return 1; }
        int r = dc_lee_archivo(&d, b, n, t, err, sizeof err); free(b);
        if (r) { fprintf(stderr, "error %d: %s\n", r, err); dc_libera(&d); return 1; }
        vuelca(&d, argv[1][0] == 'v'); dc_libera(&d); return 0;
    }
    fprintf(stderr, "uso: doc_cli_439 demo|lee ...\n"); return 2;
}
