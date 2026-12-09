/* SOMA_664_VISTA */
#include <stdio.h>
#include <string.h>
#include "terminal_core.h"
static int fallos, total;
static void ok(int c, const char *m) { total++; if (!c) { fallos++; printf("FALLO: %s\n", m); } }
int main(void)
{
    char o[2000];
    tc_csv_tabla("mes,ingresos,gastos\nenero,1200,900\nfebrero,1350,1000\n", o, sizeof o);
    ok(!strcmp(o, "\033[1;37mmes      ingresos  gastos\033[0m\n\033[1;30m-------------------------\033[0m\n"
                  "enero    1200      900\nfebrero  1350      1000\n"), o);
    tc_csv_tabla("a;b\nc\xc3\xa1;d\r\n", o, sizeof o);
    ok(strstr(o, "c\xc3\xa1  d") != 0, "punto y coma, tildes y \\r");
    ok(tc_csv_tabla("sin separador\notra\n", o, sizeof o) == 0, "no es csv");
    tc_csv_tabla("x,y\nun texto larguisimo que pasa de veinticuatro,2\n", o, sizeof o);
    ok(strstr(o, "un texto larguisimo q...  2") != 0, o);
    tc_md_terminal("# Agenda\n- Lunes: **dentista**\nusa `ls`\n```\ncodigo\n```\n", o, sizeof o);
    ok(!strcmp(o, "\033[1;36mAgenda\033[0m\n\033[36m-\033[0m Lunes: \033[1;33mdentista\033[0m\nusa \033[32mls\033[0m\n\033[32m  codigo\033[0m\n"), o);
    ok(tc_md_terminal("", o, sizeof o) == 0, "vacio");
    { char p[10]; tc_csv_tabla("a,b\n1,2\n", p, sizeof p); ok(strlen(p) < 10, "recorte"); }
    printf("test_terminal_664: %d/%d bien\n", total - fallos, total);
    return fallos != 0;
}
