/* SOMA_674_VARIABLES: variables, for y lo que no hay */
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
    static struct tc_vars V; char o[600], m[300];
    ck(tc_var_asigna(&V, "X=1", m, sizeof m) == 1 && !strcmp(tc_var_lee(&V, "X"), "1"), "X=1");
    ck(tc_var_asigna(&V, "export DOC=\"/usuario/Mis cosas\"", m, sizeof m) == 1 && !strcmp(tc_var_lee(&V, "DOC"), "/usuario/Mis cosas"), "export con comillas");
    ck(tc_var_asigna(&V, "X=2", m, sizeof m) == 1 && !strcmp(tc_var_lee(&V, "X"), "2") && V.n == 2, "X=2 la cambia");
    ck(tc_var_asigna(&V, "ls -la", m, sizeof m) == 0, "una orden no es una asignacion");
    ck(tc_var_asigna(&V, "X=1 ls", m, sizeof m) == 0, "X=1 ls");
    ck(tc_var_asigna(&V, "export", m, sizeof m) == 1 && strstr(m, "X=2") && strstr(m, "DOC="), "export lista");
    ck(tc_var_expande(&V, "/usuario/Documentos", "echo $X ${X}b \"$DOC\" '$X' $PWD $HOME", o, sizeof o) == 1
       && !strcmp(o, "echo 2 2b \"/usuario/Mis cosas\" '$X' /usuario/Documentos /usuario"), o);
    ck(tc_var_expande(&V, "", "echo $NADA", o, sizeof o) == -1 && strstr(o, "NADA no existe"), "no existe");
    ck(tc_var_expande(&V, "", "precio 5$ y $1", o, sizeof o) == 0 && !strcmp(o, "precio 5$ y $1"), "sin variables");
    ck(tc_var_asigna(&V, "export DOC)/u", m, sizeof m) == 1 && strstr(m, "export X=valor"), "export mal escrito");
    ck(tc_var_asigna(&V, "export DOC", m, sizeof m) == 1 && !m[0], "export X");
    ck(tc_var_asigna(&V, "unset X", m, sizeof m) == 1 && !tc_var_lee(&V, "X") && V.n == 1, "unset");

    ck(tc_for("for f in *.txt; do cat $f; done", o, sizeof o, glob) == 1 && !strcmp(o, "cat a.txt ; cat \"mi nota.txt\""), o);
    ck(tc_for("for n in {1..3}; do echo n=$n; echo ${n}x; done", o, sizeof o, glob) == 1 && !strcmp(o, "echo n=1; echo 1x ; echo n=2; echo 2x ; echo n=3; echo 3x"), o);
    ck(tc_for("for c in rojo verde do echo $c done", o, sizeof o, glob) == -1, "mal escrito");
    ck(tc_for("for c in rojo verde; do echo \"$c\"; done", o, sizeof o, glob) == 1 && !strcmp(o, "echo \"rojo\" ; echo \"verde\""), o);
    ck(tc_for("for f in *.pdf; do cat $f; done", o, sizeof o, glob) == -1, "nada que repetir");
    ck(tc_for("format", o, sizeof o, glob) == 0, "no es un for");
    ck(tc_shell_no("while true; do ls; done", o, sizeof o) && strstr(o, "while"), "while");
    ck(tc_shell_no("echo $(date)", o, sizeof o), "$(...)");
    ck(!tc_shell_no("echo 'a $(b)'", o, sizeof o) && !tc_shell_no("ls", o, sizeof o), "nada");
    printf("test_terminal_674: %d/%d bien\n", total - fallos, total);
    return fallos != 0;
}
