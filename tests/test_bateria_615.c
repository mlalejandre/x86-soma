/* SOMA_615_BATERIA: cuando avisa la bateria (src/ui/bateria_aviso.h) */
#include <stdio.h>
#include "../src/ui/bateria_aviso.h"
static int fallos;
#define CK(c, ...) do { if (!(c)) { fallos++; printf("FALLO: " __VA_ARGS__); printf("\n"); } } while (0)
int main(void)
{
    struct bat_av s = { 0 };
    int vistos[5] = { 0 };
    for (int p = 100; p >= 0; --p) vistos[bat_aviso(&s, p, 0)]++;      /* se descarga del todo: un aviso de cada */
    CK(vistos[BAT_AV_BAJA] == 1 && vistos[BAT_AV_MUY_BAJA] == 1 && vistos[BAT_AV_AGOTADA] == 1 && !vistos[BAT_AV_CARGADA], "descarga %d %d %d", vistos[1], vistos[2], vistos[3]);
    struct bat_av t = { 0 };
    CK(bat_aviso(&t, 20, 0) == BAT_AV_BAJA, "al 20 %% avisa");
    CK(bat_aviso(&t, 20, 0) == BAT_AV_NADA && bat_aviso(&t, 21, 0) == BAT_AV_NADA && bat_aviso(&t, 19, 0) == BAT_AV_NADA, "una sola vez aunque oscile");
    CK(bat_aviso(&t, 24, 0) == BAT_AV_NADA && bat_aviso(&t, 20, 0) == BAT_AV_BAJA, "tras subir unos puntos se rearma");
    struct bat_av u = { 0 };
    CK(bat_aviso(&u, 4, 0) == BAT_AV_AGOTADA, "arrancar al 4 %%: casi agotada");
    CK(bat_aviso(&u, 4, 0) == BAT_AV_NADA && bat_aviso(&u, 3, 0) == BAT_AV_NADA, "y no repite");
    CK(bat_aviso(&u, 5, 1) == BAT_AV_NADA && bat_aviso(&u, 5, 0) == BAT_AV_AGOTADA, "enchufar y desenchufar rearma");
    struct bat_av v = { 0 };
    CK(bat_aviso(&v, 99, 1) == BAT_AV_NADA && bat_aviso(&v, 100, 1) == BAT_AV_CARGADA && bat_aviso(&v, 100, 2) == BAT_AV_NADA, "cargada una vez");
    CK(bat_aviso(&v, 94, 0) == BAT_AV_NADA && bat_aviso(&v, 100, 1) == BAT_AV_CARGADA, "tras gastar algo, otra vez");
    CK(bat_aviso(&v, -1, 0) == BAT_AV_NADA, "sin bateria, nada");
    CK(bat_nivel_color(50, 0) == 0 && bat_nivel_color(20, 0) == 1 && bat_nivel_color(9, 0) == 2 && bat_nivel_color(9, 1) == 0, "colores");
    printf("test_bateria_615: %s\n", fallos ? "FALLOS" : "TODO BIEN");
    return fallos ? 1 : 0;
}
