/* SOMA_649_TERMINAL_VIVA: la linea de estado de la Terminal mientras SOMA o una orden lenta trabajan */
#include <stdio.h>
#include <string.h>
#include "terminal_core.h"
static int fallos, total;
static void mira(const char *fase, const char *orden, unsigned s, const char *espera)
{
    char o[200]; total++;
    tc_estado(fase, orden, s, o, sizeof o);
    if (strcmp(o, espera)) { fallos++; printf("FALLO [%s|%s|%u]\n  sale:   '%s'\n  espera: '%s'\n", fase ? fase : "-", orden ? orden : "-", s, o, espera); }
}
int main(void)
{
    mira("pensar", "", 12, " SOMA: pensando \302\267 12 s   (Ctrl+C para parar)");
    mira("buscar", "buscar receta", 3, " SOMA: buscando \302\267 3 s   (Ctrl+C para parar)");
    mira("orden", "listar ~/Documentos", 0, " SOMA: ejecutando listar ~/Documentos \302\267 0 s   (Ctrl+C para parar)");
    mira("lcm", "", 7, " SOMA: ejecutando \302\267 7 s   (Ctrl+C para parar)");
    mira("desconocida", "x", 105, " SOMA: trabajando \302\267 105 s   (Ctrl+C para parar)");
    mira("", 0, 1, " SOMA: trabajando \302\267 1 s   (Ctrl+C para parar)");
    mira("pensarx", 0, 1, " SOMA: trabajando \302\267 1 s   (Ctrl+C para parar)");
    mira(0, "wifi buscar", 4, " en marcha: wifi buscar \302\267 4 s");
    mira("orden", "una orden muy larga que pasa de cuarenta letras sin parar nunca", 2,
         " SOMA: ejecutando una orden muy larga que pasa de cuarenta... \302\267 2 s   (Ctrl+C para parar)");
    { char o[10]; tc_estado("pensar", "", 5, o, sizeof o); total++; if (strlen(o) != 9) { fallos++; printf("FALLO recorte: '%s'\n", o); } }
    printf("test_terminal_649: %d/%d bien\n", total - fallos, total);
    return fallos != 0;
}
