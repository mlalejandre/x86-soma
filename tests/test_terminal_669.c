/* SOMA_669_UNIX */
#include <stdio.h>
#include <string.h>
#include "terminal_core.h"
static int fallos, total;
static void u(const char *in, const char *esp)
{
    char o[400]; total++; int r = tc_unix(in, o, sizeof o);
    if ((esp && (!r || strcmp(o, esp))) || (!esp && r)) { fallos++; printf("FALLO '%s' -> %d '%s' (esperaba '%s')\n", in, r, o, esp ? esp : "(nada)"); }
}
int main(void)
{
    u("find . -name *.txt", "listar . *.txt -r");
    u("find Documentos -name \"*.md\" -type f", "listar Documentos *.md -r -f");
    u("find receta", 0);
    u("grep -r paella .", "contiene paella .");
    u("grep -ri Paella Documentos", "contiene Paella Documentos");
    u("grep paella nota.txt", 0);
    u("du -sh .", "listar . -r -c"); u("du -h", "listar . -r -c"); u("du Documentos", 0);
    u("mkdir -p Viajes/2026", "mkdir Viajes/2026");
    u("ls -la Documentos", "ls Documentos"); u("ls -lt", "ls"); u("ls", 0);
    u("rm -r clase", "rm clase"); u("rm -rf clase", "rm -f clase");
    u("head -3 balance.csv", "head -n 3 balance.csv"); u("tail -10 log.txt", "tail -n 10 log.txt"); u("head -n 2 a", 0);
    u("ls | sort", 0);
    {   char r[400];
        total++; if (!tc_reescribe("/usuario/Documentos", "listar . *.txt -r", r, sizeof r) || strcmp(r, "listar /usuario/Documentos *.txt -r")) { fallos++; printf("FALLO listar . '%s'\n", r); }
        total++; if (!tc_reescribe("/usuario/Documentos", "contiene paella .", r, sizeof r) || strcmp(r, "contiene paella /usuario/Documentos")) { fallos++; printf("FALLO contiene . '%s'\n", r); }
    }
    char x[200]; int sep; const char *r;
    r = tc_secuencia("cd ~/Documentos && ls ; cat \"a;b\"", x, sizeof x, &sep); total++; if (!r || sep != 2 || strcmp(x, "cd ~/Documentos")) { fallos++; printf("FALLO sec1 '%s'\n", x); }
    r = tc_secuencia(r, x, sizeof x, &sep); total++; if (!r || sep != 1 || strcmp(x, "ls")) { fallos++; printf("FALLO sec2 '%s'\n", x); }
    r = tc_secuencia(r, x, sizeof x, &sep); total++; if (r || sep || strcmp(x, "cat \"a;b\"")) { fallos++; printf("FALLO sec3 '%s'\n", x); }
    r = tc_secuencia("ls | sort", x, sizeof x, &sep); total++; if (r || sep || strcmp(x, "ls | sort")) { fallos++; printf("FALLO sec4\n"); }
    r = tc_secuencia("a || b", x, sizeof x, &sep); total++; if (r || sep || strcmp(x, "a || b")) { fallos++; printf("FALLO sec5\n"); }
    {   char sg[100]; total++; if (tc_siguiente("cd Documentos && ls", "", sg, sizeof sg)) { fallos++; printf("FALLO siguiente con &&\n"); } }
    {   char m[200];   /* SOMA_671_CONFIRMA */
        total++; if (tc_peligrosa("rm -f /usuario/a.txt", m, sizeof m) != 1 || strcmp(m, "lo borra para siempre")) { fallos++; printf("FALLO pel rm\n"); }
        total++; if (tc_peligrosa("papelera vacia", m, sizeof m) != 1) { fallos++; printf("FALLO pel papelera\n"); }
        total++; if (tc_peligrosa("papelera lista", m, sizeof m) != 0) { fallos++; printf("FALLO pel papelera lista\n"); }
        total++; if (tc_peligrosa("write \"/usuario/mi nota.txt\" hola", m, sizeof m) != 2 || strcmp(m, "/usuario/mi nota.txt")) { fallos++; printf("FALLO pel write '%s'\n", m); }
        total++; if (tc_peligrosa("ls", m, sizeof m) || tc_peligrosa("rmx", m, sizeof m) || tc_peligrosa("haltx", m, sizeof m)) { fallos++; printf("FALLO pel nada\n"); }
        total++; if (tc_peligrosa("halt", m, sizeof m) != 1) { fallos++; printf("FALLO pel halt\n"); }
    }
    {   static const char *const S[] = { "s", "Si", "s\303\255!", "vale", " ok ", 0 }, *const N[] = { "n", "No", "cancela", "mejor no", 0 };
        for (int i = 0; S[i]; i++) { total++; if (tc_respuesta_si(S[i]) != 1) { fallos++; printf("FALLO si '%s'\n", S[i]); } }
        for (int i = 0; N[i]; i++) { total++; if (tc_respuesta_si(N[i]) != -1) { fallos++; printf("FALLO no '%s'\n", N[i]); } }
        total++; if (tc_respuesta_si("ls") || tc_respuesta_si("sin") || tc_respuesta_si("")) { fallos++; printf("FALLO otra\n"); }
    }
    {   char o[200], nt[100]; total++; if (tc_sinonimo("borra b.txt definitivamente", o, sizeof o, nt, sizeof nt) != 0) { fallos++; printf("FALLO sin definitivamente\n"); } }
    printf("test_terminal_669: %d/%d bien\n", total - fallos, total);
    return fallos != 0;
}
