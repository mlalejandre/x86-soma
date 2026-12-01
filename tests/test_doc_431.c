/* SOMA_431_FORMATO: formato de caracter del procesador de textos (doc_core.c): la tabla de atributos (fuente, tamano, color,
 * resaltado, superindice y subindice), cambiar un campo en un tramo con formatos mezclados, quitar el formato, la marca de parrafo,
 * pegar entre documentos, "SOMA-DOC 2" (ida y vuelta, el 1 sigue valiendo, fuzz) y la compactacion de la tabla.
 * Se compila con DC_MAXATR bajo para ver la compactacion. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "doc_core.h"

void *hj_alloc(uint32_t n) { return malloc(n ? n : 1); }
void hj_free(void *p) { free(p); }
static int fallos = 0, n = 0;
#define CK(c, m) do { ++n; if (!(c)) { ++fallos; printf("FALLO %d: %s\n", __LINE__, m); } } while (0)
static char b[1 << 18];
static struct dc_pos P(uint32_t p, uint32_t o) { struct dc_pos x = { p, o }; return x; }
static const struct dc_atr *A(const struct dc_doc *d, uint32_t p, uint32_t o) { return dc_atr_de(d, d->p[p].f[o]); }
static int iguales(const struct dc_doc *x, const struct dc_doc *y)    /* mismo texto, estilos y formato (por lo que vale) */
{
    if (x->np != y->np) return 0;
    for (uint32_t i = 0; i < x->np; i++) {
        const struct dc_par *a = &x->p[i], *c = &y->p[i];
        if (a->n != c->n || memcmp(a->t, c->t, a->n) || a->estilo != c->estilo || a->alin != c->alin) return 0;
        if (!dc_atr_igual(dc_atr_de(x, a->fm), dc_atr_de(y, c->fm))) return 0;
        for (uint32_t q = 0; q < a->n; q++) if (!dc_atr_igual(dc_atr_de(x, a->f[q]), dc_atr_de(y, c->f[q]))) return 0;
    }
    return 1;
}

int main(void)
{
    struct dc_doc d; dc_nuevo(&d);
    /* los 64 primeros son solo marcas: el numero es la mascara (lo de antes sigue valiendo) */
    CK(dc_atr_de(&d, DCF_B | DCF_I)->fl == (DCF_B | DCF_I) && !dc_atr_de(&d, DCF_B)->tam, "fijos");
    struct dc_atr a; memset(&a, 0, sizeof a); a.fl = DCF_U;
    CK(dc_atr_id(&d, &a) == DCF_U && d.nat == 0, "solo marcas: sin tabla");
    a.color = DC_RGB(0xC00000); a.tam = 28;
    uint16_t id = dc_atr_id(&d, &a);
    CK(id == DC_ATR_FIJOS && d.nat == 1 && dc_atr_id(&d, &a) == id, "uno nuevo, y el mismo no se repite");
    a.fl = DCF_SUP | DCF_SUB; dc_atr_norma(&a); CK(a.fl == DCF_SUP, "sup y sub a la vez: sup");
    a.tam = 9999; dc_atr_norma(&a); CK(a.tam == DC_TAM_MAX, "tamano tope");
    a.fuente = 77; dc_atr_norma(&a); CK(a.fuente == DCL_ESTILO, "fuente rara: la del estilo");
    CK(dc_atr_de(&d, 5000)->fl == 0 && !dc_atr_de(&d, 5000)->color, "uno que no existe: normal");
    /* escribir con un atributo y cambiar campos en tramos mezclados */
    dc_inserta(&d, P(0, 0), "uno dos tres cuatro", 19, 0);
    dc_formato(&d, P(0, 4), P(0, 12), DCF_B, 1);
    CK(dc_pon(&d, P(0, 0), P(0, 7), DCC_FUENTE, DCL_SERIF) == 1, "fuente en un tramo");
    CK(A(&d, 0, 0)->fuente == DCL_SERIF && A(&d, 0, 4)->fuente == DCL_SERIF && (A(&d, 0, 4)->fl & DCF_B) && A(&d, 0, 7)->fuente == 0, "la negrita se queda y la fuente se pone");
    CK(dc_pon(&d, P(0, 4), P(0, 12), DCC_TAM, 36) == 1 && A(&d, 0, 5)->tam == 36 && A(&d, 0, 9)->tam == 36 && A(&d, 0, 13)->tam == 0, "tamano");
    CK(dc_pon(&d, P(0, 4), P(0, 12), DCC_TAM, 36) == 0, "lo mismo otra vez: sin cambios");
    dc_pon(&d, P(0, 8), P(0, 12), DCC_COLOR, 0x0070C0); dc_pon(&d, P(0, 13), P(0, 19), DCC_FONDO, 0xFFFF00);
    CK(A(&d, 0, 9)->color == DC_RGB(0x0070C0) && A(&d, 0, 15)->fondo == DC_RGB(0xFFFF00), "color y resaltado");
    dc_pon(&d, P(0, 0), P(0, 3), DCC_COLOR, DC_RGB(0)); CK(A(&d, 0, 1)->color == DC_RGB(0), "el negro puesto no es automatico");
    dc_pon(&d, P(0, 13), P(0, 19), DCC_VERT, DCF_SUB); CK(A(&d, 0, 14)->fl == DCF_SUB && A(&d, 0, 14)->fondo, "subindice");
    dc_formato(&d, P(0, 13), P(0, 19), DCF_SUP, 1); CK(A(&d, 0, 14)->fl == DCF_SUP, "superindice quita el subindice");
    CK(dc_tiene(&d, P(0, 13), P(0, 19), DCF_SUP) && !dc_tiene(&d, P(0, 12), P(0, 19), DCF_SUP), "tiene superindice");
    struct dc_atr r; uint32_t mez = dc_atr_rango(&d, P(0, 4), P(0, 12), &r);
    CK(!(mez & DCC_TAM) && r.tam == 36 && (mez & DCC_FUENTE) && (mez & DCC_COLOR), "rango: el tamano es el mismo, la fuente y el color no");
    mez = dc_atr_rango(&d, P(0, 9), P(0, 9), &r); CK(!mez && r.tam == 36 && r.color == DC_RGB(0x0070C0), "rango vacio: el de antes del cursor");
    struct dc_doc g; CK(dc_copia(&g, &d) == 0 && iguales(&g, &d) && g.nat == d.nat, "copia con la tabla");
    /* quitar el formato */
    CK(dc_aplica(&g, P(0, 0), dc_fin(&g), 0) == 1, "quitar formato");
    { int limpio = 1; for (uint32_t q = 0; q < g.p[0].n; q++) if (g.p[0].f[q]) limpio = 0; CK(limpio, "todo normal"); }
    dc_libera(&g);
    /* la marca de parrafo: Intro sigue con el formato; borrarlo todo lo recuerda */
    struct dc_pos x = dc_parte(&d, dc_fin(&d));
    CK(d.np == 2 && d.p[1].n == 0 && dc_atr_de(&d, dc_formato_en(&d, x))->fl == DCF_SUP && dc_atr_de(&d, d.p[1].fm)->fondo, "parrafo nuevo con el formato del anterior");
    dc_inserta(&d, x, "z", 1, dc_formato_en(&d, x)); CK(A(&d, 1, 0)->fl == DCF_SUP, "lo escrito lo lleva");
    dc_borra(&d, P(1, 0), P(1, 1)); CK(d.p[1].n == 0 && dc_atr_de(&d, dc_formato_en(&d, P(1, 0)))->fl == DCF_SUP, "borrado entero: lo recuerda");
    struct dc_atr t36; memset(&t36, 0, sizeof t36); t36.tam = 72;
    CK(dc_aplica(&d, P(1, 0), P(1, 0), &t36) == 1 && dc_atr_de(&d, d.p[1].fm)->tam == 72, "formato en un parrafo vacio: su marca");
    /* SOMA-DOC 2: ida y vuelta */
    uint32_t k = dc_serializa(&d, b, sizeof b);
    CK(k > 0 && k <= dc_serializa_tam(&d) && !memcmp(b, "SOMA-DOC 3\n", 11), "serializa en el 3 (desde el 439)");
    struct dc_doc e; CK(dc_carga(&e, b, k) == 0 && iguales(&e, &d), "carga igual");
    dc_libera(&e);
    CK(dc_carga(&e, "SOMA-DOC 1\nP 1 2 3\nabcaba\n", 26) == 0 && e.p[0].f[1] == DCF_B && e.p[0].estilo == 1 && e.p[0].alin == 2, "el 1 sigue valiendo"); dc_libera(&e);
    /* carga rota: nunca se fia */
    CK(dc_carga(&e, "SOMA-DOC 2\nP 0 0 3 0\nabc\n64 3\n", 30) != 0, "atributo que no esta en la tabla");
    CK(dc_carga(&e, "SOMA-DOC 2\nA 1 0 0 5 0\nP 0 0 3 0\nabc\n64 3\n", 41) != 0, "color sin la marca de puesto");
    CK(dc_carga(&e, "SOMA-DOC 2\nA 1 9 0 0 0\nP 0 0 3 0\nabc\n64 3\n", 41) != 0, "fuente fuera de rango");
    CK(dc_carga(&e, "SOMA-DOC 2\nP 0 0 3 0\nabc\n0 2\n", 28) != 0, "los tramos no suman");
    CK(dc_carga(&e, "SOMA-DOC 2\nP 0 0 2 0\n\303\261\n0 1 1 1\n", 32) != 0, "un tramo que parte un caracter");
    CK(dc_carga(&e, "SOMA-DOC 2\nP 0 0 3 99\nabc\n0 3\n", 30) != 0, "marca de parrafo fuera");
    CK(dc_carga(&e, "SOMA-DOC 2\nA 1 2 24 16777216 0\nP 0 0 3 64\nabc\n64 3\n", 51) == 0 && A(&e, 0, 2)->fuente == DCL_SERIF && A(&e, 0, 0)->color == DC_RGB(0) && dc_atr_de(&e, e.p[0].fm)->tam == 24, "uno a mano bien"); dc_libera(&e);
    for (int rr = 0; rr < 4000; rr++) {                            /* fuzz: el bueno con bytes cambiados y cortado */
        static char z[1 << 18]; memcpy(z, b, k);
        for (int q = rand() % 6; q >= 0; q--) z[rand() % k] = "0123456789 \nAPab\303\261"[rand() % 17];
        if (dc_carga(&e, z, (uint32_t)(rand() % (k + 1))) == 0) dc_libera(&e);
    }
    CK(1, "fuzz sin romper");
    /* pegar entre documentos: los atributos se traducen */
    struct dc_doc o; dc_nuevo(&o);
    struct dc_atr v; memset(&v, 0, sizeof v); v.color = DC_RGB(0x00B050); v.fuente = DCL_MONO;
    dc_inserta(&o, P(0, 0), "XY", 2, dc_atr_id(&o, &v));
    struct dc_pos fin; CK(dc_inserta_doc(&o, P(0, 1), &d, &fin) == 0, "pegar");
    CK(o.p[0].t[0] == 'X' && A(&o, 0, 0)->fuente == DCL_MONO && A(&o, 0, 1)->fuente == DCL_SERIF && A(&o, 0, 6)->tam == 36 && A(&o, 0, 10)->color == DC_RGB(0x0070C0), "lo pegado vale lo mismo en el otro");
    CK(A(&o, o.np - 1, o.p[o.np - 1].n - 1)->color == DC_RGB(0x00B050), "lo de detras sigue con lo suyo");
    dc_libera(&o);
    /* Markdown: superindice y subindice */
    dc_libera(&d); dc_nuevo(&d);
    dc_inserta(&d, P(0, 0), "H2O y x2", 8, 0); dc_formato(&d, P(0, 1), P(0, 2), DCF_SUB, 1); dc_formato(&d, P(0, 7), P(0, 8), DCF_SUP, 1);
    k = dc_a_markdown(&d, b, sizeof b);
    CK(strstr(b, "H<sub>2</sub>O y x<sup>2</sup>") != 0, "a Markdown");
    CK(dc_de_markdown(&e, b, k) == 0 && iguales(&e, &d), "de Markdown"); dc_libera(&e);
    /* la tabla se compacta al llenarse (DC_MAXATR bajo en esta prueba) */
    dc_libera(&d); dc_nuevo(&d); dc_inserta(&d, P(0, 0), "abcdef", 6, 0);
    int ok = 1;
    for (uint32_t c = 1; c <= 5 * DC_MAXATR; c++) {
        dc_pon(&d, P(0, 1), P(0, 3), DCC_COLOR, c);
        if (A(&d, 0, 2)->color != DC_RGB(c) || d.nat > DC_MAXATR) { ok = 0; break; }
    }
    CK(ok, "miles de colores: la tabla no pasa del tope y el ultimo vale");
    dc_pon(&d, P(0, 4), P(0, 5), DCC_TAM, 30);
    CK(A(&d, 0, 4)->tam == 30 && A(&d, 0, 1)->color == DC_RGB(5 * DC_MAXATR), "tras compactar, todo sigue en su sitio");
    dc_libera(&d);
    printf("%s: %d comprobaciones, %d fallos\n", fallos ? "MAL" : "OK", n, fallos);
    return fallos != 0;
}
