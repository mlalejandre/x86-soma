/* SOMA_688_SORT */
#include <stdio.h>
#include <string.h>
#include "terminal_core.h"
static int total, fallos;
static void ck(int c, const char *d) { total++; if (!c) { fallos++; printf("FALLO %s\n", d); } }
int main(void)
{
    ck(tc_sort_compara("b", "a", 1, 0, 0, 0) > 0, "texto");
    ck(tc_sort_compara("10", "9", 1, 0, 1, 0) > 0 && tc_sort_compara("10", "9", 1, 0, 0, 0) < 0, "numerico vs texto");
    ck(tc_sort_compara("-5", "3", 1, 0, 1, 0) < 0, "negativo");
    ck(tc_sort_compara("enero,1200,900", "febrero,1350,1000", 2, ',', 1, 0) < 0, "-t, -k2 -n");
    ck(tc_sort_compara("enero,1200,900", "febrero,1350,1000", 3, ',', 1, 0) < 0, "-k3");
    ck(tc_sort_compara("ana 30", "luis  25", 2, 0, 1, 0) > 0, "-k2 con espacios de mas");
    ck(tc_sort_compara("Banco", "agua", 1, 0, 0, 1) > 0 && tc_sort_compara("Banco", "agua", 1, 0, 0, 0) < 0, "-f");
    ck(tc_sort_compara("x", "x", 1, 0, 0, 0) == 0, "iguales");
    ck(tc_sort_compara("mes", "1200", 1, 0, 1, 0) < 0, "sin numero delante");
    {   char o[300];
        tc_reescribe("/usuario/Documentos", "sort -rn -t , -k 2 balance.csv", o, sizeof o); ck(!strcmp(o, "sort -rn -t , -k 2 /usuario/Documentos/balance.csv"), o);
        tc_reescribe("/usuario/Documentos", "sort -t, -k3 -n balance.csv", o, sizeof o); ck(!strcmp(o, "sort -t, -k3 -n /usuario/Documentos/balance.csv"), o);
        tc_reescribe("/usuario/Documentos", "sort balance.csv", o, sizeof o); ck(!strcmp(o, "sort /usuario/Documentos/balance.csv"), o); }
    printf("test_terminal_688: %d/%d bien\n", total - fallos, total);
    return fallos != 0;
}
