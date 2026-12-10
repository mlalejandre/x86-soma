/* SOMA_683_EDICION */
#include <stdio.h>
#include <string.h>
#include "terminal_core.h"
static int total, fallos;
static void ck(int c, const char *d) { total++; if (!c) { fallos++; printf("FALLO %s\n", d); } }
static char L[256], C[256]; static uint32_t n, p;
static void pon(const char *s, uint32_t pos) { strcpy(L, s); n = (uint32_t)strlen(s); p = pos; }
int main(void)
{
    pon("a\303\261o", 4);                                         /* "año": 4 bytes */
    tc_edita(L, sizeof L, &n, &p, TCE_IZQ, C, sizeof C); ck(p == 3, "izq tras la o");
    tc_edita(L, sizeof L, &n, &p, TCE_IZQ, C, sizeof C); ck(p == 1, "izq salta la ene entera");
    tc_edita(L, sizeof L, &n, &p, TCE_DER, C, sizeof C); ck(p == 3, "der salta la ene entera");
    tc_edita(L, sizeof L, &n, &p, TCE_BORRA_ATRAS, C, sizeof C); ck(!strcmp(L, "ao") && n == 2 && p == 1, "retroceso borra la ene entera");
    pon("canci\303\263n", 5); tc_edita(L, sizeof L, &n, &p, TCE_BORRA_DELANTE, C, sizeof C); ck(!strcmp(L, "cancin") && p == 5, "supr borra la o con tilde");
    pon("cp acta.txt Documentos/clase", 28);
    tc_edita(L, sizeof L, &n, &p, TCE_PAL_IZQ, C, sizeof C); ck(p == 23, "ctrl+izq: hasta la /");
    tc_edita(L, sizeof L, &n, &p, TCE_PAL_IZQ, C, sizeof C); ck(p == 12, "ctrl+izq: palabra anterior");
    tc_edita(L, sizeof L, &n, &p, TCE_PAL_DER, C, sizeof C); ck(p == 22, "ctrl+der");
    pon("cp acta.txt Documentos", 22); tc_edita(L, sizeof L, &n, &p, TCE_CORTA_PALABRA, C, sizeof C); ck(!strcmp(L, "cp acta.txt ") && !strcmp(C, "Documentos"), "ctrl+w");
    tc_edita(L, sizeof L, &n, &p, TCE_PEGA, C, sizeof C); ck(!strcmp(L, "cp acta.txt Documentos") && p == 22, "ctrl+y");
    pon("hola mundo", 4); tc_edita(L, sizeof L, &n, &p, TCE_CORTA_INICIO, C, sizeof C); ck(!strcmp(L, " mundo") && p == 0 && !strcmp(C, "hola"), "ctrl+u");
    pon("hola mundo", 4); tc_edita(L, sizeof L, &n, &p, TCE_CORTA_FIN, C, sizeof C); ck(!strcmp(L, "hola") && !strcmp(C, " mundo"), "ctrl+k");
    pon("", 0); ck(!tc_edita(L, sizeof L, &n, &p, TCE_BORRA_ATRAS, C, sizeof C) && !tc_edita(L, sizeof L, &n, &p, TCE_IZQ, C, sizeof C), "vacia");
    char o[256];
    ck(tc_bang("cat !$", "mkdir \"Mis fotos\"", o, sizeof o) && !strcmp(o, "cat \"Mis fotos\""), "!$ con comillas");
    ck(tc_bang("cd !$", "mkdir Viajes", o, sizeof o) && !strcmp(o, "cd Viajes"), "!$");
    ck(!tc_bang("echo '!$'", "ls x", o, sizeof o), "entre comillas simples no");
    printf("test_terminal_683: %d/%d bien\n", total - fallos, total);
    return fallos != 0;
}
