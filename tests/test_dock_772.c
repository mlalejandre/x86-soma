/* SOMA_772_DOCK: las cuentas del dock (src/ui/dock_geom.h). */
#include <stdio.h>
#include <string.h>
#include "dock_geom.h"

static int ok_n, fallos_n;
#define CK(c, ...) do { if (c) ok_n++; else { fallos_n++; printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

int main(void)
{
    struct dock_g g;
    dock_geom(1920, 1080, 1, 40, 3, &g);
    CK(g.abajo && g.y + g.h == 1080, "barra arriba: abajo (%d,%d)", g.x, g.y); CK(g.x + g.w == 1920, "a la derecha");   /* SOMA_794_DOCK_SOLAPA: en la esquina derecha, pegada a los bordes */
    CK(g.w == 2 * DOCK_PAD + 3 * (DOCK_ICO + DOCK_GAP) + DOCK_SEP - DOCK_GAP + DOCK_ICO, "ancho con 3 y la Papelera");
    struct dock_g a; dock_geom(1920, 1080, 0, 40, 3, &a);
    CK(!a.abajo && a.y == 0, "barra abajo: arriba");
    struct dock_g v; dock_geom(1920, 1080, 1, 40, 0, &v);
    CK(v.w == 2 * DOCK_PAD + DOCK_ICO, "sin lanzadores: solo la Papelera");
    CK(dock_hit(&g, 3, dock_cx(&g, 3, 0), dock_cy(&g)) == 0, "el primero");
    CK(dock_hit(&g, 3, dock_cx(&g, 3, 2), dock_cy(&g)) == 2, "el tercero");
    CK(dock_hit(&g, 3, dock_cx(&g, 3, DOCK_PAPELERA), dock_cy(&g)) == DOCK_PAPELERA, "la Papelera");
    CK(dock_hit(&g, 3, g.x + 2, dock_cy(&g)) == DOCK_HUECO, "el borde de la pastilla");
    CK(dock_hit(&g, 3, g.x - 5, dock_cy(&g)) == DOCK_FUERA, "fuera");
    CK(dock_hueco(&g, 3, g.x) == 0 && dock_hueco(&g, 3, dock_cx(&g, 3, 1) + 1) == 2 && dock_hueco(&g, 3, g.x + g.w) == 3, "donde cae");
    int it[DOCK_MAX] = { 10, 20, 30 }, n = 3;
    CK(dock_pon(it, &n, 1, 40) && n == 4 && it[1] == 40 && it[2] == 20, "anadir en medio");
    CK(dock_pon(it, &n, 0, 30) && it[0] == 30 && it[1] == 10 && n == 4, "mover uno que ya estaba al principio");
    CK(dock_pon(it, &n, 4, 30) && it[3] == 30 && it[0] == 10 && n == 4, "y al final");
    CK(!dock_pon(it, &n, 3, 30), "en su sitio: nada");
    CK(dock_quita(it, &n, 40) && n == 3 && it[0] == 10 && it[1] == 20, "quitar");
    int m[DOCK_MAX]; int k = 0; for (int i = 0; i < DOCK_MAX; ++i) m[k++] = i;
    CK(!dock_pon(m, &k, 0, 99) && k == DOCK_MAX, "lleno: no cabe otro");
    CK(dock_se_ve(DOCK_VISIBLE, 1, 0, 0) && dock_se_ve(DOCK_SI_TAPA, 0, 0, 0) && !dock_se_ve(DOCK_SI_TAPA, 1, 0, 0), "visible / si lo tapa una ventana");
    CK(!dock_se_ve(DOCK_SIEMPRE, 0, 0, 0) && dock_se_ve(DOCK_SIEMPRE, 1, 1, 0) && dock_se_ve(DOCK_SIEMPRE, 0, 0, 1), "oculto: sale con el raton o con un menu");
    CK(dock_llama(&g, 1920, 1080, 1900, 1079) && !dock_llama(&g, 1920, 1080, 100, 1079) && !dock_llama(&g, 1920, 1080, 1900, 1000), "el borde de abajo, a su altura");
    CK(dock_llama(&a, 1920, 1080, 1900, 0), "o el de arriba");
    printf("test_dock_772: %d comprobaciones, %d fallos\n", ok_n + fallos_n, fallos_n);
    return fallos_n ? 1 : 0;
}
