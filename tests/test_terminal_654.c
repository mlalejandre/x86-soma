/* SOMA_654_COLOR: la linea coloreada y la pista del uso */
#include <stdio.h>
#include <string.h>
#include "terminal_core.h"
static int fallos, total;
static int tipo(const char *w)
{
    static const char *const O[] = { "listar", "ls", "cat", "cd", "comprimir", 0 };
    for (int i = 0; O[i]; i++) if (!strcmp(O[i], w)) return 1;
    for (int i = 0; O[i]; i++) if (!strncmp(O[i], w, strlen(w))) return 2;
    return 0;
}
static void c(const char *in, const char *esp)
{
    char o[300]; total++; tc_colorea(in, (uint32_t)strlen(in), tipo, o, sizeof o);
    if (strcmp(o, esp)) { fallos++; printf("FALLO '%s'\n  sale:   '%s'\n  espera: '%s'\n", in, o, esp); }
}
static void p(const char *nom, const char *uso, const char *ay, const char *esp)
{
    const char *r = tc_pista_uso(nom, uso, ay); total++;
    if ((!r && esp) || (r && !esp) || (r && strcmp(r, esp))) { fallos++; printf("FALLO pista %s: '%s'\n", nom, r ? r : "(nada)"); }
}
int main(void)
{
    c("listar Documentos", "\033[1;32mlistar\033[0m Documentos");
    c("lis", "lis");                                                 /* aun puede ser listar */
    c("lisx", "lisx");                                               /* sin espacio todavia: no se pinta */
    c("lisx a", "\033[31mlisx\033[0m a");                            /* desconocida */
    c("muestrame los archivos", "\033[36mmuestrame\033[0m los archivos");   /* frase para SOMA */
    c("comprimir -n 9 \"mis notas.zip\" clase", "\033[1;32mcomprimir\033[0m \033[36m-n\033[0m 9 \033[33m\"mis notas.zip\"\033[0m clase");
    c("  cd ~/Documentos", "  \033[1;32mcd\033[0m ~/Documentos");
    c("", "");
    { char o[12]; total++; tc_colorea("listar Documentos", 17, tipo, o, sizeof o); if (strcmp(o, "listar Docu")) { fallos++; printf("FALLO recorte '%s'\n", o); } }
    p("listar", "listar [carpeta] [patron] [-c]", 0, "[carpeta] [patron] [-c]");
    p("papelera", 0, "Papelera de Mi unidad: papelera [lista] | mueve <ruta>", "[lista] | mueve <ruta>");
    p("ps", 0, "Lista los procesos", 0);
    p("cd", "cd <carpeta> | cd ..", 0, "<carpeta> | cd ..");
    {   /* SOMA_656_TUBERIA */
        const char *l1 = "cat acta.txt | resume";
        total++; if (tc_tuberia_ia(l1, tipo) != 15) { fallos++; printf("FALLO tuberia 1 %d\n", tc_tuberia_ia(l1, tipo)); }
        total++; if (tc_tuberia_ia("ls | cat", tipo) != -1) { fallos++; printf("FALLO tuberia 2\n"); }
        total++; if (tc_tuberia_ia("ls | listar | que hay de nuevo", tipo) != 14) { fallos++; printf("FALLO tuberia 3\n"); }
        total++; if (tc_tuberia_ia("write a \"x | y\"", tipo) != -1) { fallos++; printf("FALLO tuberia 4\n"); }
        total++; if (tc_tuberia_ia("| resume", tipo) != -1 || tc_tuberia_ia("ls |", tipo) != -1 || tc_tuberia_ia("a || b", tipo) != -1) { fallos++; printf("FALLO tuberia 5\n"); }
    }
    printf("test_terminal_654: %d/%d bien\n", total - fallos, total);
    return fallos != 0;
}
