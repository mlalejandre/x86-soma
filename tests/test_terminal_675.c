/* SOMA_675_PRINCIPIANTE */
#include <stdio.h>
#include <string.h>
#include "terminal_core.h"
static int total, fallos;
static void sn(const char *in, int r, const char *esp)
{
    char o[300], nt[100]; int x = tc_sinonimo(in, o, sizeof o, nt, sizeof nt);
    total++; if (x != r || (esp && strcmp(o, esp))) { fallos++; printf("FALLO '%s' -> %d '%s' (esperado %d '%s')\n", in, x, o, r, esp ? esp : ""); }
}
int main(void)
{
    sn("copia acta_reunion.txt a Fotos", 1, "cp acta_reunion.txt Fotos/");
    sn("copia acta.txt a la carpeta Proyectos", 1, "cp acta.txt Proyectos/");
    sn("mueve Documentos/a.txt en Descargas", 1, "mv Documentos/a.txt Descargas/");
    sn("copia \"mi nota.txt\" a Fotos", 1, "cp \"mi nota.txt\" Fotos/");
    sn("copia hacer", 0, 0);
    sn("copia la receta de la paella a Proyectos", 0, 0);    /* una frase: para SOMA (646) */
    {   char o[300]; tc_reescribe("/usuario/Fotos", "mv a.txt Documentos/", o, sizeof o);
        total++; if (strcmp(o, "mv /usuario/Fotos/a.txt /usuario/Fotos/Documentos/")) { fallos++; printf("FALLO reescribe '%s'\n", o); } }
    printf("test_terminal_675: %d/%d bien\n", total - fallos, total);
    return fallos != 0;
}
