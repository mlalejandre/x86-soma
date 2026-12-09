/* SOMA_647_TERMINAL: la carpeta actual, reescribir rutas, erratas y Tab (src/agent/terminal_core.c) en el anfitrion.
 *   cc -Isrc/agent tests/test_terminal_647.c src/agent/terminal_core.c && ./a.out */
#include <stdio.h>
#include <string.h>
#include "terminal_core.h"

static int fallos, n;
static void ck(int ok, const char *d) { n++; if (!ok) { fallos++; printf("  FALLO %s\n", d); } }
static void ruta(const char *cwd, const char *a, const char *esp)
{
    char o[600]; tc_ruta(cwd, a, o, sizeof o);
    char d[900]; snprintf(d, sizeof d, "ruta(%s, %s) = %s (esperado %s)", cwd, a, o, esp); ck(!strcmp(o, esp), d);
}
static void rees(const char *cwd, const char *l, const char *esp)
{
    char o[800]; tc_reescribe(cwd, l, o, sizeof o);
    char d[1800]; snprintf(d, sizeof d, "reescribe(%s, %s) = [%s] (esperado [%s])", cwd, l, o, esp); ck(!strcmp(o, esp), d);
}
static const char *const ORD[] = { "ls", "listar", "lint", "llm", "cat", "cd", "calc", "calculadora", "help", "pwd", "agenda", "agentes",
                                   "contactos", "comprimir", "copia", "cp", "mv", "mkdir", "papelera", "partitura" };
static const struct { const char *ruta; int carpeta; } FS[] = {
    { "/usuario/Documentos", 1 }, { "/usuario/Descargas", 1 }, { "/usuario/Proyectos", 1 },
    { "/usuario/Documentos/acta_reunion.txt", 0 }, { "/usuario/Documentos/agenda.md", 0 }, { "/usuario/Documentos/apuntes.txt", 0 },
    { "/usuario/Documentos/clase", 1 }, { "/usuario/Documentos/balance.csv", 0 },
};
static int lee(void *ctx, const char *dir, struct al_ent *out, int max)
{
    (void)ctx; int k = 0; size_t dl = strlen(dir);
    for (size_t i = 0; i < sizeof FS / sizeof FS[0] && k < max; i++) {
        const char *r = FS[i].ruta;
        if (strncmp(r, dir, dl) || r[dl] != '/' || strchr(r + dl + 1, '/')) continue;
        snprintf(out[k].nombre, sizeof out[k].nombre, "%s", r + dl + 1); out[k].carpeta = FS[i].carpeta; out[k].tam = 0; k++;
    }
    return k;
}
int main(void)
{
    ruta("/usuario", "Documentos", "/usuario/Documentos");
    ruta("/usuario/Documentos", "..", "/usuario");
    ruta("/usuario/Documentos", "../Descargas/a.txt", "/usuario/Descargas/a.txt");
    ruta("/usuario/Documentos", "~", "/usuario");
    ruta("/workspace", "~/Imagenes", "/usuario/Imagenes");
    ruta("/usuario", "/workspace/x", "/workspace/x");
    ruta("/usuario/Documentos", "./clase/", "/usuario/Documentos/clase");
    ruta("/", "..", "/");
    { char o[64]; tc_ruta_corta("/usuario/Documentos", o, sizeof o); ck(!strcmp(o, "~/Documentos"), "ruta corta ~/Documentos");
      tc_ruta_corta("/usuario", o, sizeof o); ck(!strcmp(o, "~"), "ruta corta ~");
      tc_ruta_corta("/workspace", o, sizeof o); ck(!strcmp(o, "/workspace"), "ruta corta fuera de casa"); }

    rees("/usuario/Documentos", "cat acta_reunion.txt", "cat /usuario/Documentos/acta_reunion.txt");
    rees("/usuario/Documentos", "cp a.txt ../Descargas/", "cp /usuario/Documentos/a.txt /usuario/Descargas/")   /* SOMA_675: la barra se queda */;
    rees("/usuario/Documentos", "ls", "ls /usuario/Documentos");
    rees("/usuario/Documentos", "ls -a", "ls -a /usuario/Documentos");
    rees("/usuario/Documentos", "ls clase", "ls /usuario/Documentos/clase");
    rees("/usuario/Documentos", "ls /workspace", "ls /workspace");
    rees("/usuario/Documentos", "grep -i ana acta_reunion.txt", "grep -i ana /usuario/Documentos/acta_reunion.txt");
    rees("/usuario/Documentos", "grep presupuesto", "grep presupuesto");
    rees("/usuario/Documentos", "head balance.csv 2", "head /usuario/Documentos/balance.csv 2");
    rees("/usuario/Documentos", "write nota.txt hola que tal", "write /usuario/Documentos/nota.txt hola que tal");
    rees("/usuario/Documentos", "find acta clase", "find acta /usuario/Documentos/clase");
    rees("/usuario/Documentos", "comprimir clase.zip clase -c secreto", "comprimir /usuario/Documentos/clase.zip /usuario/Documentos/clase -c secreto");
    rees("/usuario/Documentos", "cat \"mi nota.txt\"", "cat \"/usuario/Documentos/mi nota.txt\"");
    rees("/usuario/Documentos", "calc 2+2", "calc 2+2");
    rees("/usuario/Documentos", "cat a.txt | grep x", "cat a.txt | grep x");
    rees("", "cat ~/Documentos/agenda.md", "cat /usuario/Documentos/agenda.md");
    rees("", "cat agenda.md", "cat agenda.md");
    rees("/usuario", "listar", "listar /usuario");
    rees("/usuario", "listar Documentos a*", "listar Documentos a*");

    ck(tc_distancia("lsit", "list", 2) == 1 && tc_distancia("ls", "ls", 2) == 0 && tc_distancia("agneda", "agenda", 2) == 1 && tc_distancia("xyz", "agenda", 2) == 3, "distancia");
    const char *s[4]; int k;
    k = tc_sugiere("lsitar", ORD, sizeof ORD / sizeof ORD[0], s, 4); ck(k >= 1 && !strcmp(s[0], "listar"), "lsitar -> listar");
    k = tc_sugiere("agneda", ORD, sizeof ORD / sizeof ORD[0], s, 4); ck(k >= 1 && !strcmp(s[0], "agenda"), "agneda -> agenda");
    k = tc_sugiere("calcu", ORD, sizeof ORD / sizeof ORD[0], s, 4); ck(k >= 1 && !strcmp(s[0], "calc"), "calcu -> calc (y calculadora)");
    k = tc_sugiere("lsit", ORD, sizeof ORD / sizeof ORD[0], s, 4); ck(k >= 1 && !strcmp(s[0], "listar"), "lsit -> listar primero");
    { const char *m = 0; ck(tc_errata_clara("agneda", ORD, sizeof ORD / sizeof ORD[0], &m) && !strcmp(m, "agenda"), "agneda: errata clara de agenda");
      ck(tc_errata_clara("lsit", ORD, sizeof ORD / sizeof ORD[0], &m) && !strcmp(m, "listar"), "lsit: errata clara de listar");
      ck(!tc_errata_clara("dibuja", ORD, sizeof ORD / sizeof ORD[0], &m) && !tc_errata_clara("muestrame", ORD, sizeof ORD / sizeof ORD[0], &m), "una palabra normal no es errata");
      ck(!tc_errata_clara("cop", ORD, sizeof ORD / sizeof ORD[0], &m), "muy corta: no"); }
    rees("/usuario", "ls", "ls /usuario");
    k = tc_sugiere("zzzz", ORD, sizeof ORD / sizeof ORD[0], s, 4); ck(k == 0, "nada parecido");

    struct al_ent ents[16]; char nueva[300], lista[300]; int r;
    r = tc_completa("lis", "/usuario", ORD, sizeof ORD / sizeof ORD[0], lee, 0, ents, 16, nueva, sizeof nueva, lista, sizeof lista);
    ck(r == 1 && !strcmp(nueva, "listar "), "Tab: lis -> listar");
    r = tc_completa("l", "/usuario", ORD, sizeof ORD / sizeof ORD[0], lee, 0, ents, 16, nueva, sizeof nueva, lista, sizeof lista);
    ck(r == 2 && strstr(lista, "ls") && strstr(lista, "listar") && strstr(lista, "llm"), "Tab: l -> la lista");
    r = tc_completa("calc", "/usuario", ORD, sizeof ORD / sizeof ORD[0], lee, 0, ents, 16, nueva, sizeof nueva, lista, sizeof lista);
    ck(r == 2 && !strcmp(nueva, "calc") && strstr(lista, "calculadora"), "Tab: calc (y calculadora)");
    r = tc_completa("cd Doc", "/usuario", ORD, sizeof ORD / sizeof ORD[0], lee, 0, ents, 16, nueva, sizeof nueva, lista, sizeof lista);
    ck(r == 1 && !strcmp(nueva, "cd Documentos/"), "Tab: ruta de carpeta");
    r = tc_completa("cat Documentos/ac", "/usuario", ORD, sizeof ORD / sizeof ORD[0], lee, 0, ents, 16, nueva, sizeof nueva, lista, sizeof lista);
    ck(r == 1 && !strcmp(nueva, "cat Documentos/acta_reunion.txt "), "Tab: archivo dentro");
    r = tc_completa("cat a", "/usuario/Documentos", ORD, sizeof ORD / sizeof ORD[0], lee, 0, ents, 16, nueva, sizeof nueva, lista, sizeof lista);
    ck(r == 2 && strstr(lista, "acta_reunion.txt") && strstr(lista, "agenda.md") && strstr(lista, "apuntes.txt"), "Tab: varias opciones");
    r = tc_completa("cat ~/Documentos/ag", "/workspace", ORD, sizeof ORD / sizeof ORD[0], lee, 0, ents, 16, nueva, sizeof nueva, lista, sizeof lista);
    ck(r == 1 && !strcmp(nueva, "cat ~/Documentos/agenda.md "), "Tab: con ~");
    r = tc_completa("help agen", "/usuario", ORD, sizeof ORD / sizeof ORD[0], lee, 0, ents, 16, nueva, sizeof nueva, lista, sizeof lista);
    ck(r == 2 && !strcmp(nueva, "help agen") && strstr(lista, "agenda") && strstr(lista, "agentes"), "Tab: help <orden>");
    r = tc_completa("cat zz", "/usuario/Documentos", ORD, sizeof ORD / sizeof ORD[0], lee, 0, ents, 16, nueva, sizeof nueva, lista, sizeof lista);
    ck(r == 0, "Tab: nada");
    printf("test_terminal_647: %d comprobaciones, %d fallos\n", n, fallos);
    return fallos ? 1 : 0;
}
