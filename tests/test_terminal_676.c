/* SOMA_676_INTERMEDIO */
#include <stdio.h>
#include <string.h>
#include "terminal_core.h"
static int total, fallos;
static void ck(int c, const char *d) { total++; if (!c) { fallos++; printf("FALLO %s\n", d); } }
static int glob(const char *p, char *o, uint32_t cap)
{
    if (!strcmp(p, "*.txt")) { snprintf(o, cap, "a.txt\nmi nota.txt\n"); return 2; }
    o[0] = 0; return 0;
}
int main(void)
{
    char o[600];
    ck(tc_redir_ruta("/usuario/Documentos", "echo hola > saludo.txt", o, sizeof o) && !strcmp(o, "echo hola > /usuario/Documentos/saludo.txt"), o);
    ck(tc_redir_ruta("/usuario/Documentos", "echo adios >> saludo.txt", o, sizeof o) && !strcmp(o, "echo adios >> /usuario/Documentos/saludo.txt"), o);
    ck(!tc_redir_ruta("/usuario/Documentos", "echo hola > /tmp/x", o, sizeof o), "ya absoluta");
    ck(!tc_redir_ruta("/usuario/Documentos", "echo 'a > b'", o, sizeof o), "entre comillas");
    ck(!tc_redir_ruta("/usuario", "ls", o, sizeof o), "sin >");
    ck(tc_glob_secuencia("grep presupuesto *.txt", o, sizeof o, glob) == 1 && !strcmp(o, "grep presupuesto a.txt ; grep presupuesto \"mi nota.txt\""), o);
    ck(tc_glob_secuencia("head -2 *.txt", o, sizeof o, glob) == 1 && !strcmp(o, "head -2 a.txt ; head -2 \"mi nota.txt\""), o);
    ck(tc_glob_secuencia("cat *.pdf", o, sizeof o, glob) == -1, "nada");
    ck(tc_glob_secuencia("grep 'a*' b.txt", o, sizeof o, glob) == 0, "patron entre comillas");
    ck(tc_glob_secuencia("rm *.txt", o, sizeof o, glob) == 0, "rm ya lo hace");
    ck(tc_glob_secuencia("cat *.txt | wc -l", o, sizeof o, glob) == 0, "tuberia");
    printf("test_terminal_676: %d/%d bien\n", total - fallos, total);
    return fallos != 0;
}
