/* SOMA_672_DICTADO: lo dictado, para la linea de la Terminal */
#include <stdio.h>
#include <string.h>
#include "terminal_core.h"
static int total, fallos;
static void ck(const char *in, const char *esp, int env)
{
    char o[300]; int e = tc_dictado(in, o, sizeof o);
    total++;
    if (strcmp(o, esp) || e != env) { fallos++; printf("FALLO '%s' -> '%s' (%d), esperado '%s' (%d)\n", in, o, e, esp, env); }
}
int main(void)
{
    ck("Cat acta punto txt.", "cat acta.txt", 0);
    ck("Lista los archivos de Documentos.", "lista los archivos de Documentos", 0);
    ck("listar guion r", "listar -r", 0);
    ck("Listar guión R.", "listar -r", 0);
    ck("cd Documentos barra clase", "cd Documentos/clase", 0);
    ck("borra notas punto txt intro", "borra notas.txt", 1);
    ck("Comprime la carpeta Proyectos, envíalo.", "comprime la carpeta Proyectos", 1);
    ck("¿Qué hora es?", "¿Qué hora es?", 0);
    ck("El punto de la reunión", "el punto de la reunión", 0);
    ck("   ", "", 0);
    ck("Intro", "", 1);
    ck("copia informe punto pdf a Descargas", "copia informe.pdf a Descargas", 0);
    {   char o[100], nt[100];   /* SOMA_673_PESTANAS */
        total++; if (tc_sinonimo("nueva pesta\303\261a", o, sizeof o, nt, sizeof nt) != 2 || strcmp(o, "pestana")) { fallos++; printf("FALLO pestana '%s'\n", o); }
        total++; if (tc_sinonimo("Divide la pantalla", o, sizeof o, nt, sizeof nt) != 2 || strcmp(o, "divide")) { fallos++; printf("FALLO divide '%s'\n", o); }
    }
    printf("test_terminal_672: %d/%d bien\n", total - fallos, total);
    return fallos != 0;
}
