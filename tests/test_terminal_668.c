/* SOMA_668_SINONIMOS */
#include <stdio.h>
#include <string.h>
#include "terminal_core.h"
static int fallos, total;
static void s(const char *in, int r, const char *o, const char *nota)
{
    char out[300], n[120]; total++;
    int x = tc_sinonimo(in, out, sizeof out, n, sizeof n);
    if (x != r || (o && strcmp(out, o)) || (nota && strcmp(n, nota))) { fallos++; printf("FALLO '%s': %d '%s' '%s'\n", in, x, out, n); }
}
int main(void)
{
    s("dir", 1, "ls", "dir (de Windows) es ls en SOMA");
    s("borrar carta_banco.txt", 1, "rm carta_banco.txt", "borrar es rm en SOMA");
    s("Borrar Carta.txt", 1, "rm Carta.txt", 0);
    s("borrar la carta del banco", 0, 0, 0);                    /* frase: para SOMA */
    s("copiar receta.txt a Proyectos", 1, "cp receta.txt Proyectos/", 0);   /* SOMA_675: con un archivo, cp a la carpeta */
    s("\302\277D\303\263nde estoy?", 1, "pwd", 0);
    s("que puedo hacer aqui", 1, "help", 0);
    s("atr\303\241s", 1, "cd ..", "cd .. sube a la carpeta de arriba");
    s("exit", 2, "salir", 0); s("salir", 2, "salir", 0); s("cls", 2, "limpiar", 0); s("limpiar pantalla", 2, "limpiar", 0); s("!!", 2, "repetir", 0);
    s("sudo ls -a", 1, "ls -a", 0);
    s("sudo", 0, 0, 0);
    s("man ls", 1, "help ls", 0); s("top", 1, "monitor", 0); s("free -h", 1, "ram -h", 0);
    s("abrir carta.txt", 0, 0, 0);                              /* abrir ya es una orden */
    s("abre carta.txt", 1, "abrir carta.txt", 0);
    s("abre la terminal", 0, 0, 0);
    s("borrar", 0, 0, 0);                                       /* sin nada: no */
    s("ver nota.txt", 1, "cat nota.txt", 0); s("ver foto.JPG", 1, "abrir foto.JPG", "ver es abrir en SOMA");
    s("ls", 0, 0, 0); s("", 0, 0, 0); s("hola", 0, 0, 0);
    printf("test_terminal_668: %d/%d bien\n", total - fallos, total);
    return fallos != 0;
}
