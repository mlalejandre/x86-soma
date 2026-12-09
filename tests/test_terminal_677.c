/* SOMA_677_EXPERTO */
#include <stdio.h>
#include <string.h>
#include "terminal_core.h"
static int total, fallos;
static void ck(int c, const char *d, const char *o) { total++; if (!c) { fallos++; printf("FALLO %s -> [%s]\n", d, o); } }
int main(void)
{
    char o[2000];
    const char *csv = "mes,ingresos,gastos\nenero,1200,900\nfebrero,1350,1000\n";
    tc_cut(csv, ',', "1", 0, o, sizeof o); ck(!strcmp(o, "mes\nenero\nfebrero\n"), "cut -f1", o);
    tc_cut(csv, ',', "1,3", 0, o, sizeof o); ck(!strcmp(o, "mes,gastos\nenero,900\nfebrero,1000\n"), "cut -f1,3", o);
    tc_cut(csv, ',', "2-", 0, o, sizeof o); ck(!strcmp(o, "ingresos,gastos\n1200,900\n1350,1000\n"), "cut -f2-", o);
    tc_cut("abcdef\n", 0, "2-4", 1, o, sizeof o); ck(!strcmp(o, "bcd\n"), "cut -c2-4", o);
    ck(tc_cut(csv, ',', "x", 0, o, sizeof o) == -1, "cut mal", o);
    tc_sed("Ana y Ana\nLuis\n", "s/Ana/ANA/", o, sizeof o); ck(!strcmp(o, "ANA y Ana\nLuis\n"), "sed s", o);
    tc_sed("Ana y Ana\nLuis\n", "s|Ana|[&]|g", o, sizeof o); ck(!strcmp(o, "[Ana] y [Ana]\nLuis\n"), "sed g &", o);
    tc_sed("a\nb\nc\n", "2d", o, sizeof o); ck(!strcmp(o, "a\nc\n"), "sed 2d", o);
    tc_sed("uno\ndos\ntres\n", "/o/d", o, sizeof o); ck(!strcmp(o, "tres\n"), "sed /o/d", o);
    ck(tc_sed("x", "y/a/b/", o, sizeof o) == -1, "sed mal", o);
    tc_awk("# Agenda\n- Lunes: dentista\n", "{print $1}", 0, o, sizeof o); ck(!strcmp(o, "#\n-\n"), "awk $1", o);
    tc_awk("a b c\nd e f\n", "{print $3, $1}", 0, o, sizeof o); ck(!strcmp(o, "c a\nf d\n"), "awk $3 $1", o);
    tc_awk("a b c\nd e\n", "{print NR, $NF}", 0, o, sizeof o); ck(!strcmp(o, "1 c\n2 e\n"), "awk NR NF", o);
    tc_awk(csv, "/ero/ {print $2}", ',', o, sizeof o); ck(!strcmp(o, "1200\n1350\n"), "awk -F, filtro", o);
    tc_awk("a b\n", "{print \"x=\" $2}", 0, o, sizeof o); ck(!strcmp(o, "x=b\n"), "awk texto", o);
    ck(tc_awk("a", "{s+=$1} END {print s}", 0, o, sizeof o) == -1, "awk no soportado", o);
    tc_tr("Hola Mundo", "a-z", "A-Z", 0, o, sizeof o); ck(!strcmp(o, "HOLA MUNDO"), "tr", o);
    tc_tr("a1b22c", "0-9", 0, 1, o, sizeof o); ck(!strcmp(o, "abc"), "tr -d", o);
    tc_seq("3", o, sizeof o); ck(!strcmp(o, "1\n2\n3\n"), "seq 3", o);
    tc_seq("0 5 12", o, sizeof o); ck(!strcmp(o, "0\n5\n10\n"), "seq 0 5 12", o);
    tc_seq("3 1", o, sizeof o); ck(!strcmp(o, ""), "seq 3 1", o);
    ck(tc_seq("x", o, sizeof o) == -1, "seq mal", o);
    tc_reescribe("/usuario/Documentos", "cut -d , -f 1 balance.csv", o, sizeof o); ck(!strcmp(o, "cut -d , -f 1 /usuario/Documentos/balance.csv"), "reescribe cut", o);
    tc_reescribe("/usuario/Documentos", "cut -d, -f1 balance.csv", o, sizeof o); ck(!strcmp(o, "cut -d, -f1 /usuario/Documentos/balance.csv"), "reescribe cut junto", o);
    tc_reescribe("/usuario/Documentos", "sed 's/a/b/' acta.txt", o, sizeof o); ck(!strcmp(o, "sed 's/a/b/' /usuario/Documentos/acta.txt"), "reescribe sed", o);
    {   char nt[100]; int r = tc_sinonimo("Vac\303\255a la papelera", o, sizeof o, nt, sizeof nt);   /* SOMA_678_DIARIO */
        ck(r == 1 && !strcmp(o, "papelera vacia"), "vacia la papelera", o);
        char m[200]; ck(tc_peligrosa(o, m, sizeof m) == 1, "y se pregunta", m); }
    printf("test_terminal_677: %d/%d bien\n", total - fallos, total);
    return fallos != 0;
}
