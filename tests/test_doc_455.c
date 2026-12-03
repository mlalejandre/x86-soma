/* SOMA_455_VINCULOS: los vinculos en el nucleo del procesador de textos: las direcciones (validas o no, lo que escribe el usuario
 * -> la direccion: www, correos, esquemas), la tabla comun (la misma direccion, el mismo numero), poner y quitar un vinculo en un
 * tramo, el vinculo del cursor, quitar el formato no lo quita, el rango mezclado, copiar y pegar (tambien en otro documento),
 * compactar los atributos, "SOMA-DOC 7" (ida y vuelta, en el encabezado y el pie, el 6 si no hay vinculos, lo que se rechaza),
 * Markdown ([texto](direccion) con las marcas dentro, los parentesis, <https://...>, lo que no es un vinculo) y fuzz. Sin fugas (ASan).
 *   cc ... tests/test_doc_455.c src/apps/doc_core.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "doc_core.h"

void *hj_alloc(uint32_t n) { return malloc(n ? n : 1); }
void hj_free(void *p) { free(p); }

static int fails, checks;
#define CK(c, m) do { checks++; if (!(c)) { fails++; printf("FALLO %d: %s\n", __LINE__, m); } } while (0)
static void pon(struct dc_doc *d, uint32_t p, const char *s) { struct dc_pos x = { p, d->p[p].n }; dc_inserta(d, x, s, (uint32_t)strlen(s), 0); }
static uint32_t ser(const struct dc_doc *d, char **o) { uint32_t c = dc_serializa_tam(d) + 64; *o = malloc(c); return dc_serializa(d, *o, c); }
static uint16_t U(const char *u) { return dc_url_id(u, (uint32_t)strlen(u)); }
static int normal(const char *u, const char *esperada) { char o[DC_URL_MAX + 1]; uint32_t n = dc_url_normal(u, (uint32_t)strlen(u), o, sizeof o); return esperada ? n && !strcmp(o, esperada) : !n; }
static uint16_t enl(const struct dc_doc *d, uint32_t p, uint32_t o) { return dc_atr_de(d, d->p[p].f[o])->enl; }
static char *md(const struct dc_doc *d) { static char o[8192]; dc_a_markdown(d, o, sizeof o); return o; }

int main(void)
{
    /* --- las direcciones --- */
    CK(dc_url_valida("https://www.ejemplo.es/a?b=1&c=2#x", 34) && dc_url_valida("mailto:ana@correo.es", 20), "validas");
    CK(!dc_url_valida("https://a b", 11) && !dc_url_valida("https://a\"b", 11) && !dc_url_valida("http://<x>", 10) && !dc_url_valida("", 0) && !dc_url_valida("a\nb", 3), "con espacios, comillas, < >, vacia o con saltos: no");
    CK(dc_url_valida("https://es.wikipedia.org/wiki/Espa\303\261a", 37) && !dc_url_valida("https://x/\303", 11) && !dc_url_valida("https://x/\200a", 11), "UTF-8: bien formado si, roto no");
    { char l[DC_URL_MAX + 10]; memset(l, 'a', sizeof l); memcpy(l, "https://", 8); CK(dc_url_valida(l, DC_URL_MAX) && !dc_url_valida(l, DC_URL_MAX + 1), "hasta DC_URL_MAX bytes"); }
    CK(normal("www.ejemplo.es", "https://www.ejemplo.es") && normal("  ejemplo.com/x  ", "https://ejemplo.com/x"), "www y un dominio: https://");
    CK(normal("ana@correo.es", "mailto:ana@correo.es") && normal("http://x.es", "http://x.es") && normal("ftp://x.es", "ftp://x.es") && normal("#capitulo2", "#capitulo2"), "correo, esquemas y marcas");
    CK(normal("hola", 0) && normal("dos palabras.es", 0) && normal("", 0) && normal("@x.es", "https://@x.es") == 1, "lo que no es una direccion");
    CK(dc_url_segura("https://x.es") && dc_url_segura("HTTP://X.ES") && dc_url_segura("mailto:a@b.es") && !dc_url_segura("javascript:alert(1)") && !dc_url_segura("file:///etc/passwd") && !dc_url_segura("#x"), "solo se abren http, https y mailto");
    uint16_t a1 = U("https://www.soma.es"), a2 = U("https://www.soma.es"), b1 = U("mailto:ana@correo.es");
    CK(a1 && a1 == a2 && b1 && b1 != a1 && !strcmp(dc_url(a1), "https://www.soma.es") && !strcmp(dc_url(0), "") && !strcmp(dc_url(60000), ""), "la tabla: la misma direccion, el mismo numero");
    CK(!U("no vale") && !dc_url_id("x", 0), "una mala: 0");

    /* --- en el texto --- */
    struct dc_doc d; dc_nuevo(&d); pon(&d, 0, "Visita la web de SOMA hoy");
    struct dc_pos x0 = { 0, 10 }, x1 = { 0, 21 };                    /* "web de SOMA" */
    CK(dc_pon(&d, x0, x1, DCC_ENL, a1) == 1, "poner el vinculo");
    CK(enl(&d, 0, 10) == a1 && enl(&d, 0, 20) == a1 && enl(&d, 0, 9) == 0 && enl(&d, 0, 21) == 0, "en su tramo y no fuera");
    { struct dc_pos a, b; CK(dc_enlace_rango(&d, (struct dc_pos){ 0, 14 }, &a, &b) == a1 && a.o == 10 && b.o == 21, "el vinculo del cursor y su tramo");
      CK(dc_enlace_rango(&d, (struct dc_pos){ 0, 21 }, &a, &b) == a1, "justo detras, tambien (el de antes)");
      CK(!dc_enlace_rango(&d, (struct dc_pos){ 0, 3 }, &a, &b), "fuera, no"); }
    dc_formato(&d, (struct dc_pos){ 0, 17 }, x1, DCF_B, 1);
    CK(enl(&d, 0, 18) == a1 && (dc_atr_de(&d, d.p[0].f[18])->fl & DCF_B), "negrita dentro del vinculo: sigue siendo vinculo");
    dc_aplica(&d, (struct dc_pos){ 0, 0 }, (struct dc_pos){ 0, d.p[0].n }, 0);
    CK(enl(&d, 0, 18) == a1 && !(dc_atr_de(&d, d.p[0].f[18])->fl & DCF_B), "quitar el formato no quita el vinculo");
    { struct dc_atr o; uint32_t m = dc_atr_rango(&d, (struct dc_pos){ 0, 5 }, (struct dc_pos){ 0, 15 }, &o); CK((m & DCC_ENL) && !o.enl, "rango con y sin vinculo: mezclado");
      m = dc_atr_rango(&d, x0, x1, &o); CK(!(m & DCC_ENL) && o.enl == a1, "todo el vinculo: el suyo"); }
    dc_pon(&d, (struct dc_pos){ 0, 17 }, x1, DCC_ENL, b1);
    CK(enl(&d, 0, 16) == a1 && enl(&d, 0, 17) == b1, "dos vinculos seguidos");
    { struct dc_pos a, b; CK(dc_enlace_rango(&d, (struct dc_pos){ 0, 12 }, &a, &b) == a1 && b.o == 17, "cada uno su tramo"); }
    /* copiar y pegar */
    struct dc_doc c; CK(dc_copia(&c, &d) == 0 && enl(&c, 0, 12) == a1 && enl(&c, 0, 18) == b1, "dc_copia: con los vinculos");
    struct dc_doc e; dc_nuevo(&e); pon(&e, 0, "Otro: ");
    { struct dc_pos f; CK(dc_inserta_doc(&e, (struct dc_pos){ 0, 6 }, &d, &f) == 0 && enl(&e, 0, 16) == a1 && enl(&e, 0, 24) == b1 && enl(&e, 0, 2) == 0, "pegado en otro documento: los mismos"); }
    dc_libera(&e); dc_libera(&c);
    /* serializar */
    { char *o; uint32_t n = ser(&d, &o); CK(n && !strncmp(o, "SOMA-DOC 7\n", 11) && strstr(o, "U https://www.soma.es\n") && strstr(o, "U mailto:ana@correo.es\n"), "SOMA-DOC 7 con sus U");
      struct dc_doc y; CK(dc_carga(&y, o, n) == 0, "se vuelve a leer");
      if (!fails) { CK(enl(&y, 0, 12) == a1 && enl(&y, 0, 18) == b1 && enl(&y, 0, 5) == 0, "con los mismos vinculos");
                    char *o2; uint32_t n2 = ser(&y, &o2); CK(n2 == n && !memcmp(o, o2, n), "y se escribe igual"); free(o2); dc_libera(&y); }
      /* lo que se rechaza */
      char *z = malloc(n + 64); struct dc_doc w;
      memcpy(z, o, n); char *u = strstr(z, "U https"); u[2] = ' '; CK(dc_carga(&w, z, n) != 0, "una direccion con un espacio: no");
      memcpy(z, o, n); u = strstr(z, "\nA "); u = strchr(u + 3, '\n'); u[-1] = '9'; CK(dc_carga(&w, z, n) != 0, "un A con una direccion que no hay: no");
      memcpy(z, o, n); z[9] = '6'; CK(dc_carga(&w, z, n) != 0, "el 7 leido como 6 (las U y el campo de mas): no");
      memcpy(z, o, n); z[9] = '9'; CK(dc_carga(&w, z, n) != 0, "el 9 no existe");   /* SOMA_459_NOTAS: el 8 es el de las notas */
      free(z); free(o); }
    { struct dc_doc v; dc_nuevo(&v); pon(&v, 0, "Sin vinculos"); dc_formato(&v, (struct dc_pos){ 0, 0 }, (struct dc_pos){ 0, 3 }, DCF_B, 1);
      char *o; uint32_t n = ser(&v, &o); CK(n && !strncmp(o, "SOMA-DOC 3\n", 11) && !strstr(o, "\nU "), "sin vinculos: como antes (no el 7)"); free(o);
      dc_pon(&v, (struct dc_pos){ 0, 4 }, (struct dc_pos){ 0, 12 }, DCC_ENL, a1); dc_pon(&v, (struct dc_pos){ 0, 4 }, (struct dc_pos){ 0, 12 }, DCC_ENL, 0);
      n = ser(&v, &o); CK(n && strncmp(o, "SOMA-DOC 7\n", 11) != 0, "puesto y quitado: tampoco"); free(o); dc_libera(&v); }
    /* en el pie */
    { struct dc_doc *pie = dc_zona(&d, DCZ_PIE, 1); pon(pie, 0, "www.soma.es"); dc_pon(pie, (struct dc_pos){ 0, 0 }, (struct dc_pos){ 0, 11 }, DCC_ENL, a1);
      char *o; uint32_t n = ser(&d, &o); struct dc_doc y;
      CK(dc_carga(&y, o, n) == 0 && y.zona[DCZ_PIE] && dc_atr_de(y.zona[DCZ_PIE], y.zona[DCZ_PIE]->p[0].f[3])->enl == a1, "el vinculo del pie de pagina, ida y vuelta");
      if (y.np) dc_libera(&y);
      free(o); }

    /* --- Markdown --- */
    { char *m = md(&d); CK(strstr(m, "Visita la [web de ](https://www.soma.es)[SOMA](mailto:ana@correo.es) hoy") != 0, "a Markdown: [texto](direccion)"); }
    { struct dc_doc v; const char *s = "Ver [la **web** de SOMA](https://www.soma.es/a_(b)) y <https://x.es/p> o [esto] y [x](no vale) fin";
      CK(dc_de_markdown(&v, s, (uint32_t)strlen(s)) == 0, "de Markdown");
      char t[300]; dc_texto(&v, (struct dc_pos){ 0, 0 }, dc_fin(&v), t, sizeof t);
      CK(!strcmp(t, "Ver la web de SOMA y https://x.es/p o [esto] y [x](no vale) fin"), t);
      uint16_t w = enl(&v, 0, 4);
      CK(w && !strcmp(dc_url(w), "https://www.soma.es/a_(b)") && enl(&v, 0, 17) == w && enl(&v, 0, 18) == 0, "[texto](direccion con parentesis)");
      CK((dc_atr_de(&v, v.p[0].f[8])->fl & DCF_B) && enl(&v, 0, 8) == w, "con negrita dentro");
      CK(enl(&v, 0, 21) && !strcmp(dc_url(enl(&v, 0, 21)), "https://x.es/p"), "<https://...>, un vinculo");
      CK(enl(&v, 0, 38) == 0 && enl(&v, 0, 48) == 0, "[esto] y una direccion que no vale: texto");
      char o[1024]; dc_a_markdown(&v, o, sizeof o);
      CK(strstr(o, "[la **web** de SOMA](https://www.soma.es/a_%28b%29)") != 0, o);
      CK(strstr(o, "\\[esto\\]") || strstr(o, "[esto]"), "el texto entre corchetes sigue ahi");
      struct dc_doc v2; CK(dc_de_markdown(&v2, o, (uint32_t)strlen(o)) == 0 && enl(&v2, 0, 4) && !strcmp(dc_url(enl(&v2, 0, 4)), "https://www.soma.es/a_%28b%29"), "y se vuelve a leer");
      char t2[300]; dc_texto(&v2, (struct dc_pos){ 0, 0 }, dc_fin(&v2), t2, sizeof t2); CK(!strcmp(t, t2), "con el mismo texto");
      dc_libera(&v2); dc_libera(&v); }
    { struct dc_doc v; const char *s = "Pega ![no](https://x.es/a.png) y ](x) [](https://x.es) ["; CK(dc_de_markdown(&v, s, (uint32_t)strlen(s)) == 0, "Markdown raro: no se rompe");
      int alguno = 0; for (uint32_t q = 0; q < v.p[0].n; q++) if (enl(&v, 0, q)) alguno = 1; CK(!alguno, "ni imagenes de fuera ni vinculos vacios"); dc_libera(&v); }

    /* --- compactar no pierde los vinculos --- */
    { struct dc_doc v; dc_nuevo(&v); pon(&v, 0, "abcdefghij");
      for (int r = 0; r < 300; r++) dc_pon(&v, (struct dc_pos){ 0, 0 }, (struct dc_pos){ 0, 10 }, DCC_COLOR, 0x01000000u | (uint32_t)r);
      dc_pon(&v, (struct dc_pos){ 0, 2 }, (struct dc_pos){ 0, 5 }, DCC_ENL, b1);
      CK(enl(&v, 0, 3) == b1 && enl(&v, 0, 6) == 0, "con muchos atributos");
      dc_libera(&v); }

    /* --- fuzz: SOMA-DOC 7 estropeado --- */
    { char *o; uint32_t n = ser(&d, &o); srand(455);
      for (int r = 0; r < 4000; r++) {
          char *z = malloc(n + 1); memcpy(z, o, n); z[n] = 0;
          int k = 1 + rand() % 4; for (int q = 0; q < k; q++) { uint32_t at = 11 + (uint32_t)rand() % (n - 11); int t = rand() % 4; z[at] = t == 0 ? (char)(rand() & 255) : t == 1 ? ' ' : t == 2 ? '\n' : (char)('0' + rand() % 10); }
          struct dc_doc y; if (dc_carga(&y, z, n) == 0) { char *o2; uint32_t n2 = ser(&y, &o2); struct dc_doc y2; if (dc_carga(&y2, o2, n2) != 0) { fails++; printf("FALLO: lo leido no se vuelve a leer (%d)\n", r); } else dc_libera(&y2); free(o2); dc_libera(&y); }
          free(z);
      }
      checks++; free(o); }
    dc_libera(&d);
    printf("%s: %d comprobaciones, %d fallos\n", fails ? "FALLO" : "OK", checks, fails);
    return fails ? 1 : 0;
}
