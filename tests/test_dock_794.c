/* SOMA_794_DOCK_SOLAPA: el dock como solapa que sale del borde (src/ui/dock_geom.h). */
#include <stdio.h>
#include <string.h>
#include "dock_geom.h"

static int ok_n, fallos_n;
#define CK(c, ...) do { if (c) ok_n++; else { fallos_n++; printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

int main(void)
{
    struct dock_g g, a;
    dock_geom(1920, 1080, 1, 40, 3, &g);
    CK(g.abajo && g.y + g.h == 1080 && g.h == DOCK_ALTO, "barra arriba: pegada al borde de abajo (%d,%d)", g.y, g.h);
    CK(g.x + g.w == 1920, "a la derecha, pegada al borde (%d..%d)", g.x, g.x + g.w);
    dock_geom(1920, 1080, 0, 40, 3, &a);
    CK(!a.abajo && a.y == 0 && a.x == g.x, "barra abajo: pegada al borde de arriba, a la derecha");
    struct dock_g c; dock_geom(1366, 768, 1, 40, DOCK_MAX, &c);
    CK(c.x >= 0 && c.x + c.w <= 1366, "con 12 lanzadores cabe en 1366 (%d..%d)", c.x, c.x + c.w);
    int32_t px, py, pw, ph;
    dock_pestana(&g, 1080, &px, &py, &pw, &ph);
    CK(py + ph == 1080 && px + pw / 2 == g.x + g.w / 2 && pw == DOCK_PEST_W, "la pestana, en el borde y centrada bajo la solapa");
    dock_pestana(&a, 1080, &px, &py, &pw, &ph);
    CK(py == 0, "con la barra abajo, arriba");
    int32_t m = g.x + g.w / 2;
    CK(dock_llama(&g, 1920, 1080, m, 1079) && dock_llama(&g, 1920, 1080, 1919, 1079), "el borde, bajo la solapa y en la esquina");
    CK(dock_llama(&g, 1920, 1080, m, 1080 - DOCK_PEST_H - 3), "sobre la pestana (un poco por encima del borde)");
    CK(!dock_llama(&g, 1920, 1080, m, 1080 - DOCK_PEST_H - 20), "mas arriba, no");
    CK(!dock_llama(&g, 1920, 1080, 960, 1079), "en el medio de la pantalla, no");
    CK(!dock_llama(&g, 1920, 1080, g.x - 41, 1079) && !dock_llama(&g, 1920, 1080, g.x + g.w + 40, 1079) && dock_llama(&g, 1920, 1080, g.x - 39, 1079),
       "el borde solo a lo ancho de la solapa (con 40 de margen)");
    CK(dock_llama(&a, 1920, 1080, m, 0) && !dock_llama(&a, 1920, 1080, m, 1079), "con la barra abajo, el borde de arriba");
    CK(dock_cerca(&g, g.x - 10, g.y - 10, 20) && dock_cerca(&g, g.x + g.w + 10, 1070, 20) && !dock_cerca(&g, g.x + g.w + 30, 1070, 20) &&
       !dock_cerca(&g, m, g.y - 30, 20), "cerca de la solapa sacada, por los dos lados");
    CK(dock_cerca(&a, m, a.y + a.h + 10, 20) && !dock_cerca(&a, m, a.y + a.h + 30, 20), "y colgando de arriba");
    CK(dock_hit(&g, 3, dock_cx(&g, 3, 1), dock_cy(&g)) == 1 && dock_hit(&g, 3, dock_cx(&g, 3, DOCK_PAPELERA), 1079) == DOCK_PAPELERA,
       "los iconos, hasta el borde");
    CK(dock_cy(&g) - DOCK_ICO / 2 >= g.y + 6 && dock_cy(&g) + DOCK_ICO / 2 <= g.y + g.h - 8, "sitio para la marca de abierta, del lado del borde");
    printf("test_dock_794: %d comprobaciones, %d fallos\n", ok_n + fallos_n, fallos_n);
    return fallos_n ? 1 : 0;
}
