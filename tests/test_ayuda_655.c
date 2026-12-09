/* SOMA_655_ERRORES: reconocer un error y la peticion de explicarlo */
#include <stdio.h>
#include <string.h>
#include "ayuda_core.h"
#include "terminal_core.h"
static int fallos, total;
static void e(const char *s, int esp) { total++; if (ay_es_error(s) != esp) { fallos++; printf("FALLO es_error(%s) != %d\n", s, esp); } }
static void x(const char *s, int esp) { total++; if (ay_pide_explicacion(s) != esp) { fallos++; printf("FALLO pide(%s) != %d\n", s, esp); } }
int main(void)
{
    e("Error: archivo no encontrado o eliminacion denegada.", 1);
    e("Uso: rm <archivo>", 1);
    e("mv: no se pudo (no existe o la unidad no lo permite)", 1);
    e("cat: no existe 'recta.txt'", 1);
    e("\033[1;31mError\033[0m algo", 1);
    e("No se pudo mover a la Papelera.", 1);
    e("El archivo receta.txt no existe en Documentos", 1);
    e("/usuario/Documentos\n  clase/   carpeta", 0);
    e("Movido: a -> b   (deshaz lo devuelve)", 0);
    e("RAM: 2,9 GiB libres", 0);
    e("No hay nada que deshacer.", 0);
    e("", 0);
    e(0, 0);
    x("?", 1); x("??", 1); x("por que", 1); x("\302\277por qu\303\251?", 1); x("Que ha pasado?", 1); x("explica el error", 1);
    x("? como comprimo", 0); x("por que el cielo es azul", 0); x("listar", 0); x("", 0);
    {   static const char *const N[] = { "receta_paella.txt", "acta_reunion.txt", "Clase", "balance.csv" };
        char o[200];
        total++; if (tc_corrige_args("cat receta_paela.txt", N, 4, o, sizeof o) != 1 || strcmp(o, "cat receta_paella.txt")) { fallos++; printf("FALLO corrige 1: %s\n", o); }
        total++; if (tc_corrige_args("cd clase", N, 4, o, sizeof o) != 1 || strcmp(o, "cd Clase")) { fallos++; printf("FALLO corrige 2: %s\n", o); }
        total++; if (tc_corrige_args("mv balance.csv Clase", N, 4, o, sizeof o) != 0 || strcmp(o, "mv balance.csv Clase")) { fallos++; printf("FALLO corrige 3: %s\n", o); }
        total++; if (tc_corrige_args("cat -n zzzzzz.txt /usuario/x", N, 4, o, sizeof o) != 0 || strcmp(o, "cat -n zzzzzz.txt /usuario/x")) { fallos++; printf("FALLO corrige 4: %s\n", o); }
        total++; if (tc_corrige_args("ls", N, 4, o, sizeof o) != 0 || strcmp(o, "ls")) { fallos++; printf("FALLO corrige 5: %s\n", o); }
    }
    printf("test_ayuda_655: %d/%d bien\n", total - fallos, total);
    return fallos != 0;
}
