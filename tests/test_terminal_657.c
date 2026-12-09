/* SOMA_657_ALIAS: alias y carpetas visitadas */
#include <stdio.h>
#include <string.h>
#include "terminal_core.h"
static int fallos, total;
static void ok(int c, const char *m) { total++; if (!c) { fallos++; printf("FALLO: %s\n", m); } }
int main(void)
{
    char n[48], e[400], t[2000], t2[2000], o[600];
    ok(tc_alias_def("docs = cd ~/Documentos", n, sizeof n, e, sizeof e) && !strcmp(n, "docs") && !strcmp(e, "cd ~/Documentos"), "def con =");
    ok(tc_alias_def("ll listar -r", n, sizeof n, e, sizeof e) && !strcmp(n, "ll") && !strcmp(e, "listar -r"), "def sin =");
    ok(tc_alias_def("x = \"cat a | resume\"", n, sizeof n, e, sizeof e) && !strcmp(e, "cat a | resume"), "comillas");
    ok(!tc_alias_def("docs =", n, sizeof n, e, sizeof e) && !tc_alias_def("= cd", n, sizeof n, e, sizeof e) && !tc_alias_def("a/b = x", n, sizeof n, e, sizeof e), "invalidos");
    tc_alias_pon("", "docs", "cd ~/Documentos", t, sizeof t);
    tc_alias_pon(t, "ll", "listar -r", t2, sizeof t2);
    tc_alias_pon(t2, "docs", "cd ~/Descargas", t, sizeof t);
    ok(!strcmp(t, "ll\tlistar -r\ndocs\tcd ~/Descargas\n"), t);
    ok(tc_alias_expande(t, "ll Documentos", o, sizeof o) && !strcmp(o, "listar -r Documentos"), o);
    ok(!tc_alias_expande(t, "lll", o, sizeof o) && !tc_alias_expande(t, "", o, sizeof o), "no alias");
    tc_alias_pon(t, "ll", 0, t2, sizeof t2);
    ok(!strcmp(t2, "docs\tcd ~/Descargas\n"), "quitar");
    char f[4000] = "", f2[4000];
    tc_frec_suma(f, "/usuario/Proyectos/web", f2, sizeof f2); strcpy(f, f2);
    tc_frec_suma(f, "/usuario/Documentos", f2, sizeof f2); strcpy(f, f2);
    tc_frec_suma(f, "/usuario/Proyectos/web", f2, sizeof f2); strcpy(f, f2);
    tc_frec_suma(f, "/usuario/Proyectos", f2, sizeof f2); strcpy(f, f2);
    ok(!strcmp(f, "2\t/usuario/Proyectos/web\n1\t/usuario/Documentos\n1\t/usuario/Proyectos\n"), f);
    ok(tc_frec_elige(f, "web", o, sizeof o) && !strcmp(o, "/usuario/Proyectos/web"), o);
    ok(tc_frec_elige(f, "PROY", o, sizeof o) && !strcmp(o, "/usuario/Proyectos"), o);   /* por el nombre de la carpeta, no la ruta */
    ok(!tc_frec_elige(f, "zz", o, sizeof o), "nada");
    {   static char g[20000], g2[20000]; g[0] = 0;
        for (int i = 0; i < 105; i++) { char r[40]; snprintf(r, sizeof r, "/usuario/c%d", i); tc_frec_suma(g, r, g2, sizeof g2); strcpy(g, g2); }
        int lin = 0; for (char *z = g; *z; z++) lin += *z == '\n';
        ok(lin == 100, "hasta 100");
    }
    {   /* SOMA_666_RECETAS */
        char u[600]; const char *h = "ls\ncd Documentos\ncomprimir clase.zip clase\nalias x -u 2\n";
        ok(tc_hist_ultimas(h, 2, "alias ", u, sizeof u) == 2 && !strcmp(u, "cd Documentos ; comprimir clase.zip clase"), u);
        ok(tc_hist_ultimas(h, 9, "alias ", u, sizeof u) == 3 && !strcmp(u, "ls ; cd Documentos ; comprimir clase.zip clase"), u);
        ok(tc_hist_ultimas("", 2, 0, u, sizeof u) == 0 && !u[0], "vacio");
        const char *r = tc_receta_paso("cd Documentos ; write a \"x;y\" ; calc SI(1;2;3)", u, sizeof u);
        ok(r && !strcmp(u, "cd Documentos"), u);
        r = tc_receta_paso(r, u, sizeof u); ok(r && !strcmp(u, "write a \"x;y\""), u);
        r = tc_receta_paso(r, u, sizeof u); ok(!r && !strcmp(u, "calc SI(1;2;3)"), u);
        ok(!tc_receta_paso("ls", u, sizeof u) && !strcmp(u, "ls"), "una sola");
    }
    {   char r[400];
        ok(tc_reescribe("/usuario/Documentos", "listar a* -r", r, sizeof r) && !strcmp(r, "listar /usuario/Documentos a* -r"), r);
        ok(!tc_reescribe("/usuario/Documentos", "listar clase", r, sizeof r) || strstr(r, "a*") == 0, "listar carpeta: como antes");
    }
    printf("test_terminal_657: %d/%d bien\n", total - fallos, total);
    return fallos != 0;
}
