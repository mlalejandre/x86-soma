/* SOMA_440_PAGINA: la pagina, el encabezado y el pie en el nucleo del procesador de textos: la pagina de siempre, los limites
 * (siempre queda texto), crear y quitar zonas, los campos, copiar (con las zonas, sin compartir memoria), "SOMA-DOC 4" (ida y
 * vuelta; sin nada de eso sigue saliendo el 3; el 3 sigue valiendo), lo que se rechaza al cargar y un fuzz (con ASan).
 *   cc ... tests/test_doc_440.c src/apps/doc_core.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "doc_core.h"

void *hj_alloc(uint32_t n) { return malloc(n ? n : 1); }
void hj_free(void *p) { free(p); }

static int fails, checks;
#define CK(c, m) do { checks++; if (!(c)) { fails++; printf("FALLO %d: %s\n", __LINE__, m); } } while (0)
static void pon(struct dc_doc *d, const char *s) { struct dc_pos x = dc_fin(d); dc_inserta(d, x, s, (uint32_t)strlen(s), 0); }
static int carga(struct dc_doc *e, const char *s) { return dc_carga(e, s, (uint32_t)strlen(s)); }

int main(void)
{
    struct dc_doc d; CK(dc_nuevo(&d) == 0, "nuevo");
    struct dc_pag g, def; dc_pag_de(&d, &g); dc_pag_defecto(&def);
    CK(dc_pag_igual(&g, &def) && g.ancho == 11906 && g.alto == 16838 && g.sup == 1417 && g.izq == 1701 && g.cab == 708 && g.inicio == 1 && !g.marcas, "la de siempre: A4, 2,5 / 3 cm");
    /* limites: siempre queda texto en la pagina */
    struct dc_pag x = g; x.ancho = 100; x.alto = 60000; x.izq = 9000; x.der = 9000; x.sup = 20000; x.inf = 20000; x.cab = 30000; x.inicio = 20000; x.marcas = 255;
    dc_pag_norma(&x);
    CK(x.ancho == DC_PAG_MIN && x.alto == DC_MAXMED && x.izq + x.der == DC_PAG_MIN - 1134 && x.sup + x.inf == DC_MAXMED - 1134 && x.cab == DC_MAXMED / 3 && x.inicio == 9999 && x.marcas == DCG_TODO, "norma: medidas en rango");
    { struct dc_pag y = x; dc_pag_norma(&y); CK(dc_pag_igual(&x, &y), "norma: no cambia lo que ya esta bien"); }
    x = g; x.ancho = 16838; x.alto = 11906;
    CK(dc_pag_pon(&d, &x) == 1 && dc_pag_pon(&d, &x) == 0, "poner la pagina: cambia una vez");
    /* zonas */
    CK(!dc_zona(&d, DCZ_CAB, 0) && dc_zona_vacia(d.zona[DCZ_CAB]), "sin encabezado");
    struct dc_doc *c = dc_zona(&d, DCZ_CAB, 1);
    CK(c && c == d.zona[DCZ_CAB] && c->np == 1 && dc_zona_vacia(c), "crear el encabezado: vacio");
    pon(c, "Informe " DC_CAMPO_PAG " de " DC_CAMPO_NPAG);
    CK(!dc_zona_vacia(c) && dc_campo(&c->p[0], 8) == DCK_PAG && dc_campo(&c->p[0], 15) == DCK_NPAG && dc_campo(&c->p[0], 9) == DCK_NADA && dc_campo(&c->p[0], 0) == DCK_NADA, "los campos");
    CK(dc_sig(&c->p[0], 8) == 11 && dc_ant(&c->p[0], 11) == 8, "un campo es un caracter");
    { struct dc_atr a; memset(&a, 0, sizeof a); a.fl = DCF_B; a.color = DC_RGB(0x1F4E79); struct dc_pos p0 = { 0, 0 }, p1 = { 0, 7 }; CK(dc_aplica(c, p0, p1, &a) == 1 && c->nat == 1, "formato en el encabezado: su propia tabla"); }
    struct dc_doc *p = dc_zona(&d, DCZ_PIE1, 1); pon(p, "Portada");
    dc_zona(&d, DCZ_PIE, 1);                                          /* vacio: no se escribe */
    x.marcas = DCG_PRIMERA; x.inicio = 7; dc_pag_pon(&d, &x);
    pon(&d, "Cuerpo");
    /* copiar: con las zonas, en memoria propia */
    struct dc_doc k; CK(dc_copia(&k, &d) == 0 && k.zona[DCZ_CAB] && k.zona[DCZ_CAB] != d.zona[DCZ_CAB] && !strcmp(k.zona[DCZ_CAB]->p[0].t, c->p[0].t) && k.pag.inicio == 7 && k.zona[DCZ_CAB]->nat == 1, "copiar con las zonas");
    dc_libera(&k);
    /* SOMA-DOC 4 */
    static char b[8192];
    uint32_t n = dc_serializa(&d, b, sizeof b);
    CK(n > 0 && n <= dc_serializa_tam(&d) && !memcmp(b, "SOMA-DOC 4\nG 16838 11906 1417 1417 1701 1701 708 708 7 1\nZ 0 ", 59), "el 4, con la pagina y las zonas");
    CK(strstr(b, "\nZ 3 ") && !strstr(b, "\nZ 1 "), "la zona vacia no se escribe");
    struct dc_doc e; CK(dc_carga(&e, b, n) == 0, "carga el 4");
    { struct dc_pag a, bb; dc_pag_de(&e, &a); dc_pag_de(&d, &bb); CK(dc_pag_igual(&a, &bb), "la pagina vuelve igual"); }
    CK(e.zona[DCZ_CAB] && !strcmp(e.zona[DCZ_CAB]->p[0].t, c->p[0].t) && e.zona[DCZ_CAB]->p[0].f[0] == DC_ATR_FIJOS && dc_atr_de(e.zona[DCZ_CAB], DC_ATR_FIJOS)->fl == DCF_B && dc_atr_de(e.zona[DCZ_CAB], DC_ATR_FIJOS)->color == DC_RGB(0x1F4E79), "el encabezado vuelve, con su formato");
    CK(e.zona[DCZ_PIE1] && !strcmp(e.zona[DCZ_PIE1]->p[0].t, "Portada") && !e.zona[DCZ_PIE] && !e.zona[DCZ_CAB1] && !strcmp(e.p[0].t, "Cuerpo"), "el pie de la primera y el cuerpo");
    { static char b2[8192]; uint32_t n2 = dc_serializa(&e, b2, sizeof b2); CK(n2 == n && !memcmp(b, b2, n), "dos veces, lo mismo"); }
    dc_libera(&e);
    /* sin pagina ni zonas: el 3 */
    struct dc_doc s3; dc_nuevo(&s3); pon(&s3, "hola"); dc_zona(&s3, DCZ_CAB, 1);
    n = dc_serializa(&s3, b, sizeof b);
    CK(n > 0 && !memcmp(b, "SOMA-DOC 3\n", 11), "sin nada de pagina: sigue el 3");
    dc_libera(&s3);
    CK(carga(&e, "SOMA-DOC 3\nP 0 0 3 0\nabc\n0 3\n") == 0 && e.np == 1 && !e.pag.ancho, "el 3 sigue valiendo"); dc_libera(&e);
    /* lo que se rechaza */
    CK(carga(&e, "SOMA-DOC 3\nG 11906 16838 1417 1417 1701 1701 708 708 1 0\nP 0 0 3 0\nabc\n0 3\n") != 0, "la G en el 3");
    CK(carga(&e, "SOMA-DOC 4\nG 100 16838 1417 1417 1701 1701 708 708 1 0\nP 0 0 3 0\nabc\n0 3\n") != 0, "una pagina fuera de rango");
    CK(carga(&e, "SOMA-DOC 4\nG 11906 16838 9000 9000 1701 1701 708 708 1 0\nP 0 0 3 0\nabc\n0 3\n") != 0, "unos margenes que no dejan texto");
    CK(carga(&e, "SOMA-DOC 4\nG 11906 16838 1417 1417 1701 1701 708 708 1 2\nP 0 0 3 0\nabc\n0 3\n") != 0, "una marca que no existe");
    CK(carga(&e, "SOMA-DOC 4\nG 11906 16838 1417 1417 1701\nP 0 0 3 0\nabc\n0 3\n") != 0, "una G corta");
    CK(carga(&e, "SOMA-DOC 4\nZ 4 27\nSOMA-DOC 3\nP 0 0 1 0\na\n0 1\n\nP 0 0 3 0\nabc\n0 3\n") != 0, "una zona que no existe");
    CK(carga(&e, "SOMA-DOC 4\nZ 0 27\nSOMA-DOC 3\nP 0 0 1 0\na\n0 1\n\nZ 0 27\nSOMA-DOC 3\nP 0 0 1 0\na\n0 1\n\nP 0 0 3 0\nabc\n0 3\n") != 0, "la misma zona dos veces");
    CK(carga(&e, "SOMA-DOC 4\nZ 0 99\nSOMA-DOC 3\nP 0 0 1 0\na\n0 1\n\nP 0 0 3 0\nabc\n0 3\n") != 0, "un largo mentiroso");
    CK(carga(&e, "SOMA-DOC 4\nZ 0 26\nSOMA-DOC 3\nP 0 0 1 0\na\n0 1\nXP 0 0 3 0\nabc\n0 3\n") != 0, "sin el salto detras de la zona");
    CK(carga(&e, "SOMA-DOC 4\nZ 0 71\nSOMA-DOC 4\nG 11906 16838 1417 1417 1701 1701 708 708 1 0\nP 0 0 1 0\na\n0 1\n\nP 0 0 3 0\nabc\n0 3\n") != 0, "una zona con su propia pagina");
    CK(carga(&e, "SOMA-DOC 4\nZ 0 52\nSOMA-DOC 4\nZ 0 0\n\nP 0 0 1 0\na\n0 1\n\nP 0 0 3 0\nabc\n0 3\n") != 0, "una zona con zonas");
    CK(carga(&e, "SOMA-DOC 4\nZ 0 27\nSOMA-DOC 3\nP 0 0 1 0\na\n0 1\n\nP 0 0 3 0\nabc\n0 3\n") == 0 && e.zona[DCZ_CAB] && !strcmp(e.zona[DCZ_CAB]->p[0].t, "a"), "una zona bien escrita a mano"); dc_libera(&e);
    CK(carga(&e, "SOMA-DOC :\nP 0 0 3 0\nabc\n0 3\n") != 0, "el de despues del 9 no existe (el 6 es el de las imagenes, desde el 445, el 7 el de los vinculos, desde el 455, el 8 el de las notas, desde el 459, y el 9 el de los comentarios, desde el 934)");
    CK(carga(&e, "SOMA-DOC 9\nP 0 0 3 0\nabc\n0 3\n") == 0, "el 9 vale (SOMA_934_COMENTARIOS: sin comentarios, como el 8)"); dc_libera(&e);
    /* fuzz: el 4 roto */
    n = dc_serializa(&d, b, sizeof b);
    srand(440);
    for (int it = 0; it < 4000; it++) {
        static char z[8192]; memcpy(z, b, n);
        int cambios = 1 + rand() % 8;
        for (int q = 0; q < cambios; q++) z[rand() % n] = "0123456789 \nGZPQAab-"[rand() % 21];
        if (dc_carga(&e, z, (uint32_t)(rand() % (n + 1))) == 0) dc_libera(&e);
        if (dc_carga(&e, z, n) == 0) dc_libera(&e);
    }
    CK(1, "fuzz sin romperse");
    dc_zona_quita(&d, DCZ_CAB); CK(!d.zona[DCZ_CAB], "quitar el encabezado");
    dc_libera(&d);
    printf("%s: %d comprobaciones, %d fallos\n", fails ? "MAL" : "OK", checks, fails);
    return fails != 0;
}
