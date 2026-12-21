/* SOMA_935_ODT_COMENTARIOS: los comentarios del Procesador de textos (934) en ODT (LibreOffice): office:annotation donde empieza
 * el tramo (autor, fecha y texto) y office:annotation-end donde acaba; resuelto, loext:resolved. Ida y vuelta, y uno escrito como
 * LibreOffice: un comentario de un punto (sin fin), uno resuelto y uno de dos parrafos. */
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

int main(void)
{
    /* ida y vuelta */
    struct dc_doc w; dc_nuevo(&w);
    dc_inserta(&w, P(0, 0), "Primero con nota\nSegundo parrafo aqui", 37, 0);
    int c1 = dc_com_nuevo(&w, "Linea uno\nLinea <dos> & tres", 28, "Ana Ruiz", "2026-12-21T10:00:00Z");
    int c2 = dc_com_nuevo(&w, "Resuelto", 8, "", "");
    dc_com_pon(&w, P(0, 8), P(1, 7), c1);
    dc_com_pon(&w, P(1, 15), P(1, 19), c2); w.com[c2].hecho = 1;
    uint32_t nz = 0; uint8_t *z = dc_escribe_odt(&w, "prueba", &nz);
    CK(z && nz, "se escribe el ODT");
    if (z) {
        uint32_t l1 = 0; char *c = (char *)zr_lee(z, nz, "content.xml", &l1);
        CK(c && strstr(c, "<office:annotation office:name=\"__Annotation__0\">") && strstr(c, "<office:annotation-end office:name=\"__Annotation__0\"/>"), "las marcas");
        CK(c && strstr(c, "<dc:creator>Ana Ruiz</dc:creator>") && strstr(c, "<dc:date>2026-12-21T10:00:00</dc:date>") && strstr(c, "<text:p>Linea &lt;dos&gt; &amp; tres</text:p>"), "autor, fecha (sin la Z) y texto escapado, una linea por parrafo");
        CK(c && strstr(c, "office:name=\"__Annotation__1\" loext:resolved=\"true\"") && strstr(c, "<dc:creator>SOMA</dc:creator>"), "resuelto, y el de SOMA");
        CK(c && strstr(c, "xmlns:loext="), "el espacio de nombres de loext");
        if (c) { char *a1 = strstr(c, "office:name=\"__Annotation__0\""), *p2 = strstr(c, "Segundo"), *e1 = strstr(c, "annotation-end office:name=\"__Annotation__0\""); CK(a1 && p2 && e1 && a1 < p2 && p2 < e1, "de un parrafo al otro"); }
        free(c);
        struct dc_doc r; char err[200];
        CK(dc_lee_archivo(&r, z, nz, DCF_ODT, err, sizeof err) == 0, "se lee");
        int l[4]; uint32_t nr = dc_com_lista(&r, l, 4); struct dc_pos a, b;
        CK(nr == 2, "dos comentarios");
        if (nr == 2) {
            CK(!strcmp(r.com[l[0]].t, "Linea uno\nLinea <dos> & tres") && !strcmp(r.com[l[0]].autor, "Ana Ruiz") && !strcmp(r.com[l[0]].fecha, "2026-12-21T10:00:00"), "texto, autor y fecha");
            CK(dc_com_rango(&r, l[0], &a, &b) && a.p == 0 && a.o == 8 && b.p == 1 && b.o == 7, "el mismo tramo, de un parrafo al otro");
            CK(dc_com_rango(&r, l[1], &a, &b) && a.p == 1 && a.o == 15 && b.o == 19 && r.com[l[1]].hecho == 1, "el segundo, resuelto");
            CK(!strcmp(r.p[0].t, "Primero con nota") && !strcmp(r.p[1].t, "Segundo parrafo aqui"), "el texto, sin el de los comentarios");
        }
        dc_libera(&r); free(z);
    }
    dc_libera(&w);
    /* uno escrito como LibreOffice */
    static const char C[] = "<?xml version=\"1.0\" encoding=\"UTF-8\"?><office:document-content xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\""
        " xmlns:text=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\" xmlns:dc=\"http://purl.org/dc/elements/1.1/\" xmlns:loext=\"urn:org:documentfoundation:names:experimental:office:xmlns:loext:1.0\">"
        "<office:body><office:text>"
        "<text:p text:style-name=\"Standard\">Hola <office:annotation><dc:creator>Eva</dc:creator><dc:date>2026-11-02T09:15:42.123456789</dc:date><text:p>de un punto</text:p></office:annotation>mundo bonito</text:p>"
        "<text:p text:style-name=\"Standard\">Otra <office:annotation office:name=\"__Annotation__9_1\" loext:resolved=\"true\"><dc:creator>Leo</dc:creator><text:p>uno</text:p><text:p>dos</text:p></office:annotation>frase<office:annotation-end office:name=\"__Annotation__9_1\"/> final</text:p>"
        "</office:text></office:body></office:document-content>";
    static const char M[] = "application/vnd.oasis.opendocument.text";
    struct zw *zz = zw_nuevo();
    zw_pon(zz, "mimetype", (const uint8_t *)M, sizeof M - 1, 0);
    zw_pon(zz, "content.xml", (const uint8_t *)C, sizeof C - 1, 1);
    uint32_t nn = 0; uint8_t *zip = zw_cierra(zz, &nn);
    struct dc_doc lo; char err[200];
    CK(zip && dc_lee_archivo(&lo, zip, nn, DCF_ODT, err, sizeof err) == 0, "se lee el de LibreOffice");
    if (zip) {
        int l[4]; uint32_t nr = dc_com_lista(&lo, l, 4); struct dc_pos a, b;
        CK(nr == 2, "sus dos comentarios");
        CK(lo.np >= 2 && !strcmp(lo.p[0].t, "Hola mundo bonito") && !strcmp(lo.p[1].t, "Otra frase final"), "el texto, sin el de los comentarios");
        if (nr == 2) {
            CK(!strcmp(lo.com[l[0]].t, "de un punto") && !strcmp(lo.com[l[0]].autor, "Eva") && !strncmp(lo.com[l[0]].fecha, "2026-11-02T09:15:42", 19), "el de un punto: texto, autor y fecha");
            CK(dc_com_rango(&lo, l[0], &a, &b) && a.p == 0 && a.o == 5 && b.o == 10, "el de un punto: sobre la palabra de detras");
            CK(!strcmp(lo.com[l[1]].t, "uno\ndos") && lo.com[l[1]].hecho == 1, "el de dos parrafos, resuelto");
            CK(dc_com_rango(&lo, l[1], &a, &b) && a.p == 1 && a.o == 5 && b.o == 10, "su tramo");
        }
        dc_libera(&lo); free(zip);
    }
    printf("test_odt_comentarios_935: %d bien, %d fallos\n", n - fallos, fallos);
    return fallos ? 1 : 0;
}
