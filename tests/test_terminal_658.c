/* SOMA_658_MENU */
#include <stdio.h>
#include <string.h>
#include "terminal_core.h"
static int fallos, total;
static void ok(int c, const char *m) { total++; if (!c) { fallos++; printf("FALLO: %s\n", m); } }
int main(void)
{
    char o[300], op[60][64];
    tc_menu_aplica("li", "listar", o, sizeof o); ok(!strcmp(o, "listar "), o);
    tc_menu_aplica("cat Documentos/re", "receta_paella.txt", o, sizeof o); ok(!strcmp(o, "cat Documentos/receta_paella.txt "), o);
    tc_menu_aplica("cd cl", "clase/", o, sizeof o); ok(!strcmp(o, "cd clase/"), o);
    tc_menu_aplica("cat \"mis no", "mis notas.txt", o, sizeof o); ok(!strcmp(o, "cat \"mis notas.txt\" "), o);
    tc_menu_aplica("cat mis", "mis notas.txt", o, sizeof o); ok(!strcmp(o, "cat \"mis notas.txt\" "), o);
    tc_menu_aplica("ls ", "a.txt", o, sizeof o); ok(!strcmp(o, "ls a.txt "), o);
    int n = tc_menu_opciones("listar  ls  lcm  ...", op, 60);
    ok(n == 3 && !strcmp(op[0], "listar") && !strcmp(op[2], "lcm"), "opciones");
    n = tc_menu_opciones("clase/  mis notas.txt", op, 60);
    ok(n == 2 && !strcmp(op[1], "mis notas.txt"), "con espacio dentro");
    ok(tc_menu_opciones("", op, 60) == 0 && tc_menu_opciones("a  b  c", op, 2) == 2, "vacia y tope");
    {   /* SOMA_663_SIGUIENTE */
        char sg[300];
        ok(tc_siguiente("extraer fotos.zip", "Hecho: /usuario/Descargas/fotos (3 elementos)\n", sg, sizeof sg) && !strcmp(sg, "cd ~/Descargas/fotos"), sg);
        ok(tc_siguiente("extraer f.zip", "Hecho: /usuario/mis fotos: 3 elementos", sg, sizeof sg) && !strcmp(sg, "cd \"~/mis fotos\""), sg);
        ok(tc_siguiente("cd Documentos", "~/Documentos", sg, sizeof sg) && !strcmp(sg, "ls"), sg);
        ok(!tc_siguiente("cd zz", "cd: no existe la carpeta", sg, sizeof sg), "cd fallido");
        ok(tc_siguiente("mkdir Viajes", "", sg, sizeof sg) && !strcmp(sg, "cd Viajes"), sg);
        ok(tc_siguiente("write \"mi nota.txt\" hola", "", sg, sizeof sg) && !strcmp(sg, "cat \"mi nota.txt\""), sg);
        ok(!tc_siguiente("ls", "a", sg, sizeof sg) && !tc_siguiente("extraer x", "extraer: no existe", sg, sizeof sg), "nada");
    }
    printf("test_terminal_658: %d/%d bien\n", total - fallos, total);
    return fallos != 0;
}
