/* SOMA_686_SUBORDENES */
#include <stdio.h>
#include <string.h>
#include "terminal_core.h"
static int total, fallos;
static void ck(int c, const char *d) { total++; if (!c) { fallos++; printf("FALLO %s\n", d); } }
int main(void)
{
    char s[16][24]; int n;
    n = tc_subordenes("papelera", "Papelera de Mi unidad: papelera [lista] | mueve <ruta> | recupera <nombre> | vacia", s, 16);
    ck(n == 4 && !strcmp(s[0], "lista") && !strcmp(s[1], "mueve") && !strcmp(s[2], "recupera") && !strcmp(s[3], "vacia"), "papelera");
    n = tc_subordenes("copia", "Copias de seguridad de Mi unidad, cifradas e incrementales, en un USB: copia hacer|lista|restaura|estado (copia ayuda)", s, 16);
    ck(n == 4 && !strcmp(s[0], "hacer") && !strcmp(s[3], "estado"), "copia");
    n = tc_subordenes("agenda", "Calendario: agenda a\303\261adir el miercoles dia 6 | hoy | ma\303\261ana | semana | borrar N", s, 16);
    ck(n == 5 && !strcmp(s[0], "a\303\261adir") && !strcmp(s[4], "borrar"), "agenda con enes");
    n = tc_subordenes("ls", "Lista una carpeta (sin ruta, la actual; con comodines: ls *.txt)", s, 16);
    ck(n == 0, "ls: sin subordenes");
    ck(tc_subordenes("alias", "Atajos: alias docs 'cd Documentos' | alias -u N", s, 16) == 0, "una sola: no");
    char o[200], l[300];
    n = tc_subordenes("papelera", "papelera [lista] | mueve <ruta> | recupera <nombre> | vacia", s, 16);
    ck(tc_completa_sub("papelera re", s, n, o, sizeof o, l, sizeof l) == 1 && !strcmp(o, "papelera recupera "), "una");
    ck(tc_completa_sub("papelera ", s, n, o, sizeof o, l, sizeof l) && !strcmp(l, "lista  mueve  recupera  vacia"), "todas");
    ck(tc_completa_sub("papelera mueve Docu", s, n, o, sizeof o, l, sizeof l) == 0, "segundo argumento: no");
    ck(tc_completa_sub("papelera", s, n, o, sizeof o, l, sizeof l) == 0, "aun la orden");
    ck(tc_completa_sub("papelera x", s, n, o, sizeof o, l, sizeof l) == 0, "nada empieza asi");
    printf("test_terminal_686: %d/%d bien\n", total - fallos, total);
    return fallos != 0;
}
