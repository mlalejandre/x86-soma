/* SOMA_456_INDICE: el indice en el nucleo del procesador de textos: las marcas de los titulos (el texto codificado, los repetidos con
 * "#2", lo que no es un titulo), buscarlas, los nombres para DOCX y ODT, poner el indice (una linea por titulo con su nivel, su
 * vinculo, su tabulador con puntos y su pagina), rehacerlo en su sitio, las paginas, sin titulos, el indice fuera de las tablas,
 * Intro al final de una linea, las marcas de los archivos (bookmarks) y SOMA-DOC con los estilos nuevos. Sin fugas (ASan).
 *   cc ... tests/test_doc_456.c src/apps/doc_core.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "doc_core.h"

void *hj_alloc(uint32_t n) { return malloc(n ? n : 1); }
void hj_free(void *p) { free(p); }

static int fails, checks;
#define CK(c, m) do { checks++; if (!(c)) { fails++; printf("FALLO %d: %s\n", __LINE__, m); } } while (0)
static void par(struct dc_doc *d, int estilo, const char *s) { struct dc_pos x = dc_fin(d); if (d->p[x.p].n || x.p) x = dc_parte(d, x); if (d->p[x.p].n) x = dc_parte(d, x); dc_inserta(d, x, s, (uint32_t)strlen(s), 0); d->p[x.p].estilo = (uint8_t)estilo; }
static char *txt(const struct dc_doc *d, uint32_t p) { static char b[600]; uint32_t n = d->p[p].n < 590 ? d->p[p].n : 590; memcpy(b, d->p[p].t, n); b[n] = 0; return b; }
static uint16_t enl(const struct dc_doc *d, uint32_t p, uint32_t o) { return dc_atr_de(d, d->p[p].f[o])->enl; }

int main(void)
{
    struct dc_doc d; dc_nuevo(&d);
    { struct dc_pos x = { 0, 0 }; dc_inserta(&d, x, "Informe anual", 13, 0); d.p[0].estilo = DCE_T1; }
    par(&d, DCE_NORMAL, "Texto de la portada.");
    par(&d, DCE_T1, "Introducci\303\263n");
    par(&d, DCE_NORMAL, "Bla bla.");
    par(&d, DCE_T2, "Qu\303\251 es \"SOMA\" 100% <libre>");
    par(&d, DCE_T3, "Detalles");
    par(&d, DCE_T1, "Introducci\303\263n");                      /* repetido */
    par(&d, DCE_T2, "");                                          /* vacio: no cuenta */
    par(&d, DCE_NORMAL, "Fin.");
    /* --- las marcas --- */
    char a[420];
    CK(dc_ancla(&d, 0, a, sizeof a) && !strcmp(a, "#Informe%20anual"), a);
    CK(dc_ancla(&d, 2, a, sizeof a) && !strcmp(a, "#Introducci\303\263n"), "con tildes, tal cual (UTF-8)");
    CK(dc_ancla(&d, 4, a, sizeof a) && !strcmp(a, "#Qu\303\251%20es%20%22SOMA%22%20100%25%20%3Clibre%3E") && dc_url_valida(a, (uint32_t)strlen(a)), a);
    CK(dc_ancla(&d, 6, a, sizeof a) && !strcmp(a, "#Introducci\303\263n#2"), "el segundo titulo igual: #2");
    CK(!dc_ancla(&d, 1, a, sizeof a) && !dc_ancla(&d, 7, a, sizeof a) && !dc_ancla(&d, 99, a, sizeof a), "lo que no es un titulo (o vacio): sin marca");
    CK(dc_ancla_busca(&d, "#Introducci\303\263n") == 2 && dc_ancla_busca(&d, "#Introducci\303\263n#2") == 6 && dc_ancla_busca(&d, "#Detalles") == 5, "buscar la marca");
    CK(dc_ancla_busca(&d, "#No%20existe") == -1 && dc_ancla_busca(&d, "https://x.es") == -1 && dc_ancla_busca(&d, 0) == -1, "lo que no esta, -1");
    { char n1[16], n2[16], n3[16]; dc_ancla_nombre("#Detalles", n1); dc_ancla_nombre("#Detalles", n2); dc_ancla_nombre("#Detalle", n3);
      CK(strlen(n1) == 12 && !strncmp(n1, "_Toc", 4) && !strcmp(n1, n2) && strcmp(n1, n3), "el nombre para Word: _Toc + 8 cifras, siempre el mismo"); }
    /* --- poner el indice detras de la portada --- */
    uint32_t ini = 99; int n = dc_indice_pon(&d, 2, 9000, &ini);
    CK(n == 5 && ini == 2, "cinco titulos (el vacio no), en el parrafo 2");
    CK(d.p[2].estilo == DCE_IND1 && d.p[3].estilo == DCE_IND1 && d.p[4].estilo == DCE_IND2 && d.p[5].estilo == DCE_IND3 && d.p[6].estilo == DCE_IND1 && d.p[7].estilo == DCE_T1, "los niveles");
    CK(!strcmp(txt(&d, 2), "Informe anual\t0") && !strcmp(txt(&d, 4), "Qu\303\251 es \"SOMA\" 100% <libre>\t0"), "el texto y el tabulador");
    CK(d.p[2].pf.ntab == 1 && d.p[2].pf.tab[0].pos == 9000 && d.p[2].pf.tab[0].tipo == DCT_DER && d.p[2].pf.tab[0].relleno == DCR_PUNTOS, "a la derecha, con puntos");
    CK(enl(&d, 3, 0) && !strcmp(dc_url(enl(&d, 3, 0)), "#Introducci\303\263n") && enl(&d, 3, d.p[3].n - 1) == enl(&d, 3, 0), "cada linea, un vinculo a su titulo (tambien el numero)");
    CK(!strcmp(dc_url(enl(&d, 6, 0)), "#Introducci\303\263n#2"), "el repetido, al suyo");
    CK(dc_ancla_busca(&d, dc_url(enl(&d, 6, 0))) == 11 && dc_ancla_busca(&d, dc_url(enl(&d, 5, 0))) == 10, "y se encuentran (los titulos ya se han corrido)");
    { uint32_t x, y; CK(dc_indice_rango(&d, 4, &x, &y) && x == 2 && y == 6 && !dc_indice_rango(&d, 7, &x, &y), "el rango del indice"); }
    /* --- las paginas --- */
    { uint32_t pag[64]; for (int i = 0; i < 64; i++) pag[i] = 1 + (uint32_t)i / 3;
      CK(dc_indice_paginas(&d, 4, pag) == 5, "las cinco paginas, puestas");
      char e[32]; snprintf(e, sizeof e, "Detalles\t%u", pag[10]); CK(!strcmp(txt(&d, 5), e), txt(&d, 5));
      CK(enl(&d, 5, d.p[5].n - 1) == enl(&d, 5, 0), "el numero sigue en el vinculo");
      CK(dc_indice_paginas(&d, 2, pag) == 0, "otra vez: nada que cambiar"); }
    /* --- rehacerlo en su sitio: un titulo nuevo --- */
    par(&d, DCE_T2, "Anexo");
    n = dc_indice_pon(&d, 5, 9000, &ini);
    CK(n == 6 && ini == 2 && !strcmp(txt(&d, 7), "Anexo\t0") && d.p[8].estilo == DCE_T1 && !strcmp(txt(&d, 1), "Texto de la portada."), "rehecho en su sitio, con el nuevo, sin repetir");
    /* --- Intro al final de una linea: texto normal --- */
    { struct dc_pos x = { 3, d.p[3].n }; struct dc_pos y = dc_parte(&d, x); CK(d.p[y.p].estilo == DCE_NORMAL, "Intro al final de una linea del indice: normal"); dc_borra(&d, x, y); }
    /* --- SOMA-DOC con los estilos nuevos --- */
    { uint32_t c = dc_serializa_tam(&d) + 64; char *o = malloc(c); uint32_t k = dc_serializa(&d, o, c); struct dc_doc y;
      CK(k && dc_carga(&y, o, k) == 0 && y.p[2].estilo == DCE_IND1 && y.p[5].estilo == DCE_IND3 && !strcmp(dc_url(dc_atr_de(&y, y.p[3].f[0])->enl), "#Introducci\303\263n"), "SOMA-DOC: ida y vuelta");
      if (y.np) dc_libera(&y);
      free(o); }
    CK(!strcmp(dc_nombre_estilo(DCE_IND2), "\303\215ndice 2"), "el nombre del estilo");
    dc_libera(&d);
    /* --- sin titulos; y dentro de una tabla --- */
    { struct dc_doc v; dc_nuevo(&v); par(&v, DCE_NORMAL, "Solo texto.");
      CK(dc_indice_pon(&v, 0, 9000, &ini) == 0 && v.p[0].estilo == DCE_IND1 && strstr(txt(&v, 0), "No hay t"), "sin titulos: una linea que lo dice");
      dc_tabla_nueva(&v, v.np, 2, 2, 9000); struct dc_pos x = { v.np - 1, 0 }; dc_inserta(&v, x, "celda", 5, 0);
      par(&v, DCE_T1, "Titulo");
      CK(dc_indice_pon(&v, v.np - 2, 9000, &ini) == 1 && !v.p[ini].tabla && dc_tablas_ok(&v), "en una tabla no: delante de ella");
      dc_libera(&v); }
    /* --- las marcas de un archivo --- */
    { struct dc_doc v; dc_nuevo(&v); par(&v, DCE_IND1, "Uno\t1"); par(&v, DCE_T1, "Uno"); par(&v, DCE_NORMAL, "x");
      dc_pon(&v, (struct dc_pos){ 0, 0 }, (struct dc_pos){ 0, 5 }, DCC_ENL, dc_url_id("#_Toc123", 8));
      struct dc_marca m[2]; strcpy(m[0].nom, "_Toc123"); m[0].p = 1; strcpy(m[1].nom, "otra"); m[1].p = 2;
      dc_marcas_resuelve(&v, m, 2);
      CK(!strcmp(dc_url(dc_atr_de(&v, v.p[0].f[0])->enl), "#Uno"), "el vinculo a la marca de Word pasa a ser el del titulo");
      dc_libera(&v); }
    printf("%s: %d comprobaciones, %d fallos\n", fails ? "FALLO" : "OK", checks, fails);
    return fails ? 1 : 0;
}
