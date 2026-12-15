/* SOMA_820_HISTORIAL: el historial del navegador (src/apps/web_hist.c): apuntar, repetir, limite, guardar y cargar, sugerencias de
 * la barra, completar y la pagina del historial.   cc ... tests/test_web_hist_820.c src/apps/web_hist.c */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "../src/apps/web_hist.h"
static int fails, checks;
#define CK(c, ...) do { checks++; if (!(c)) { fails++; printf("FALLO %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static int madrid(int64_t m) { (void)m; return 60; }
static struct wh H, G;
static char buf[400000];
int main(void)
{
    const int64_t T = 1797292800;                                 /* 2026-12-15 00:00 UTC (+1 h en Madrid) */
    CK(!wh_apuntable("about:blank") && !wh_apuntable("data:text/html,x") && !wh_apuntable("file:///sys/inicio_web.html") && !wh_apuntable(""), "lo que no se apunta");
    CK(wh_apuntable("https://es.wikipedia.org/") && wh_apuntable("http://a.b/") && wh_apuntable("file:///usuario/a.html"), "lo que si");
    { char largo[700]; memset(largo, 'a', sizeof largo); memcpy(largo, "https://", 8); largo[699] = 0; CK(!wh_apuntable(largo), "una direccion de 700: no (estaria cortada)"); }
    wh_add(&H, "https://es.wikipedia.org/wiki/Madrid", "Madrid - Wikipedia", T + 3600 * 9);
    wh_add(&H, "https://www.rae.es/", "Real Academia Espa\303\261ola", T + 3600 * 10);
    wh_add(&H, "https://es.wikipedia.org/wiki/Le\303\263n", "Le\303\263n - Wikipedia", T + 3600 * 11);
    CK(H.n == 3 && !strcmp(H.e[0].url, "https://es.wikipedia.org/wiki/Le\303\263n"), "la ultima, la primera");
    CK(wh_add(&H, "https://www.rae.es/", "", T + 3600 * 12) && H.n == 3 && !strcmp(H.e[0].url, "https://www.rae.es/") && H.e[0].n == 2, "repetir: sube arriba y cuenta 2");
    CK(!strcmp(H.e[0].tit, "Real Academia Espa\303\261ola"), "sin titulo nuevo, conserva el que tenia");
    CK(wh_titulo(&H, "https://www.rae.es/", "RAE\tinicio") && !strcmp(H.e[0].tit, "RAE inicio"), "el titulo llega despues (sin tabuladores)");
    CK(!wh_titulo(&H, "https://www.rae.es/", "RAE inicio"), "el mismo titulo: nada cambia");
    /* sugerencias */
    int ix[WH_SUG], n = wh_sugiere(&H, "wiki", ix, WH_SUG);
    CK(n == 2, "'wiki': las dos de Wikipedia (%d)", n);
    n = wh_sugiere(&H, "rae", ix, WH_SUG);
    CK(n == 1 && !strcmp(H.e[ix[0]].url, "https://www.rae.es/"), "'rae': la RAE (sin www.)");
    n = wh_sugiere(&H, "madrid wikipedia", ix, WH_SUG);
    CK(n == 1 && strstr(H.e[ix[0]].url, "Madrid"), "dos palabras: las dos tienen que estar");
    n = wh_sugiere(&H, "es.wiki", ix, WH_SUG);
    CK(n == 2, "el principio de la direccion");
    n = wh_sugiere(&H, "   ", ix, WH_SUG);
    CK(n == 0, "solo blancos: nada");
    n = wh_sugiere(&H, "academia", ix, WH_SUG);
    CK(n == 0, "el titulo cambio a 'RAE inicio': 'academia' ya no esta");
    /* orden: la mas visitada primero */
    for (int i = 0; i < 5; i++) wh_add(&H, "https://es.wikipedia.org/wiki/Madrid", 0, T + 3600 * 13 + i);
    wh_add(&H, "https://es.wikipedia.org/wiki/Le\303\263n", 0, T + 3600 * 14);
    n = wh_sugiere(&H, "wikipedia", ix, WH_SUG);
    CK(n == 2 && strstr(H.e[ix[0]].url, "Madrid"), "la mas visitada antes que la ultima");
    /* completar */
    char c[700];
    CK(wh_completa(&H, "es.wi", c, sizeof c) && !strcmp(c, "es.wikipedia.org/"), "completa hasta el sitio: '%s'", c);
    CK(wh_completa(&H, "ES.Wi", c, sizeof c) && !strcmp(c, "ES.Wikipedia.org/"), "lo escrito se respeta: '%s'", c);
    CK(wh_completa(&H, "es.wikipedia.org/wiki/M", c, sizeof c) && !strcmp(c, "es.wikipedia.org/wiki/Madrid"), "pasado el sitio: la direccion: '%s'", c);
    CK(!wh_completa(&H, "es wi", c, sizeof c), "con blancos es una busqueda: no completa");
    CK(!wh_completa(&H, "zz", c, sizeof c) && !wh_completa(&H, "e", c, sizeof c), "nada que completar / muy corto");
    /* guardar y cargar */
    uint32_t len = wh_guarda(&H, buf, sizeof buf);
    wh_carga(&G, buf, len);
    CK(G.n == H.n, "cargar: las mismas (%d)", G.n);
    int igual = 1; for (int i = 0; i < H.n; i++) if (strcmp(G.e[i].url, H.e[i].url) || strcmp(G.e[i].tit, H.e[i].tit) || G.e[i].t != H.e[i].t || G.e[i].n != H.e[i].n) igual = 0;
    CK(igual, "en el mismo orden, con titulo, hora y veces");
    wh_carga(&G, "basura\n\t\t\n12\tx\n5\t1\t\tsin url\n", 27);
    CK(G.n == 0, "lineas rotas: se ignoran");
    /* limite */
    char u[64];
    for (int i = 0; i < WH_MAX + 50; i++) { snprintf(u, sizeof u, "https://s%d.example/", i); wh_add(&G, u, "x", T + i); }
    CK(G.n == WH_MAX && !strcmp(G.e[0].url, "https://s349.example/") && !strcmp(G.e[WH_MAX - 1].url, "https://s50.example/"), "como mucho 300: salen las mas antiguas");
    CK(wh_quita(&G, "https://s100.example/") && G.n == WH_MAX - 1 && !wh_quita(&G, "https://s100.example/"), "quitar una");
    /* pagina */
    len = wh_pagina(&H, T + 3600 * 15, madrid, 0, buf, sizeof buf);
    CK(len > 500 && strstr(buf, "<title>Historial</title>"), "la pagina");
    CK(strstr(buf, "<h2>Hoy</h2>") && strstr(buf, ">15:00<"), "hoy, a las 15:00 de Madrid (14:00 UTC)");
    CK(strstr(buf, "Le\303\263n - Wikipedia") && strstr(buf, "historial_web.html?borrar"), "titulos y el enlace para borrar");
    wh_add(&H, "https://ayer.example/", "<b>Ayer</b>", T - 3600 * 5);   /* 19:00 del 14 en Madrid */
    wh_add(&H, "https://antes.example/", "Antes", T - 86400 * 3);
    len = wh_pagina(&H, T + 3600 * 15, madrid, 1, buf, sizeof buf);
    CK(strstr(buf, "<h2>Ayer</h2>") && strstr(buf, "&lt;b&gt;Ayer&lt;/b&gt;"), "ayer, con el titulo escapado");
    CK(strstr(buf, "<h2>12 de diciembre de 2026</h2>"), "y la fecha (las 01:00 del 12 en Madrid)");
    wh_borra(&H);
    len = wh_pagina(&H, T, madrid, 1, buf, sizeof buf);
    CK(H.n == 0 && strstr(buf, "ninguna p\303\241gina") && !strstr(buf, "?borrar"), "borrado");
    len = wh_pagina(&G, T, madrid, 1, buf, 3000);
    CK(len < 3000 && !strcmp(buf + len - 20, "</div></body></html>"), "con poco sitio, la pagina se corta pero acaba bien");
    printf("test_web_hist_820: %d comprobaciones, %d fallos\n", checks, fails);
    return fails != 0;
}
