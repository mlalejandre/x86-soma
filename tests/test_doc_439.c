/* SOMA_439_PARRAFO: formato de parrafo en el nucleo (doc_core.c): lo del estilo y lo puesto, cambiar en un tramo de parrafos,
 * tabulaciones (orden, sin repetir, quitar), Intro (sigue el formato, no el salto), pegar, copiar, "SOMA-DOC 3" (ida y vuelta, el 2
 * sigue valiendo, lineas Q rotas o desordenadas, fuzz). */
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
static struct dc_pfmt EF(const struct dc_doc *d, uint32_t i) { struct dc_pfmt f; dc_pfmt_efectivo(&d->p[i], &f); return f; }

int main(void)
{
    struct dc_doc d; dc_nuevo(&d);
    dc_inserta(&d, P(0, 0), "uno\ndos\ntres\ncuatro", 19, 0);
    CK(d.np == 4, "cuatro parrafos");
    /* lo del estilo */
    struct dc_pfmt f = EF(&d, 0);
    CK(f.pon == 0 && f.izq == 0 && f.despues == 120 && f.inter_modo == DCI_MULT && f.inter == 115, "normal: 6 pt despues, 1,15");
    dc_estilo(&d, 1, 1, DCE_VINETA); f = EF(&d, 1); CK(f.izq == 720 && f.pri == -360 && f.despues == 40, "vinetas: 1,27 cm con francesa");
    dc_estilo(&d, 1, 1, DCE_CITA); f = EF(&d, 1); CK(f.izq == 567 && f.der == 567 && f.antes == 120, "cita: 1 cm a cada lado");
    dc_estilo(&d, 1, 1, DCE_NORMAL);
    /* poner, en un tramo */
    CK(dc_pfmt_pon(&d, 1, 2, DCP_IZQ, 1134) == 1 && EF(&d, 1).izq == 1134 && EF(&d, 2).izq == 1134 && EF(&d, 3).izq == 0, "sangria izquierda en dos");
    CK(dc_pfmt_pon(&d, 1, 2, DCP_IZQ, 1134) == 0, "lo mismo: sin cambios");
    CK(dc_pfmt_pon(&d, 2, 1, DCP_PRI, -567) == 1 && EF(&d, 1).pri == -567, "tramo al reves; francesa");
    dc_estilo(&d, 1, 1, DCE_T1); f = EF(&d, 1); CK(f.izq == 1134 && f.antes == 240, "lo puesto manda; lo demas, del estilo nuevo");
    dc_estilo(&d, 1, 1, DCE_NORMAL);
    CK(dc_pfmt_inter(&d, 0, 0, DCI_EXACTO, 360) && EF(&d, 0).inter_modo == DCI_EXACTO && EF(&d, 0).inter == 360, "interlineado exacto");
    CK(dc_pfmt_inter(&d, 0, 0, DCI_MULT, 5000) && EF(&d, 0).inter == 1000, "multiplo con tope (10)");
    CK(dc_pfmt_inter(&d, 0, 0, DCI_MULT, 1) && EF(&d, 0).inter == 25, "y con suelo");
    CK(dc_pfmt_pon(&d, 0, 0, DCP_IZQ, 99999) && EF(&d, 0).izq == DC_MAXMED, "medida con tope");
    CK(dc_pfmt_pon(&d, 0, 0, DCP_ANTES, -5) && EF(&d, 0).antes == 0, "espacio negativo: 0");
    CK(dc_pfmt_marca(&d, 2, 3, DCM_SALTO | DCM_JUNTO, 1) && (d.p[3].pf.marcas & DCM_JUNTO) && (d.p[2].pf.marcas & DCM_SALTO), "marcas");
    CK(dc_pfmt_marca(&d, 2, 3, DCM_JUNTO, 0) && d.p[3].pf.marcas == DCM_SALTO, "quitar una marca");
    /* tabulaciones: en orden, sin repetir, como mucho 16 */
    dc_pfmt_tab(&d, 3, 3, 4536, DCT_DER, DCR_PUNTOS); dc_pfmt_tab(&d, 3, 3, 1134, DCT_IZQ, 0); dc_pfmt_tab(&d, 3, 3, 2268, DCT_CENTRO, DCR_GUIONES);
    f = d.p[3].pf; CK(f.ntab == 3 && f.tab[0].pos == 1134 && f.tab[1].pos == 2268 && f.tab[2].pos == 4536 && f.tab[2].relleno == DCR_PUNTOS, "en orden");
    dc_pfmt_tab(&d, 3, 3, 2268, DCT_DECIMAL, 0); f = d.p[3].pf; CK(f.ntab == 3 && f.tab[1].tipo == DCT_DECIMAL, "la misma posicion: se cambia");
    CK(dc_pfmt_quita_tab(&d, 3, 3, 2268 + 40) && d.p[3].pf.ntab == 2, "quitar (con 1 mm de margen)");
    for (int k = 0; k < 30; k++) dc_pfmt_tab(&d, 3, 3, 100 + k * 300, DCT_IZQ, 0);
    CK(d.p[3].pf.ntab == DC_MAXTAB, "como mucho 16");
    { struct dc_pfmt g; memset(&g, 0, sizeof g); g.ntab = 3; g.tab[0].pos = 500; g.tab[1].pos = 100; g.tab[2].pos = 500; g.tab[2].tipo = 9; g.pon = 0; g.izq = 77; dc_pfmt_norma(&g);
      CK(g.ntab == 2 && g.tab[0].pos == 100 && g.tab[1].pos == 500 && g.izq == 0, "normalizar: orden, repetidas fuera, lo no puesto a 0"); }
    /* Intro: el parrafo nuevo sigue con el formato, pero no con el salto de pagina */
    struct dc_pos x = dc_parte(&d, dc_fin(&d));
    CK(d.np == 5 && d.p[4].pf.ntab == DC_MAXTAB && !(d.p[4].pf.marcas & DCM_SALTO), "Intro: formato si, salto no");
    /* copiar y pegar */
    struct dc_doc c; CK(dc_copia(&c, &d) == 0 && dc_pfmt_igual(&c.p[1].pf, &d.p[1].pf) && dc_pfmt_igual(&c.p[3].pf, &d.p[3].pf), "copia con el formato");
    struct dc_doc o; dc_nuevo(&o); struct dc_pos fin;
    CK(dc_inserta_doc(&o, P(0, 0), &c, &fin) == 0 && o.np == c.np && dc_pfmt_igual(&o.p[0].pf, &c.p[0].pf) && dc_pfmt_igual(&o.p[3].pf, &c.p[3].pf), "pegar en un documento vacio: con el formato");
    dc_libera(&o); dc_libera(&c); (void)x;
    CK(dc_pfmt_quita(&d, 0, 4) && !d.p[0].pf.pon && !d.p[3].pf.ntab && !d.p[2].pf.marcas, "volver al estilo");
    /* SOMA-DOC 3 */
    dc_pfmt_pon(&d, 1, 1, DCP_IZQ, -284); dc_pfmt_pon(&d, 1, 1, DCP_PRI, 709); dc_pfmt_inter(&d, 1, 1, DCI_MINIMO, 300); dc_pfmt_marca(&d, 2, 2, DCM_TODO, 1);
    dc_pfmt_tab(&d, 2, 2, 3000, DCT_DECIMAL, DCR_RAYA); dc_pfmt_pon(&d, 4, 4, DCP_DESPUES, 0);
    uint32_t k = dc_serializa(&d, b, sizeof b);
    CK(k > 0 && k <= dc_serializa_tam(&d) && !memcmp(b, "SOMA-DOC 3\n", 11) && strstr(b, "\nQ 37 0 1 -284 0 709 0 0 300 0\n") && strstr(b, "\nQ 0 7 0 0 0 0 0 0 0 1 3000 3 3\n"), "serializa con Q");
    struct dc_doc e; int igual = dc_carga(&e, b, k) == 0 && e.np == d.np;
    for (uint32_t i = 0; igual && i < d.np; i++) igual = dc_pfmt_igual(&e.p[i].pf, &d.p[i].pf) && !strcmp(e.p[i].t, d.p[i].t);
    CK(igual, "carga igual"); dc_libera(&e);
    CK(dc_carga(&e, "SOMA-DOC 2\nP 0 0 3 0\nabc\n0 3\n", (uint32_t)strlen("SOMA-DOC 2\nP 0 0 3 0\nabc\n0 3\n")) == 0 && !e.p[0].pf.pon, "el 2 sigue valiendo"); dc_libera(&e);
    CK(dc_carga(&e, "SOMA-DOC 2\nP 0 0 3 0\nabc\n0 3\nQ 1 0 0 5 0 0 0 0 0 0\n", (uint32_t)strlen("SOMA-DOC 2\nP 0 0 3 0\nabc\n0 3\nQ 1 0 0 5 0 0 0 0 0 0\n")) != 0, "en el 2 no hay Q");
    CK(dc_carga(&e, "SOMA-DOC 3\nP 0 0 3 0\nabc\n0 3\nQ 1 0 0 5 0 0 0 0 0 0\n", (uint32_t)strlen("SOMA-DOC 3\nP 0 0 3 0\nabc\n0 3\nQ 1 0 0 5 0 0 0 0 0 0\n")) == 0 && e.p[0].pf.izq == 5, "en el 3 si"); dc_libera(&e);
    CK(dc_carga(&e, "SOMA-DOC 3\nP 0 0 3 0\nabc\n0 3\nQ 1 0 0 5 0 7 0 0 0 0\n", (uint32_t)strlen("SOMA-DOC 3\nP 0 0 3 0\nabc\n0 3\nQ 1 0 0 5 0 7 0 0 0 0\n")) != 0, "un valor sin su bit de puesto");
    CK(dc_carga(&e, "SOMA-DOC 3\nP 0 0 3 0\nabc\n0 3\nQ 0 0 0 0 0 0 0 0 0 2 900 0 0 100 0 0\n", (uint32_t)strlen("SOMA-DOC 3\nP 0 0 3 0\nabc\n0 3\nQ 0 0 0 0 0 0 0 0 0 2 900 0 0 100 0 0\n")) != 0, "tabulaciones desordenadas");
    CK(dc_carga(&e, "SOMA-DOC 3\nP 0 0 3 0\nabc\n0 3\nQ 0 0 0 0 0 0 0 0 0 1 900 7 0\n", (uint32_t)strlen("SOMA-DOC 3\nP 0 0 3 0\nabc\n0 3\nQ 0 0 0 0 0 0 0 0 0 1 900 7 0\n")) != 0, "tipo de tabulacion fuera");
    CK(dc_carga(&e, "SOMA-DOC 3\nP 0 0 3 0\nabc\n0 3\nQ 64 0 0 0 0 0 0 0 0 0\n", (uint32_t)strlen("SOMA-DOC 3\nP 0 0 3 0\nabc\n0 3\nQ 64 0 0 0 0 0 0 0 0 0\n")) != 0, "bits que no existen");
    CK(dc_carga(&e, "SOMA-DOC 3\nP 0 0 3 0\nabc\n0 3\nQ 32 0 0 0 0 0 0 0 5 0\n", (uint32_t)strlen("SOMA-DOC 3\nP 0 0 3 0\nabc\n0 3\nQ 32 0 0 0 0 0 0 0 5 0\n")) != 0, "multiplo por debajo del 25 %");
    CK(dc_carga(&e, "SOMA-DOC 3\nP 0 0 3 0\nabc\n0 3\nQ 1 0 0 99999 0 0 0 0 0 0\n", (uint32_t)strlen("SOMA-DOC 3\nP 0 0 3 0\nabc\n0 3\nQ 1 0 0 99999 0 0 0 0 0 0\n")) != 0, "medida fuera");
    CK(dc_carga(&e, "SOMA-DOC 3\nP 0 0 3 0\nabc\n0 3\nQ 1 0 0 5 0 0 0 0 0\n", (uint32_t)strlen("SOMA-DOC 3\nP 0 0 3 0\nabc\n0 3\nQ 1 0 0 5 0 0 0 0 0\n")) != 0, "Q corta");
    for (int r = 0; r < 4000; r++) {                              /* fuzz */
        static char z[1 << 18]; memcpy(z, b, k);
        for (int q = rand() % 6; q >= 0; q--) z[rand() % k] = "0123456789 -\nAPQab"[rand() % 18];
        if (dc_carga(&e, z, (uint32_t)(rand() % (k + 1))) == 0) dc_libera(&e);
    }
    CK(1, "fuzz sin romper");
    dc_libera(&d);
    printf("%s: %d comprobaciones, %d fallos\n", fallos ? "MAL" : "OK", n, fallos);
    return fallos != 0;
}
