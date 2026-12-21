/* SOMA_934_COMENTARIOS: comentarios en el Procesador de textos. Un comentario es un campo del atributo de los caracteres (com) y
 * una tabla de textos en el documento. Aqui: el modelo (poner, quitar, buscar, seguir al texto al editar, copiar el documento),
 * guardar y leer "SOMA-DOC 9", y que pegar otro documento no trae sus comentarios. */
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
static int fallos = 0, n = 0;
#define CK(c, m) do { ++n; if (!(c)) { ++fallos; printf("FALLO %d: %s\n", __LINE__, m); } } while (0)
static struct dc_pos P(uint32_t p, uint32_t o) { struct dc_pos x = { p, o }; return x; }

static int com_de(const struct dc_doc *d, uint32_t p, uint32_t o) { return dc_atr_de(d, d->p[p].f[o])->com; }

static char *guarda(const struct dc_doc *d, uint32_t *largo)
{
    uint32_t cap = dc_serializa_tam(d); char *s = (char *)malloc(cap + 1);
    *largo = dc_serializa(d, s, cap); return s;
}

int main(void)
{
    struct dc_doc d; dc_nuevo(&d);
    dc_inserta(&d, P(0, 0), "uno dos tres cuatro", 19, 0);
    int k = dc_com_nuevo(&d, "Revisar esto", 12, "Ana", "2026-12-21T10:00:00Z");
    CK(k == 0 && d.ncom == 1 && !strcmp(d.com[0].t, "Revisar esto") && !strcmp(d.com[0].autor, "Ana"), "nuevo comentario");
    CK(dc_com_pon(&d, P(0, 4), P(0, 7), k) == 1, "sobre \"dos\"");
    CK(com_de(&d, 0, 3) == 0 && com_de(&d, 0, 4) == 1 && com_de(&d, 0, 6) == 1 && com_de(&d, 0, 7) == 0, "solo esos caracteres");
    struct dc_pos a, b;
    CK(dc_com_rango(&d, k, &a, &b) && a.o == 4 && b.o == 7, "su tramo");
    CK(dc_com_en(&d, P(0, 5)) == 1 && dc_com_en(&d, P(0, 7)) == 1 && dc_com_en(&d, P(0, 9)) == 0, "el de una posicion (y justo detras)");
    /* sigue al texto */
    dc_inserta(&d, P(0, 0), "Ya ", 3, 0);
    CK(dc_com_rango(&d, k, &a, &b) && a.o == 7 && b.o == 10, "escribir delante lo corre");
    dc_inserta(&d, P(0, 8), "XX", 2, dc_formato_en(&d, P(0, 8)));
    CK(dc_com_rango(&d, k, &a, &b) && a.o == 7 && b.o == 12, "escribir dentro lo alarga");
    dc_parte(&d, P(0, 9));
    CK(dc_com_rango(&d, k, &a, &b) && a.p == 0 && a.o == 7 && b.p == 1 && b.o == 3, "partir el parrafo: de un parrafo al otro");
    dc_borra(&d, P(0, 9), P(1, 0));
    CK(dc_com_rango(&d, k, &a, &b) && a.o == 7 && b.o == 12, "y unirlo otra vez");
    /* quitar el formato no lo quita */
    dc_formato(&d, P(0, 0), P(0, 20), DCF_B, 1);
    CK(dc_aplica(&d, P(0, 0), P(0, 20), 0) >= 0 && com_de(&d, 0, 8) == 1, "quitar el formato no quita el comentario");
    /* otro, y la lista por orden */
    int k2 = dc_com_nuevo(&d, "Y esto", 6, "Luis", "");
    dc_com_pon(&d, P(0, 0), P(0, 2), k2);
    int l[4]; CK(dc_com_lista(&d, l, 4) == 2 && l[0] == k2 && l[1] == k, "lista por donde empiezan");
    /* el texto */
    CK(dc_com_texto(&d, k, "Otro\x01texto\r", 11) == 0 && !strcmp(d.com[k].t, "Otro texto\n"), "editar el texto (sin controles)");
    /* copiar el documento */
    struct dc_doc c; CK(dc_copia(&c, &d) == 0 && c.ncom == 2 && !strcmp(c.com[k].t, "Otro texto\n") && dc_com_rango(&c, k, &a, &b) && a.o == 7, "copiar el documento lleva los comentarios");
    dc_libera(&c);
    /* guardar y leer */
    d.com[k2].hecho = 1;
    uint32_t largo; char *s = guarda(&d, &largo);
    CK(largo && !memcmp(s, "SOMA-DOC 9\n", 11), "se guarda como SOMA-DOC 9");
    struct dc_doc e; int r = dc_carga(&e, s, largo);
    CK(r == 0, "se lee");
    if (!r) {
        int l2[4]; CK(dc_com_lista(&e, l2, 4) == 2, "los dos");
        CK(e.ncom == 2 && !strcmp(e.com[l2[1]].t, "Otro texto\n") && !strcmp(e.com[l2[1]].autor, "Ana") && !strcmp(e.com[l2[1]].fecha, "2026-12-21T10:00:00Z"), "texto, autor y fecha");
        CK(e.com[l2[0]].hecho == 1 && !e.com[l2[1]].hecho, "resuelto");
        CK(dc_com_rango(&e, l2[1], &a, &b) && a.o == 7 && b.o == 12 && com_de(&e, 0, 6) == 0, "el mismo tramo");
        dc_libera(&e);
    }
    /* uno que ya no esta en el texto no se guarda */
    CK(dc_com_quita(&d, k2) == 1 && dc_com_en(&d, P(0, 0)) == 0, "quitar");
    free(s); s = guarda(&d, &largo);
    r = dc_carga(&e, s, largo);
    CK(r == 0 && e.ncom == 1, "solo se guarda el que esta");
    if (!r) dc_libera(&e);
    /* uno roto: el numero del atributo, de mas */
    char *t = strstr(s, "\nA "); CK(t != 0, "hay atributos");
    if (t) { char *fin = strchr(t + 1, '\n'); if (fin && fin[-1] == '1') { fin[-1] = '7'; CK(dc_carga(&e, s, largo) != 0, "un comentario que no hay: no se lee"); } }
    free(s);
    /* sin comentarios sigue siendo el 7 u 8 de antes */
    dc_com_quita(&d, k);
    s = guarda(&d, &largo); CK(memcmp(s, "SOMA-DOC 9", 10) != 0, "sin comentarios, la version de antes"); free(s);
    /* pegar otro documento no trae sus comentarios */
    struct dc_doc o; dc_nuevo(&o); dc_inserta(&o, P(0, 0), "pegado", 6, 0);
    int ko = dc_com_nuevo(&o, "de fuera", 8, "X", ""); dc_com_pon(&o, P(0, 0), P(0, 6), ko);
    struct dc_pos fin; dc_inserta_doc(&d, P(0, 0), &o, &fin);
    CK(dc_com_en(&d, P(0, 2)) == 0, "pegar no trae comentarios de otro documento");
    dc_libera(&o);
    /* textos largos, cortados sin partir un caracter */
    char largo_t[DC_COM_TXT + 10]; memset(largo_t, 'a', sizeof largo_t); largo_t[DC_COM_TXT - 1] = '\303'; largo_t[DC_COM_TXT] = '\261';
    int kl = dc_com_nuevo(&d, largo_t, sizeof largo_t, "", "");
    CK(kl >= 0 && d.com[kl].n == DC_COM_TXT - 1, "texto largo: cortado sin partir la n");
    dc_libera(&d);
    /* Word: ida y vuelta */
    struct dc_doc w; dc_nuevo(&w);
    dc_inserta(&w, P(0, 0), "Primero con nota\nSegundo parrafo aqui", 37, 0);
    int c1 = dc_com_nuevo(&w, "Linea uno\nLinea <dos> & tres", 28, "Ana Ruiz", "2026-12-21T10:00:00Z");
    int c2 = dc_com_nuevo(&w, "Resuelto", 8, "Luis", "");
    dc_com_pon(&w, P(0, 8), P(1, 7), c1);                              /* de un parrafo al otro */
    dc_com_pon(&w, P(1, 15), P(1, 19), c2); w.com[c2].hecho = 1;
    uint32_t nz = 0; uint8_t *z = dc_escribe_docx(&w, "prueba", &nz);
    CK(z && nz, "se escribe el docx");
    if (z) {
        uint32_t l1 = 0, l2 = 0, l3 = 0; char *doc = (char *)zr_lee(z, nz, "word/document.xml", &l1), *cm = (char *)zr_lee(z, nz, "word/comments.xml", &l2), *ce = (char *)zr_lee(z, nz, "word/commentsExtended.xml", &l3);
        CK(doc && strstr(doc, "<w:commentRangeStart w:id=\"0\"/>") && strstr(doc, "<w:commentRangeEnd w:id=\"0\"/>") && strstr(doc, "<w:commentReference w:id=\"1\"/>"), "las marcas en document.xml");
        if (doc) { char *a1 = strstr(doc, "commentRangeStart w:id=\"0\""), *e1 = strstr(doc, "commentRangeEnd w:id=\"0\""), *p2 = strstr(doc, "Segundo"); CK(a1 && e1 && p2 && a1 < p2 && p2 < e1, "el primero va de un parrafo al otro"); }
        CK(cm && strstr(cm, "w:author=\"Ana Ruiz\"") && strstr(cm, "Linea &lt;dos&gt; &amp; tres") && strstr(cm, "w:date=\"2026-12-21T10:00:00Z\""), "comments.xml: autor, fecha y texto escapado");
        CK(ce && strstr(ce, "w15:done=\"1\"") && strstr(ce, "w15:done=\"0\""), "commentsExtended.xml: resuelto");
        free(doc); free(cm); free(ce);
        struct dc_doc r2; char err[200];
        CK(dc_lee_archivo(&r2, z, nz, DCF_DOCX, err, sizeof err) == 0, "se lee el docx");
        int lr[4]; uint32_t nr = dc_com_lista(&r2, lr, 4);
        CK(nr == 2, "dos comentarios");
        if (nr == 2) {
            struct dc_pos a2, b2;
            CK(!strcmp(r2.com[lr[0]].t, "Linea uno\nLinea <dos> & tres") && !strcmp(r2.com[lr[0]].autor, "Ana Ruiz") && !strcmp(r2.com[lr[0]].fecha, "2026-12-21T10:00:00Z"), "texto (dos lineas), autor y fecha");
            CK(dc_com_rango(&r2, lr[0], &a2, &b2) && a2.p == 0 && a2.o == 8 && b2.p == 1 && b2.o == 7, "el mismo tramo, de un parrafo al otro");
            CK(dc_com_rango(&r2, lr[1], &a2, &b2) && a2.p == 1 && a2.o == 15 && b2.o == 19, "el segundo, en su sitio");
            CK(r2.com[lr[1]].hecho == 1 && r2.com[lr[0]].hecho == 0, "resuelto o no");
            CK(!strcmp(r2.p[0].t, "Primero con nota") && !strcmp(r2.p[1].t, "Segundo parrafo aqui"), "el texto, sin llamadas de mas");
        }
        dc_libera(&r2); free(z);
    }
    dc_libera(&w);
    printf("test_comentarios_934: %d bien, %d fallos\n", n - fallos, fallos);
    return fallos ? 1 : 0;
}
