/* SOMA_653_DESHAZ */
#include <stdio.h>
#include <string.h>
#include "deshaz_core.h"
static int fallos, total;
static void ok(int c, const char *m) { total++; if (!c) { fallos++; printf("FALLO: %s\n", m); } }
int main(void)
{
    struct dz_op o; char ord[1200], fr[600];
    memset(&o, 0, sizeof o);
    ok(dz_orden(&o, ord, sizeof ord, fr, sizeof fr) == 0 && !ord[0], "nada que deshacer");
    dz_pon(&o, DZ_MUEVE, "/usuario/Documentos/receta paella.txt", "/usuario/Proyectos/receta paella.txt");
    ok(dz_orden(&o, ord, sizeof ord, fr, sizeof fr) == 1, "mover");
    ok(!strcmp(ord, "mv \"/usuario/Proyectos/receta paella.txt\" \"/usuario/Documentos/receta paella.txt\""), ord);
    ok(!strcmp(fr, "vuelve receta paella.txt a /usuario/Documentos/receta paella.txt"), fr);
    dz_pon(&o, DZ_PAPELERA, "/usuario/Documentos/acta.txt", "acta (2).txt");
    ok(dz_orden(&o, ord, sizeof ord, fr, sizeof fr) == 1 && !strcmp(ord, "papelera recupera acta (2).txt"), ord);
    ok(!strcmp(fr, "saca acta.txt de la Papelera"), fr);
    dz_pon(&o, DZ_MUEVE, "", "/usuario/x");
    ok(o.tipo == DZ_NADA, "sin origen: nada");
    ok(dz_nombre_papelera("En la Papelera: acta.txt") && !strcmp(dz_nombre_papelera("En la Papelera: acta.txt"), "acta.txt"), "nombre");
    ok(!dz_nombre_papelera("No se pudo mover a la Papelera.") && !dz_nombre_papelera("En la Papelera: ") && !dz_nombre_papelera(0), "no es");
    { char p[8]; dz_pon(&o, DZ_PAPELERA, "/usuario/a", "un nombre muy largo.txt"); dz_orden(&o, p, sizeof p, fr, sizeof fr); ok(strlen(p) == 7, "recorte"); }
    printf("test_deshaz_653: %d/%d bien\n", total - fallos, total);
    return fallos != 0;
}
