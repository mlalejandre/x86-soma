/* SOMA_651_HISTORIAL: sugerencia del historial, busqueda (Ctrl+R), claves y guardado */
#include <stdio.h>
#include <string.h>
#include "terminal_core.h"
static int fallos, total;
static void ok(int c, const char *que) { total++; if (!c) { fallos++; printf("FALLO: %s\n", que); } }
static void cola(char (*h)[TC_HIST_ANCHO], int n, const char *l, const char *esp)
{
    const char *r = tc_hist_cola((const char (*)[TC_HIST_ANCHO])h, n, l); total++;
    if ((!r && esp) || (r && !esp) || (r && strcmp(r, esp))) { fallos++; printf("FALLO cola '%s': '%s' (esperaba '%s')\n", l, r ? r : "(nada)", esp ? esp : "(nada)"); }
}
static char h[8][TC_HIST_ANCHO];
int main(void)
{
    const char *H[] = { "listar Documentos a*", "cd Documentos", "cat receta.txt", "listar Imagenes", "Cd Proyectos" };
    for (int i = 0; i < 5; i++) strcpy(h[i], H[i]);
    cola(h, 5, "li", "star Imagenes");                       /* la mas reciente */
    cola(h, 5, "listar D", "ocumentos a*");
    cola(h, 5, "cd", " Documentos");                         /* distingue mayusculas: "Cd Proyectos" no */
    cola(h, 5, "cat receta.txt", 0);                         /* ya esta entera */
    cola(h, 5, "", 0);
    cola(h, 5, "zz", 0);
    cola(h, 0, "li", 0);
    ok(tc_hist_busca((const char (*)[TC_HIST_ANCHO])h, 5, "list", 5) == 3, "busca list -> 3");
    ok(tc_hist_busca((const char (*)[TC_HIST_ANCHO])h, 5, "list", 3) == 0, "busca list antes de 3 -> 0");
    ok(tc_hist_busca((const char (*)[TC_HIST_ANCHO])h, 5, "list", 0) == -1, "busca list antes de 0 -> -1");
    ok(tc_hist_busca((const char (*)[TC_HIST_ANCHO])h, 5, "RECETA", 5) == 2, "busca sin mayusculas");
    ok(tc_hist_busca((const char (*)[TC_HIST_ANCHO])h, 5, "cd p", 5) == 4, "busca 'cd p'");
    ok(tc_hist_busca((const char (*)[TC_HIST_ANCHO])h, 5, "", 5) == -1, "busca vacio");
    ok(tc_hist_busca((const char (*)[TC_HIST_ANCHO])h, 5, "list", 99) == 3, "desde > n");
    ok(tc_hist_secreta("wifi conectar casa 1234"), "wifi conectar");
    ok(tc_hist_secreta("  llm-config clave sk-xx"), "llm-config clave");
    ok(tc_hist_secreta("write notas.txt mi Contrase\303\261a es x"), "contrasena con enye");
    ok(tc_hist_secreta("echo password=1"), "password");
    ok(!tc_hist_secreta("listar Documentos"), "listar no es secreta");
    ok(!tc_hist_secreta("wifi buscar"), "wifi buscar no");
    strcpy(h[5], "wifi conectar casa 1234");
    char t[512]; uint32_t n = tc_hist_texto((const char (*)[TC_HIST_ANCHO])h, 6, t, sizeof t);
    ok(n == strlen(t) && !strstr(t, "1234") && strstr(t, "cd Documentos\n"), "texto sin secretas");
    static char g[4][TC_HIST_ANCHO];
    int c = tc_hist_carga("uno\ndos\ndos\r\n\nwifi conectar a b\ntres\ncuatro\ncinco\n", g, 4);
    ok(c == 4 && !strcmp(g[0], "dos") && !strcmp(g[3], "cinco"), "carga: ultimas 4, sin repetir ni secretas");
    ok(tc_hist_carga("", g, 4) == 0, "carga vacia");
    ok(tc_hist_carga("sin salto final", g, 4) == 1 && !strcmp(g[0], "sin salto final"), "sin salto final");
    { char pequeno[8]; tc_hist_texto((const char (*)[TC_HIST_ANCHO])h, 5, pequeno, sizeof pequeno); ok(strlen(pequeno) < 8, "texto recortado"); }
    printf("test_terminal_651: %d/%d bien\n", total - fallos, total);
    return fallos != 0;
}
