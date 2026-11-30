/* SOMA_388_WIFI_REBAJA: una red con clave no se rebaja a abierta (src/core/wifi_politica.h). */
#include <string.h>
#include "soma_test.h"
#include "wifi_politica.h"

/* Lo mismo que hace iwl.c al elegir: de los AP con ese nombre, el de mejor senal que sea valido. -1 = ninguno. */
struct ap { int abierto, rssi; };
static int elige(const struct ap *a, int n, int espera)
{
    int best = -1;
    for (int i = 0; i < n; i++) if (wifi_ap_valido(a[i].abierto, espera) && (best < 0 || a[i].rssi > a[best].rssi)) best = i;
    return best;
}

int main(void)
{
    /* la regla */
    CHECK(wifi_ap_valido(0, 0));
    CHECK(wifi_ap_valido(0, 1));
    CHECK(wifi_ap_valido(1, 0));
    CHECK(!wifi_ap_valido(1, 1));

    /* cuando se espera clave */
    CHECK(wifi_espera_clave("contrasena", 0, 0));
    CHECK(wifi_espera_clave("contrasena", 1, 1));         /* la escribe el usuario: manda lo que escribe */
    CHECK(wifi_espera_clave(0, 1, 0));                    /* guardada con su PMK */
    CHECK(wifi_espera_clave("", 1, 0));
    CHECK(!wifi_espera_clave(0, 1, 1));                   /* guardada como abierta */
    CHECK(!wifi_espera_clave("", 0, 0));
    CHECK(!wifi_espera_clave(0, 0, 0));

    /* el ataque: la red de casa (WPA2, -60 dBm) y un AP falso abierto con el mismo nombre y mas senal (-30 dBm) */
    {
        struct ap a[2] = { { 0, -60 }, { 1, -30 } };
        CHECK_EQ_INT(elige(a, 2, wifi_espera_clave(0, 1, 0)), 0);     /* guardada con clave: la de casa, no el falso */
        CHECK_EQ_INT(elige(a, 2, wifi_espera_clave("x12345678", 0, 0)), 0);
        CHECK_EQ_INT(elige(a, 2, wifi_espera_clave(0, 1, 1)), 1);     /* guardada abierta: la de mas senal, como antes */
    }
    /* solo esta el falso: no se conecta */
    {
        struct ap a[1] = { { 1, -20 } };
        CHECK_EQ_INT(elige(a, 1, wifi_espera_clave(0, 1, 0)), -1);
        CHECK_EQ_INT(elige(a, 1, wifi_espera_clave(0, 0, 0)), 0);     /* una red abierta de verdad, sin clave: se puede */
    }
    /* varios AP cifrados (2,4 y 5 GHz): el de mas senal */
    {
        struct ap a[3] = { { 0, -70 }, { 1, -10 }, { 0, -40 } };
        CHECK_EQ_INT(elige(a, 3, 1), 2);
    }
    CHECK(strlen(WIFI_REBAJA_MOTIVO) > 20);
    for (const char *c = WIFI_REBAJA_MOTIVO; *c; c++) CHECK((unsigned char)*c < 128);   /* el driver lo imprime con kprint */
    TEST_MAIN_END("wifi_politica_388");
}
