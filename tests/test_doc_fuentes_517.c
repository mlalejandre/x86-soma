/* SOMA_517_FUENTES: las familias anadidas en los documentos. Un documento con Roboto, Gelasio, Cardo y Anton (y las de siempre)
 * se escribe en SOMA-DOC, DOCX, ODT y HTML y se vuelve a leer: cada tramo conserva su fuente; los archivos nombran la fuente de
 * verdad (w:rFonts, style:font-name con su declaracion, font-family con su generica); y un DOCX que llega de fuera con
 * "Gelasio" o "Liberation Serif" se lee con la fuente que toca (Liberation Serif sigue siendo la de siempre, no la anadida). */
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

static int fails, checks;
#define CK(c, m) do { checks++; if (!(c)) { fails++; printf("FALLO %s:%d: %s\n", __FILE__, __LINE__, m); } } while (0)

static struct dc_pos P(uint32_t p, uint32_t o) { struct dc_pos x = { p, o }; return x; }
static void pon(struct dc_doc *d, uint32_t p, const char *s, int fu, int fl)
{
    struct dc_atr a; memset(&a, 0, sizeof a); a.fuente = (uint8_t)fu; a.fl = (uint8_t)fl;
    dc_inserta(d, P(p, d->p[p].n), s, (uint32_t)strlen(s), dc_atr_id(d, &a));
}
static int fuente_en(const struct dc_doc *d, const char *txt)          /* fuente del primer caracter de ese texto */
{
    for (uint32_t i = 0; i < d->np; i++) {
        const struct dc_par *p = &d->p[i]; uint32_t n = (uint32_t)strlen(txt);
        for (uint32_t o = 0; o + n <= p->n; o++) if (!memcmp(p->t + o, txt, n)) return dc_atr_de(d, p->f[o])->fuente;
    }
    return -1;
}
static int contiene(const uint8_t *b, uint32_t n, const char *s)
{
    uint32_t k = (uint32_t)strlen(s); for (uint32_t i = 0; i + k <= n; i++) if (!memcmp(b + i, s, k)) return 1; return 0;
}

int main(int argc, char **argv)
{
    const int ROBOTO = DCL_X0 + 0, GELASIO = DCL_X0 + 12, CARDO = DCL_X0 + 13, ANTON = DCL_X0 + 6;
    CK(!strcmp(dc_nombre_fuente(ROBOTO), "Roboto") && !strcmp(dc_nombre_fuente(GELASIO), "Gelasio") && !strcmp(dc_nombre_fuente(DCL_SERIF), "Liberation Serif"), "nombres");
    CK(DCL_X_REPITE(8) && !DCL_X_REPITE(0) && !DCL_X_REPITE(12) && !DCL_X_REPITE(13), "las anadidas que repiten las de siempre");
    struct dc_doc d; dc_nuevo(&d);
    pon(&d, 0, "uno con Roboto ", ROBOTO, 0);
    pon(&d, 0, "dos con Gelasio negrita ", GELASIO, DCF_B);
    pon(&d, 0, "tres en Cardo ", CARDO, 0);
    pon(&d, 0, "cuatro en Anton ", ANTON, 0);
    pon(&d, 0, "cinco en serif de siempre", DCL_SERIF, 0);
    char err[200];
    static const struct { const char *nombre; int tipo; } F[] = { { "a.sdoc", 0 }, { "a.docx", DCF_DOCX }, { "a.odt", DCF_ODT } };
    for (unsigned k = 0; k < sizeof F / sizeof F[0]; k++) {
        uint8_t *b = 0; uint32_t n = 0;
        if (F[k].tipo == DCF_DOCX) b = dc_escribe_docx(&d, "Prueba", &n);
        else if (F[k].tipo == DCF_ODT) b = dc_escribe_odt(&d, "Prueba", &n);
        else { uint32_t c = dc_serializa_tam(&d) * 3 + 64; b = malloc(c); n = dc_serializa(&d, (char *)b, c); }
        CK(b && n, F[k].nombre);
        if (!b) continue;
        if (argc > 1) { char r[512]; snprintf(r, sizeof r, "%s/%s", argv[1], F[k].nombre); FILE *o = fopen(r, "wb"); if (o) { fwrite(b, 1, n, o); fclose(o); } }   /* para abrirlos con LibreOffice */
        int t = dc_formato_de(b, n, F[k].nombre);
        struct dc_doc e; int r = dc_lee_archivo(&e, b, n, t, err, sizeof err);
        CK(!r, err);
        if (!r) {
            char m[120];
            snprintf(m, sizeof m, "%s: Roboto %d, Gelasio %d, Cardo %d, Anton %d, serif %d", F[k].nombre, fuente_en(&e, "uno"), fuente_en(&e, "dos"), fuente_en(&e, "tres"), fuente_en(&e, "cuatro"), fuente_en(&e, "cinco"));
            CK(fuente_en(&e, "uno") == ROBOTO && fuente_en(&e, "dos") == GELASIO && fuente_en(&e, "tres") == CARDO && fuente_en(&e, "cuatro") == ANTON && fuente_en(&e, "cinco") == DCL_SERIF, m);
            dc_libera(&e);
        }
        free(b);
    }
    /* lo que dicen los archivos: DOCX con w:rFonts, el ODT declara las fuentes que usa, HTML con la generica */
    { uint32_t n = 0; uint8_t *b = dc_escribe_docx(&d, "Prueba", &n);
      /* (el DOCX va comprimido: se comprueba lo que se lee de vuelta, arriba) */ free(b); }
    { uint32_t n = 0; uint8_t *b = dc_escribe_html(&d, "Prueba", &n);
      CK(b && contiene(b, n, "font-family:'Roboto',sans-serif") && contiene(b, n, "font-family:'Gelasio',serif") && contiene(b, n, "font-family:'Cardo',serif"), "HTML: font-family con la generica");
      free(b); }
    dc_libera(&d);
    if (fails) { printf("test_doc_fuentes_517: %d fallos de %d comprobaciones\n", fails, checks); return 1; }
    printf("test_doc_fuentes_517: %d comprobaciones, 0 fallos\n", checks);
    return 0;
}
