/* SOMA_821_MARCADORES: los marcadores del navegador (src/apps/web_marc.c).
 *   cc ... tests/test_web_marc_821.c src/apps/web_marc.c src/apps/web_hist.c */
#include <stdio.h>
#include <string.h>
#include "../src/apps/web_marc.h"
static int fails, checks;
#define CK(c, ...) do { checks++; if (!(c)) { fails++; printf("FALLO %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static struct wm M, N;
static char buf[300000];
int main(void)
{
    CK(wm_pon(&M, "https://es.wikipedia.org/", "Wikipedia, la enciclopedia libre") && M.n == 1, "poner");
    CK(!wm_pon(&M, "https://es.wikipedia.org/", "otra vez"), "la misma direccion no se repite");
    CK(wm_pon(&M, "https://www.rae.es/", "") && !strcmp(M.e[1].tit, "https://www.rae.es/"), "sin titulo: la direccion");
    CK(wm_pon(&M, "https://dle.rae.es/casa", "casa | Diccionario\tRAE"), "un tercero");
    CK(!strcmp(M.e[2].tit, "casa | Diccionario RAE"), "sin tabuladores en el titulo");
    CK(wm_busca(&M, "https://www.rae.es/") == 1 && wm_busca(&M, "https://x/") == -1, "buscar");
    char et[64];
    wm_etiqueta(&M.e[0], et, sizeof et, 18); CK(!strcmp(et, "Wikipedia, la enci\342\200\246"), "etiqueta cortada: '%s'", et);
    wm_etiqueta(&M.e[1], et, sizeof et, 18); CK(!strcmp(et, "rae.es"), "sin titulo: el sitio, sin www. ni ruta: '%s'", et);
    wm_etiqueta(&M.e[2], et, sizeof et, 40); CK(!strcmp(et, "casa | Diccionario RAE"), "entera: '%s'", et);
    /* reordenar */
    CK(wm_mueve(&M, 2, 0) && !strcmp(M.e[0].url, "https://dle.rae.es/casa") && !strcmp(M.e[1].url, "https://es.wikipedia.org/"), "mover al principio");
    CK(wm_mueve(&M, 0, 2) && !strcmp(M.e[2].url, "https://dle.rae.es/casa"), "y al final");
    CK(!wm_mueve(&M, 0, 5) && !wm_mueve(&M, 1, 1), "fuera de rango / al mismo sitio: no");
    CK(wm_renombra(&M, 1, "RAE") && !strcmp(M.e[1].tit, "RAE") && !wm_renombra(&M, 1, ""), "renombrar");
    /* sugerencias */
    int ix[16], n = wm_sugiere(&M, "rae", ix, 6);
    CK(n == 2 && !strcmp(M.e[ix[0]].url, "https://www.rae.es/"), "'rae': primero la que empieza por rae (sin www.)");
    n = wm_sugiere(&M, "enciclopedia", ix, 6);
    CK(n == 1 && ix[0] == 0, "por el titulo");
    /* guardar y cargar */
    uint32_t len = wm_guarda(&M, buf, sizeof buf);
    wm_carga(&N, buf, len);
    CK(N.n == 3 && !strcmp(N.e[1].tit, "RAE") && !strcmp(N.e[2].url, "https://dle.rae.es/casa"), "cargar: en el mismo orden");
    { const char *r = "sin tabulador\n\tsin url\nhttps://a/\tA\n"; wm_carga(&N, r, (uint32_t)strlen(r)); }
    CK(N.n == 1 && !strcmp(N.e[0].tit, "A"), "lineas rotas: se ignoran");
    /* quitar */
    CK(wm_quita(&M, "https://www.rae.es/") && M.n == 2 && wm_busca(&M, "https://www.rae.es/") < 0, "quitar");
    CK(!wm_quita(&M, "https://www.rae.es/") && !wm_quita_i(&M, 7), "quitar lo que no esta: no");
    /* limite */
    char u[64]; for (int i = 0; i < WM_MAX + 5; i++) { snprintf(u, sizeof u, "https://s%d.example/", i); wm_pon(&N, u, "x"); }
    CK(N.n == WM_MAX, "como mucho 200");
    /* pagina */
    len = wm_pagina(&M, 0, "file:///sys/marcadores_web.html", buf, sizeof buf);
    CK(strstr(buf, "<title>Marcadores</title>") && strstr(buf, "2 marcadores") && strstr(buf, "marcadores_web.html?quitar=1"), "la pagina, con quitar");
    CK(strstr(buf, "casa | Diccionario RAE") && strstr(buf, "dle.rae.es"), "titulo y sitio");
    struct wm V; memset(&V, 0, sizeof V);
    len = wm_pagina(&V, 1, "x", buf, sizeof buf);
    CK(strstr(buf, "Todav\303\255a no hay marcadores") && !strstr(buf, "quitar"), "vacia");
    len = wm_pagina(&N, 1, "x", buf, 4000);
    CK(len < 4000 && !strcmp(buf + len - 20, "</div></body></html>"), "con poco sitio, acaba bien");
    printf("test_web_marc_821: %d comprobaciones, %d fallos\n", checks, fails);
    return fails != 0;
}
