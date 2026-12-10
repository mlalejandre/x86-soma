/* SOMA_684_PARECIDO */
#include <stdio.h>
#include <string.h>
#include "terminal_core.h"
static int total, fallos;
static const char *FS[] = { "/usuario/Documentos/", "/usuario/Descargas/", "/usuario/Proyectos/", "/usuario/Documentos/clase/",
    "/usuario/Documentos/acta_reunion.txt", "/usuario/Documentos/receta_paella.txt", "/usuario/Documentos/clase/tema1.txt",
    "/usuario/Documentos/clase/tema2.txt", "/usuario/Proyectos/web/", 0 };
static int lee(void *ctx, const char *ruta, struct al_ent *out, int max)
{
    (void)ctx; int n = 0; size_t rl = strlen(ruta);
    for (int i = 0; FS[i]; i++) {
        if (strncmp(FS[i], ruta, rl) || FS[i][rl] != '/') continue;
        const char *r = FS[i] + rl + 1; size_t k = strcspn(r, "/");
        if (!k || (r[k] == '/' && r[k + 1])) continue;
        if (n >= max) break;
        memcpy(out[n].nombre, r, k); out[n].nombre[k] = 0; out[n].carpeta = r[k] == '/'; out[n].tam = 0; n++;
    }
    return n;
}
static struct al_ent E[64];
static void ck(const char *cwd, const char *in, const char *esp)
{
    char o[400]; int r = tc_ruta_parecida(in, cwd, lee, 0, E, 64, o, sizeof o);
    total++;
    if (esp ? (!r || strcmp(o, esp)) : r) { fallos++; printf("FALLO '%s' -> %d '%s' (esperado '%s')\n", in, r, o, esp ? esp : "(nada)"); }
}
int main(void)
{
    ck("/usuario", "cd Documento", "cd Documentos");
    ck("/usuario", "cd documentos/clse", "cd documentos/clase");
    ck("/usuario", "ls Descarga", "ls Descargas");
    ck("/usuario", "cat Documentos/acta_reunon.txt", "cat Documentos/acta_reunion.txt");
    ck("/usuario/Documentos", "head -2 recta_paella.txt", "head -2 receta_paella.txt");
    ck("/usuario", "cp Documentos/acta_reunion.txt Proyectoss/", "cp Documentos/acta_reunion.txt Proyectos/");
    ck("/usuario/Documentos", "cat ../Proyectos/wb", "cat ../Proyectos/web");
    ck("/usuario", "rm Documentos/nada.txt", 0);                 /* nada parecido */
    ck("/usuario", "cat Documentos/clase/tema3.txt", 0);         /* tema1 y tema2: empate, no se adivina */
    ck("/usuario", "cd Documentos", 0);                          /* ya existe */
    ck("/usuario", "cat \"Documentos/acta reunion.txt\"", "cat \"Documentos/acta_reunion.txt\"");   /* espacio por guion bajo */
    ck("/usuario/Documentos", "grep acta recta_paella.txt", "grep acta receta_paella.txt");   /* el patron no se toca */
    ck("/usuario", "mkdir Documento", 0);                         /* crear: no se corrige */
    printf("test_terminal_684: %d/%d bien\n", total - fallos, total);
    return fallos != 0;
}
