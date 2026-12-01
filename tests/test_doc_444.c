/* SOMA_444_TABLAS: las tablas en el nucleo del procesador de textos: crear, filas y columnas (encima, debajo, a los lados,
 * quitar), la tabla entera, anchos, bordes, encabezado y sombreado; escribir, Intro y borrar dentro (sin unir celdas, aunque se
 * borre algo que cruza la tabla), pegar una tabla fuera y dentro de otra, el texto con tabuladores, Markdown (ida y vuelta, con
 * la alineacion), "SOMA-DOC 5" (ida y vuelta; el 4 si no hay tablas; lo que se rechaza) y fuzz. Tras cada paso, dc_tablas_ok.
 *   cc ... tests/test_doc_444.c src/apps/doc_core.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "doc_core.h"

void *hj_alloc(uint32_t n) { return malloc(n ? n : 1); }
void hj_free(void *p) { free(p); }

static int fails, checks;
#define CK(c, m) do { checks++; if (!(c)) { fails++; printf("FALLO %d: %s\n", __LINE__, m); } } while (0)
static void pon(struct dc_doc *d, uint32_t p, const char *s) { struct dc_pos x = { p, d->p[p].n }; dc_inserta(d, x, s, (uint32_t)strlen(s), 0); }
static int carga(struct dc_doc *e, const char *s) { return dc_carga(e, s, (uint32_t)strlen(s)); }
static uint32_t celda(const struct dc_doc *d, uint32_t t0, uint32_t f, uint32_t c) { return dc_celda_busca(d, t0, f, c); }
static const char *txt(const struct dc_doc *d, uint32_t t0, uint32_t f, uint32_t c) { uint32_t i = celda(d, t0, f, c); return i < d->np ? d->p[i].t : "(no)"; }

int main(void)
{
    struct dc_doc d; dc_nuevo(&d);
    pon(&d, 0, "Antes de la tabla");
    struct dc_pos fin = dc_fin(&d); dc_parte(&d, fin); pon(&d, 1, "Despues");
    int t0 = dc_tabla_nueva(&d, 1, 2, 3, 9000);
    CK(t0 == 1 && d.np == 8 && dc_tablas_ok(&d), "tabla de 2 x 3 entre dos parrafos");
    const struct dc_tbl *t = dc_tabla_de(&d, 1);
    CK(t && t->ncol == 3 && t->ancho[0] == 3000 && (t->marcas & 3) == DCB_TODOS && dc_tabla_filas(&d, 1) == 2, "tres columnas de 3000, con bordes, dos filas");
    CK(d.p[1].pf.despues == 0 && d.p[1].pf.inter == 100 && (d.p[1].pf.pon & DCP_DESPUES), "las celdas nuevas, sin espacio detras");
    CK(dc_tabla_nueva(&d, 2, 1, 1, 1000) < 0 && dc_tabla_nueva(&d, 1, 1, 33, 9000) < 0 && dc_tabla_nueva(&d, 1, 0, 2, 9000) < 0, "ni dentro de otra, ni 33 columnas, ni 0 filas");
    for (int f = 0; f < 2; f++) for (int c = 0; c < 3; c++) { char s[16]; snprintf(s, sizeof s, "%c%d", 'A' + c, f + 1); pon(&d, celda(&d, 1, f, c), s); }
    CK(!strcmp(txt(&d, 1, 1, 2), "C2"), "escribir en las celdas");
    /* Intro en una celda: otro parrafo de la misma celda */
    { uint32_t i = celda(&d, 1, 0, 1); struct dc_pos x = { i, 1 }; struct dc_pos y = dc_parte(&d, x);
      CK(d.np == 9 && d.p[y.p].tabla == d.p[i].tabla && d.p[y.p].fila == 0 && d.p[y.p].col == 1 && dc_tablas_ok(&d), "Intro: un parrafo mas en la celda"); }
    /* texto: tabuladores entre celdas, saltos entre filas */
    { char b[200]; struct dc_pos a = { 0, 0 }; uint32_t n = dc_texto(&d, a, dc_fin(&d), b, sizeof b); (void)n;
      CK(!strcmp(b, "Antes de la tabla\nA1\tB 1\tC1\nA2\tB2\tC2\nDespues"), b); }
    /* borrar: lo que cruza celdas no las une */
    { struct dc_pos a = { celda(&d, 1, 0, 0), 1 }, b = { celda(&d, 1, 1, 1), 1 }; dc_borra(&d, a, b);
      CK(dc_tablas_ok(&d) && !strcmp(txt(&d, 1, 0, 0), "A") && !strcmp(txt(&d, 1, 0, 1), "") && !strcmp(txt(&d, 1, 0, 2), "") && !strcmp(txt(&d, 1, 1, 0), "") && !strcmp(txt(&d, 1, 1, 1), "2") && !strcmp(txt(&d, 1, 1, 2), "C2"), "borrar cruzando celdas"); }
    CK(d.np == 8, "la celda con dos parrafos, uno solo al vaciarla");
    { struct dc_pos a = { 0, 3 }, b = { d.np - 1, 2 }; struct dc_doc k; dc_copia(&k, &d); dc_borra(&k, a, b);
      CK(dc_tablas_ok(&k) && k.np == 8 && !strcmp(k.p[0].t, "Ant") && !strcmp(k.p[7].t, "spues"), "borrar desde fuera hasta fuera: la tabla se vacia pero queda"); dc_libera(&k); }
    /* Retroceso al principio de una celda: nada (desde el parrafo de despues de la tabla, tampoco la une) */
    { uint32_t i = celda(&d, 1, 1, 2); struct dc_pos a = { i - 1, d.p[i - 1].n }, b = { i, 0 }; dc_borra(&d, a, b); CK(dc_tablas_ok(&d) && d.np == 8, "retroceso al principio de una celda");
      struct dc_pos x = { 6, d.p[6].n }, y = { 7, 0 }; dc_borra(&d, x, y); CK(dc_tablas_ok(&d) && d.np == 8 && !strcmp(d.p[7].t, "Despues"), "el parrafo de despues no entra en la tabla"); }
    /* filas y columnas */
    int r = dc_tabla_fila(&d, celda(&d, 1, 0, 1), 1);
    CK(r == 4 && dc_tabla_filas(&d, 1) == 3 && dc_tablas_ok(&d) && !strcmp(txt(&d, 1, 2, 2), "C2") && !strcmp(txt(&d, 1, 1, 0), ""), "fila debajo de la primera");
    r = dc_tabla_fila(&d, celda(&d, 1, 0, 0), 0);
    CK(r == 1 && dc_tabla_filas(&d, 1) == 4 && dc_tablas_ok(&d) && !strcmp(txt(&d, 1, 1, 0), "A"), "fila encima de la primera");
    dc_celda_fondo(&d, celda(&d, 1, 1, 0), celda(&d, 1, 1, 2), DC_RGB(0xD9E2F3));
    r = dc_tabla_fila(&d, celda(&d, 1, 1, 0), 1);
    CK(r > 0 && d.p[r].fondo == DC_RGB(0xD9E2F3) && dc_tablas_ok(&d), "la fila nueva copia el sombreado de la de referencia");
    CK(dc_tabla_quita_fila(&d, r) == 0 && dc_tabla_filas(&d, 1) == 4 && dc_tablas_ok(&d), "quitar esa fila");
    r = dc_tabla_col(&d, celda(&d, 1, 1, 1), 1);
    t = dc_tabla_de(&d, 1);
    CK(r >= 0 && t->ncol == 4 && t->ancho[1] == 1500 && t->ancho[2] == 1500 && t->ancho[3] == 3000 && dc_tablas_ok(&d) && d.p[r].fila == 1 && d.p[r].col == 2, "columna a la derecha: la de al lado se parte en dos");
    CK(!strcmp(txt(&d, 1, 3, 3), "C2") && !strcmp(txt(&d, 1, 3, 2), ""), "las celdas de detras se corren");
    r = dc_tabla_col(&d, celda(&d, 1, 0, 0), 0);
    CK(r == 1 && dc_tabla_de(&d, 1)->ncol == 5 && dc_tablas_ok(&d) && !strcmp(txt(&d, 1, 1, 1), "A"), "columna a la izquierda de la primera");
    CK(dc_tabla_quita_col(&d, celda(&d, 1, 0, 0)) == 0 && dc_tabla_de(&d, 1)->ncol == 4 && dc_tablas_ok(&d) && !strcmp(txt(&d, 1, 1, 0), "A"), "quitar esa columna");
    /* anchos, bordes, encabezado */
    CK(dc_tabla_de(&d, 1)->ancho[0] == 1500 && dc_tabla_ancho(&d, 1, 0, 2500) && dc_tabla_de(&d, 1)->ancho[0] == 2500 && dc_tabla_de(&d, 1)->ancho[1] == 500, "ancho: la de al lado cede");
    CK(dc_tabla_ancho(&d, 1, 0, 9000) && dc_tabla_de(&d, 1)->ancho[1] == DC_COL_MIN && dc_tabla_de(&d, 1)->ancho[0] == 2716, "sin bajar de 0,5 cm");
    CK(dc_tabla_bordes(&d, 1, DCB_FUERA) && !dc_tabla_bordes(&d, 1, DCB_FUERA) && !dc_tabla_bordes(&d, 1, 7) && dc_tabla_cab(&d, 1, 1) && (dc_tabla_de(&d, 1)->marcas == (DCB_FUERA | DCT_CAB)), "bordes de fuera y fila de encabezado");
    /* SOMA-DOC 5 */
    static char b[16384];
    uint32_t n = dc_serializa(&d, b, sizeof b);
    CK(n > 0 && n <= dc_serializa_tam(&d) && !memcmp(b, "SOMA-DOC 5\nT 4 6 2716 284 1500 3000\n", 36) && strstr(b, "\nC 1 0 0 0\n") && strstr(b, "\nC 1 1 0 31056627\n"), "el 5, con la tabla y sus celdas");
    struct dc_doc e; CK(dc_carga(&e, b, n) == 0 && e.np == d.np && e.ntb == 1, "carga el 5");
    { int igual = 1; for (uint32_t i = 0; i < d.np; i++) if (strcmp(e.p[i].t, d.p[i].t) || e.p[i].tabla != (d.p[i].tabla ? 1 : 0) || e.p[i].fila != d.p[i].fila || e.p[i].col != d.p[i].col || e.p[i].fondo != d.p[i].fondo) igual = 0;
      CK(igual && !memcmp(e.tb, dc_tabla_de(&d, 1), sizeof *e.tb), "vuelve igual (la tabla, renumerada desde 1)"); }
    { static char b2[16384]; uint32_t n2 = dc_serializa(&e, b2, sizeof b2); CK(n2 == n && !memcmp(b, b2, n), "dos veces, lo mismo"); }
    dc_libera(&e);
    /* lo que se rechaza */
    CK(carga(&e, "SOMA-DOC 5\nT 2 1 3000 3000\nP 0 0 1 0\na\n0 1\nC 1 0 0 0\nP 0 0 1 0\nb\n0 1\nC 1 0 1 0\n") == 0, "una tabla de 1 x 2 bien escrita"); dc_libera(&e);
    CK(carga(&e, "SOMA-DOC 5\nT 2 1 3000 3000\nP 0 0 1 0\na\n0 1\nC 1 0 0 0\n") != 0, "le falta una celda");
    CK(carga(&e, "SOMA-DOC 5\nT 2 1 3000 3000\nP 0 0 1 0\na\n0 1\nC 1 0 1 0\nP 0 0 1 0\nb\n0 1\nC 1 0 0 0\n") != 0, "celdas desordenadas");
    CK(carga(&e, "SOMA-DOC 5\nT 1 1 3000\nP 0 0 1 0\na\n0 1\nC 1 0 0 0\nP 0 0 1 0\nb\n0 1\nP 0 0 1 0\nc\n0 1\nC 1 1 0 0\n") != 0, "la misma tabla en dos sitios");
    CK(carga(&e, "SOMA-DOC 5\nT 1 1 100\nP 0 0 1 0\na\n0 1\nC 1 0 0 0\n") != 0, "una columna mas estrecha que 0,5 cm");
    CK(carga(&e, "SOMA-DOC 5\nT 1 9 3000\nP 0 0 1 0\na\n0 1\nC 1 0 0 0\n") != 0, "unas marcas que no existen");
    CK(carga(&e, "SOMA-DOC 5\nT 1 1 3000\nP 0 0 1 0\na\n0 1\nC 2 0 0 0\n") != 0, "una tabla que no esta");
    CK(carga(&e, "SOMA-DOC 5\nT 1 1 3000\nP 0 0 1 0\na\n0 1\nC 1 0 0 5\n") != 0, "un sombreado sin la marca de puesto");
    CK(carga(&e, "SOMA-DOC 4\nT 1 1 3000\nP 0 0 1 0\na\n0 1\n") != 0, "tablas en el 4");
    CK(carga(&e, "SOMA-DOC 5\nT 33 1 3000\nP 0 0 1 0\na\n0 1\n") != 0, "33 columnas");
    /* sin tablas: el 3 o el 4, como antes */
    { struct dc_doc s3; dc_nuevo(&s3); pon(&s3, 0, "hola"); n = dc_serializa(&s3, b, sizeof b); CK(!memcmp(b, "SOMA-DOC 3\n", 11), "sin tablas, el 3"); dc_libera(&s3); }
    /* pegar: una tabla fuera de las tablas llega entera (con su definicion); dentro de una celda, aplanada */
    { struct dc_doc k; dc_copia(&k, &d);
      struct dc_pos x = { 0, 5 }; uint32_t np0 = k.np; struct dc_pos f2;
      CK(dc_inserta_doc(&k, x, &d, &f2) == 0 && dc_tablas_ok(&k) && k.ntb == 2 && k.np == np0 + d.np + 1, "pegar un documento con tabla en medio de un parrafo");
      CK(!strcmp(k.p[0].t, "Antes") && k.p[1].tabla == 0 && !strcmp(k.p[1].t, "Antes de la tabla") && k.p[2].tabla == 2, "se parte el parrafo y la tabla va entera");
      uint32_t c = celda(&k, 2, 1, 0); struct dc_pos y = { c, 0 };
      CK(dc_inserta_doc(&k, y, &d, 0) == 0 && dc_tablas_ok(&k) && k.ntb == 2, "pegar dentro de una celda: sin tabla nueva");
      dc_libera(&k); }
    /* Markdown */
    { static char md[8192]; n = dc_a_markdown(&d, md, sizeof md);
      CK(strstr(md, "|  |  |  |  |\n| --- | --- | --- | --- |\n| A |  |  |  |\n|  |  |  |  |\n|  | 2 |  | C2 |\n") != 0, md);
      struct dc_doc m; const char *src = "Texto\n\n| Nombre | Precio | Nota |\n|:---|---:|:---:|\n| **Pan** | 1,20 | a\\|b |\n| Leche | 0,95 |\n\nFin\n";
      CK(dc_de_markdown(&m, src, (uint32_t)strlen(src)) == 0 && dc_tablas_ok(&m) && m.ntb == 1 && m.np == 11, "una tabla de Markdown");
      uint32_t c0 = celda(&m, 1, 0, 0);
      CK(c0 == 1 && !strcmp(m.p[c0].t, "Nombre") && dc_atr_de(&m, m.p[c0].f[0])->fl == DCF_B && (m.tb[0].marcas & DCT_CAB), "el encabezado, en negrita y repetido");
      CK(!strcmp(txt(&m, 1, 1, 0), "Pan") && !strcmp(txt(&m, 1, 1, 2), "a|b") && !strcmp(txt(&m, 1, 2, 2), "") && m.p[celda(&m, 1, 2, 1)].alin == DCA_DER && m.p[celda(&m, 1, 0, 2)].alin == DCA_CENTRO, "celdas, barra escapada, celda que falta, alineacion");
      CK(!strcmp(m.p[10].t, "Fin") && !m.p[10].tabla, "lo de detras, fuera");
      n = dc_a_markdown(&m, md, sizeof md);
      CK(strstr(md, "| **Nombre** | **Precio** | **Nota** |\n| --- | ---: | :---: |\n| **Pan** | 1,20 | a\\|b |\n| Leche | 0,95 |  |\n") != 0, md);
      struct dc_doc m2; CK(dc_de_markdown(&m2, md, n) == 0 && m2.np == m.np && dc_tablas_ok(&m2), "ida y vuelta por Markdown"); dc_libera(&m2);
      const char *no = "| sin separacion |\n| otra |\n"; CK(dc_de_markdown(&m2, no, (uint32_t)strlen(no)) == 0 && m2.ntb == 0 && m2.np == 2, "sin la fila de guiones no es una tabla"); dc_libera(&m2);
      dc_libera(&m); }
    /* quitar la tabla */
    CK(dc_tabla_quita(&d, 3) == 0 && d.np == 2 && !d.p[0].tabla && !d.p[1].tabla && dc_tablas_ok(&d), "quitar la tabla");
    /* una tabla de una sola fila: quitar la fila la quita */
    dc_tabla_nueva(&d, 1, 1, 2, 4000); CK(dc_tabla_quita_fila(&d, 1) == 0 && d.np == 2 && dc_tablas_ok(&d), "quitar la unica fila quita la tabla");
    dc_tabla_nueva(&d, 0, 1, 1, 4000); CK(dc_tabla_quita_col(&d, 0) == 0 && d.np == 2 && dc_tablas_ok(&d), "quitar la unica columna, tambien");
    /* el documento sin nada mas que una tabla: al quitarla queda un parrafo */
    { struct dc_doc k; dc_nuevo(&k); dc_tabla_nueva(&k, 0, 2, 2, 4000); struct dc_pos x = { 4, 0 }; dc_borra(&k, x, x);
      CK(dc_tablas_ok(&k) && k.np == 5, "tabla y su parrafo vacio detras"); dc_tabla_quita(&k, 0); CK(k.np == 1 && !k.p[0].tabla, "queda el parrafo"); dc_libera(&k); }
    /* fuzz: el 5 roto */
    { struct dc_doc k; dc_nuevo(&k); pon(&k, 0, "x"); dc_tabla_nueva(&k, 1, 3, 3, 6000); for (uint32_t i = 1; i < k.np; i++) pon(&k, i, "celda");
      dc_celda_fondo(&k, 1, 3, DC_RGB(0xFF0000)); n = dc_serializa(&k, b, sizeof b); dc_libera(&k);
      srand(444);
      for (int it = 0; it < 4000; it++) {
          static char z[16384]; memcpy(z, b, n);
          int cambios = 1 + rand() % 6;
          for (int q = 0; q < cambios; q++) z[rand() % n] = "0123456789 \nTCPQAab-"[rand() % 21];
          if (dc_carga(&e, z, (uint32_t)(rand() % (n + 1))) == 0) { CK(dc_tablas_ok(&e), "lo que carga, bien formado"); dc_libera(&e); }
          if (dc_carga(&e, z, n) == 0) { CK(dc_tablas_ok(&e), "lo que carga, bien formado"); dc_libera(&e); }
      } }
    dc_libera(&d);
    printf("%s: %d comprobaciones, %d fallos\n", fails ? "MAL" : "OK", checks, fails);
    return fails != 0;
}
