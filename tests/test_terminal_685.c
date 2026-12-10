/* SOMA_685_COLORES */
#include <stdio.h>
#include <string.h>
#include "terminal_core.h"
static int total, fallos;
static void ck(const char *in, const char *esp)
{
    char o[400]; int r = tc_colorea_ls(in, o, sizeof o);
    total++;
    if (esp ? (!r || strcmp(o, esp)) : r) { fallos++; printf("FALLO '%s' -> %d '%s'\n", in, r, o); }
}
int main(void)
{
    ck("  clase/                                carpeta", "  \033[1;34mclase/\033[0m                                \033[1;30mcarpeta\033[0m");
    ck("  acta_reunion.txt                      101 B", "  acta_reunion.txt                      \033[1;30m101 B\033[0m");
    ck("  Proyectos.zip   1,2 KB", "  \033[1;31mProyectos.zip\033[0m   \033[1;30m1,2 KB\033[0m");
    ck("  foto playa.JPG  3,4 MB", "  \033[1;35mfoto playa.JPG\033[0m  \033[1;30m3,4 MB\033[0m");
    ck("  juego.soma  900 B", "  \033[1;32mjuego.soma\033[0m  \033[1;30m900 B\033[0m");
    ck("Total: 6 archivos y 1 carpeta (374 B)", "\033[1;30mTotal: 6 archivos y 1 carpeta (374 B)\033[0m");
    ck("/usuario/Documentos", 0);
    ck("  Asistentes: Ana, Luis, Marta.", 0);                  /* texto cualquiera: no */
    ck("  dos  espacios pero no es un listado", 0);
    printf("test_terminal_685: %d/%d bien\n", total - fallos, total);
    return fallos != 0;
}
