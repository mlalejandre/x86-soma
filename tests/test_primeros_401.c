/* SOMA_401_PRIMEROS_RED: la lista de WiFi del asistente (src/ui/primeros_logica.h). */
#include <stdio.h>
#include <string.h>
#include "soma_test.h"
#include "primeros_logica.h"

static struct pp_red r(const char *s, int rssi, int sec, int g) { struct pp_red x; memset(&x, 0, sizeof x); strncpy(x.ssid, s, 32); x.rssi = rssi; x.sec = sec; x.guardada = g; return x; }

int main(void)
{
    /* el paso de la red va justo despues del teclado y antes de la contrasena */
    CHECK_EQ_INT(pp_mueve(PP_TECLADO, PPA_SIGUE), PP_RED); CHECK_EQ_INT(pp_mueve(PP_RED, PPA_SIGUE), PP_CLAVE);
    CHECK_EQ_INT(pp_mueve(PP_RED, PPA_ATRAS), PP_TECLADO); CHECK(!strcmp(pp_nombre(PP_RED), "Red"));
    /* una fila por nombre (la mejor senal), sin nombres vacios, de mejor a peor */
    struct pp_red in[12], out[PP_RED_FILAS];
    int n = 0;
    in[n++] = r("Casa", -70, 3, 0); in[n++] = r("", -30, 0, 0); in[n++] = r("Vecino", -60, 3, 0); in[n++] = r("Casa", -50, 3, 1);
    in[n++] = r("Bar", -80, 0, 0); in[n++] = r("Casa_5G", -65, 4, 0);
    int k = pp_redes_ordena(in, n, out, PP_RED_FILAS);
    CHECK_EQ_INT(k, 4);
    CHECK(!strcmp(out[0].ssid, "Casa") && out[0].rssi == -50 && out[0].guardada == 1);
    CHECK(!strcmp(out[1].ssid, "Vecino")); CHECK(!strcmp(out[2].ssid, "Casa_5G")); CHECK(!strcmp(out[3].ssid, "Bar"));
    /* "Casa" y "Casa_5G" son redes distintas; un nombre que es prefijo de otro tambien */
    n = 0; in[n++] = r("Casa_5G", -40, 3, 0); in[n++] = r("Casa", -45, 3, 0);
    CHECK_EQ_INT(pp_redes_ordena(in, n, out, PP_RED_FILAS), 2);
    /* llena: quedan las mejores */
    n = 0; for (int i = 0; i < 12; i++) { char s[16]; snprintf(s, sizeof s, "R%d", i); in[n++] = r(s, -90 + i * 5, 3, 0); }
    k = pp_redes_ordena(in, n, out, PP_RED_FILAS);
    CHECK_EQ_INT(k, PP_RED_FILAS);
    for (int i = 0; i < k; i++) { char s[16]; snprintf(s, sizeof s, "R%d", 11 - i); CHECK(!strcmp(out[i].ssid, s)); }
    CHECK_EQ_INT(pp_redes_ordena(in, 0, out, PP_RED_FILAS), 0);
    /* barras */
    CHECK_EQ_INT(pp_barras(-40), 4); CHECK_EQ_INT(pp_barras(-60), 3); CHECK_EQ_INT(pp_barras(-70), 2); CHECK_EQ_INT(pp_barras(-80), 1); CHECK_EQ_INT(pp_barras(-95), 0);
    /* las filas caben dentro de la tarjeta */
    struct pp_rect t = pp_tarjeta(1920, 1080);
    for (int i = 0; i < PP_RED_FILAS; i++) { struct pp_rect f = pp_fila_red(1920, 1080, i); CHECK(f.x >= t.x && f.x + f.w <= t.x + t.w && f.y + f.h <= t.y + t.h); }
    TEST_MAIN_END("primeros_401");
}
