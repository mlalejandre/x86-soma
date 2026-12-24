/* SOMA_1062_OBS_NUCLEO: el nucleo del Observatorio, con un entorno simulado (emisores a distancias conocidas, con ruido) y con lineas
 * de grabacion buenas, malas y al azar. */
#include "../src/apps/obs_suelo.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/apps/obs_nucleo.h"

static int fallos, hechas;
#define OK(c, ...) do { hechas++; if (!(c)) { fallos++; printf("FALLA (linea %d): ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static uint32_t semilla = 12345;
static uint32_t azar(void) { semilla = semilla * 1664525u + 1013904223u; return semilla >> 8; }
static double ruido(double amp) { return ((double)(azar() % 20001) / 10000.0 - 1.0) * amp; }   /* uniforme en [-amp, amp] */

static struct obs o;                           /* grande: fuera de la pila */

static struct obs_medida med(uint64_t t, int tipo, uint8_t ult, int rssi, uint16_t mhz, const char *nombre)
{
    struct obs_medida m; memset(&m, 0, sizeof m);
    m.t_ms = t; m.tipo = (uint8_t)tipo; m.id[0] = 0x10; m.id[1] = 0x22; m.id[2] = 0x33; m.id[3] = 0x44; m.id[4] = 0x55; m.id[5] = ult;
    m.rssi = (int8_t)rssi; m.rssi2 = OBS_SIN_DATO; m.tx = OBS_TX_NO; m.mhz = mhz; m.fab = OBS_FAB_NO;
    snprintf(m.nombre, sizeof m.nombre, "%s", nombre);
    return m;
}
/* la intensidad que llega de un emisor a d metros, con el modelo y un ruido */
static int llega(double p0, double n, double d, double amp) { return (int)lround(p0 - 10.0 * n * log10(d) + ruido(amp)); }

static int cuenta(int tipo, int emisor)
{
    struct obs_evento ev; int k = 0;
    struct obs copia_ev; (void)copia_ev;
    uint32_t saca = o.ev_saca;
    while (obs_evento_saca(&o, &ev)) if (ev.tipo == tipo && (emisor < 0 || ev.emisor == emisor)) k++;
    o.ev_saca = saca;                          /* se dejan sin leer para la cuenta siguiente */
    return k;
}

int main(void)
{
    /* 1. la formula de la distancia contra la de verdad */
    double peor = 0;
    for (int n10 = 20; n10 <= 40; n10 += 5)
        for (int r = -95; r <= -30; r++) {
            double real = 1000.0 * pow(10.0, (-40.0 - r) / (n10));
            if (real < OBS_DIST_MIN * 1.01 || real > OBS_DIST_MAX * 0.99) continue;
            double d = obs_distancia_mm(r * 256, -40 * 256, n10 * 256 / 10);
            double n_real = (n10 * 256 / 10) / 256.0;                    /* el exponente tal como cabe en q8 */
            real = 1000.0 * pow(10.0, (-40.0 - r) / (10.0 * n_real));
            double err = fabs(d - real); err = (err > 0.5 ? err - 0.5 : 0) / real; if (err > peor) peor = err;
        }
    OK(peor < 0.0005, "distancia: error relativo maximo %.5f", peor);
    OK(obs_distancia_mm(-40 * 256, -40 * 256, 512) == 1000, "a la intensidad de 1 m, 1 m: %u", obs_distancia_mm(-40 * 256, -40 * 256, 512));
    OK(obs_distancia_mm(-60 * 256, -40 * 256, 512) >= 9990 && obs_distancia_mm(-60 * 256, -40 * 256, 512) <= 10010, "20 dB menos al aire libre son 10 m");
    OK(obs_distancia_mm(20 * 256, -40 * 256, 512) == OBS_DIST_MIN && obs_distancia_mm(-127 * 256, 20 * 256, 256) == OBS_DIST_MAX, "acotada");
    OK(obs_distancia_mm(-60 * 256, -40 * 256, 0) > 0 && obs_distancia_mm(-60 * 256, -40 * 256, 100000) > 0, "exponentes absurdos no rompen nada");

    /* 2. un router quieto a 4 m, entre paredes, con 3 dB de ruido, oido cada 5 s durante 5 minutos */
    obs_inicia(&o, 1000);
    int ia = -1; uint64_t t = 1000;
    for (int k = 0; k < 60; k++, t += 5000) {
        struct obs_medida m = med(t, OBS_T_WIFI, 0xA0, llega(-38, 3, 4.0, 3), 2437, "CASA");
        ia = obs_mide(&o, &m); obs_tic(&o, t);
    }
    const struct obs_emisor *e = &o.e[ia];
    OK(ia == 0 && e->estado == OBS_E_PRESENTE && e->n_medidas == 60, "el router esta presente");
    OK(e->dist_mm > 3300 && e->dist_mm < 4800, "router a 4 m: sale a %u mm", e->dist_mm);
    OK(e->dist_lo_mm < 4000 && e->dist_hi_mm > 4000 && e->dist_lo_mm <= e->dist_mm && e->dist_mm <= e->dist_hi_mm, "el anillo contiene la distancia de verdad: %u..%u", e->dist_lo_mm, e->dist_hi_mm);
    OK(cuenta(OBS_EV_APARECE, ia) == 1, "aparece una vez");
    OK(cuenta(OBS_EV_SE_ACERCA, ia) == 0 && cuenta(OBS_EV_SE_ALEJA, ia) == 0, "quieto: el ruido no dispara avisos de movimiento");
    OK(e->h_n == 60 && e->rssi_min <= e->rssi_max && !strcmp(e->nombre, "CASA") && e->mhz == 2437, "historial y datos");
    OK(e->tend_q8 > -256 * 6 && e->tend_q8 < 256 * 6, "quieto: tendencia casi nula (%d)", e->tend_q8);

    /* 3. calibrar: se le dice que esta a 4 m exactos */
    OK(obs_calibra(&o, (uint32_t)ia, 4000) == 0 && e->calibrado, "calibra");
    OK(e->dist_mm >= 3960 && e->dist_mm <= 4040, "calibrado: %u mm", e->dist_mm);
    OK(obs_calibra(&o, 999, 4000) == -1 && obs_calibra(&o, (uint32_t)ia, 1) == -1, "calibraciones imposibles");

    /* 4. unos auriculares LE que se alejan de 1 a 9 m en un minuto y medio */
    int ib = -1;
    for (int k = 0; k < 90; k++, t += 1000) {
        double d = 1.0 + 8.0 * k / 89.0;
        struct obs_medida m = med(t, OBS_T_BT_LE, 0xB0, llega(-59, 3, d, 2), 0, "Cascos"); m.dir = OBS_D_ALEATORIA_FIJA;
        ib = obs_mide(&o, &m); obs_tic(&o, t);
        struct obs_medida r = med(t, OBS_T_WIFI, 0xA0, llega(-38, 3, 4.0, 3), 2437, "");   /* el router sigue ahi y calla su nombre */
        obs_mide(&o, &r);
    }
    const struct obs_emisor *b = &o.e[ib];
    OK(ib == 1 && b->dir == OBS_D_ALEATORIA_FIJA, "los cascos son otro emisor");
    OK(cuenta(OBS_EV_SE_ALEJA, ib) >= 2 && cuenta(OBS_EV_SE_ACERCA, ib) == 0, "se aleja: %d avisos, %d de acercarse", cuenta(OBS_EV_SE_ALEJA, ib), cuenta(OBS_EV_SE_ACERCA, ib));
    OK(b->dist_mm > 6000 && b->dist_mm < 12500, "al final esta a unos 9 m: %u mm", b->dist_mm);
    OK(b->tend_q8 < 0, "tendencia negativa: %d", b->tend_q8);
    OK(!strcmp(o.e[ia].nombre, "CASA"), "un nombre vacio no borra el que se sabia");
    OK(o.e[ia].calibrado && o.e[ia].dist_mm > 3000 && o.e[ia].dist_mm < 5300, "el router sigue calibrado: %u", o.e[ia].dist_mm);

    /* 5. los cascos callan: desaparecen; vuelven */
    for (int k = 0; k < 70; k++, t += 1000) { struct obs_medida r = med(t, OBS_T_WIFI, 0xA0, -56, 2437, "CASA"); obs_mide(&o, &r); obs_tic(&o, t); }
    OK(b->estado == OBS_E_PERDIDO && cuenta(OBS_EV_DESAPARECE, ib) == 1, "desaparece al minuto de callar");
    OK(o.e[ia].estado == OBS_E_PRESENTE && cuenta(OBS_EV_DESAPARECE, ia) == 0, "el router no");
    OK(obs_presentes(&o) == 1, "queda 1 presente");
    { struct obs_medida m = med(t, OBS_T_BT_LE, 0xB0, -62, 0, "Cascos"); m.dir = OBS_D_ALEATORIA_FIJA; obs_mide(&o, &m); }
    OK(b->estado == OBS_E_PRESENTE && cuenta(OBS_EV_VUELVE, ib) == 1 && cuenta(OBS_EV_APARECE, ib) == 1, "vuelve (y no cuenta como nuevo)");
    OK(b->dist_mm < 2500, "al volver no arrastra la distancia de antes: %u", b->dist_mm);

    /* 6. un fantasma (se oye una vez) no es un emisor */
    { struct obs_medida m = med(t, OBS_T_BT_LE, 0xC0, -90, 0, ""); m.dir = OBS_D_ROTATORIA; int ic = obs_mide(&o, &m);
      OK(ic == 2 && o.e[ic].estado == OBS_E_CANDIDATO && cuenta(OBS_EV_APARECE, ic) == 0, "candidato sin aviso");
      obs_tic(&o, t + 61000);
      OK(o.e[ic].estado == OBS_E_LIBRE && cuenta(OBS_EV_DESAPARECE, ic) == 0, "y se olvida sin aviso"); }

    /* 7. medidas que no valen */
    { struct obs_medida m = med(t, 9, 1, -50, 0, ""); OK(obs_mide(&o, &m) == -1, "tipo desconocido");
      m = med(t, OBS_T_WIFI, 1, -127, 0, ""); OK(obs_mide(&o, &m) == -1, "intensidad imposible");
      m = med(t, OBS_T_WIFI, 1, -50, 0, ""); memset(m.id, 0, 6); OK(obs_mide(&o, &m) == -1, "direccion a cero");
      m = med(t, OBS_T_WIFI, 1, -50, 0, ""); m.dir = 7; OK(obs_mide(&o, &m) == -1 && o.descartadas == 4, "clase de direccion desconocida"); }

    /* 8. las dos antenas: vale la que mejor oye, y se recuerda la diferencia */
    obs_inicia(&o, 0);
    for (int k = 0; k < 30; k++) { struct obs_medida m = med((uint64_t)k * 1000, OBS_T_WIFI, 0xA0, -70, 5180, "X"); m.rssi2 = -60; obs_mide(&o, &m); }
    OK(o.e[0].rssi_q8 == -60 * 256 && o.e[0].dif_ant_q8 < -9 * 256 && o.e[0].dif_ant_q8 > -11 * 256, "dos antenas: %d, dif %d", o.e[0].rssi_q8, o.e[0].dif_ant_q8);
    OK(o.e[0].p0_q8 == o.conf.p0_wifi5_q8, "en 5 GHz, su intensidad a 1 m");
    { struct obs_medida m = med(1, OBS_T_BT_LE, 0xD0, -63, 0, ""); m.tx = 4; int i = obs_mide(&o, &m);
      OK(o.e[i].p0_q8 == (4 - 59) * 256, "un LE que anuncia su potencia: P0 = %d", o.e[i].p0_q8); }

    /* 9. el mismo aparato */
    { const uint8_t a[6] = { 0x10, 0x22, 0x33, 0x44, 0x55, 0xA0 }, b2[6] = { 0x10, 0x22, 0x33, 0x44, 0x55, 0xA4 }, c2[6] = { 0x12, 0x22, 0x33, 0x44, 0x55, 0xA1 },
                    d2[6] = { 0x10, 0x22, 0x33, 0x44, 0x56, 0xA0 }, f2[6] = { 0x10, 0x22, 0x33, 0x44, 0x55, 0xC0 }, g2[6] = { 0x90, 0x22, 0x33, 0x44, 0x55, 0xA0 };
      OK(obs_mismo_aparato(a, b2) && obs_mismo_aparato(a, c2) && !obs_mismo_aparato(a, a) && !obs_mismo_aparato(a, d2) && !obs_mismo_aparato(a, f2) && !obs_mismo_aparato(a, g2), "mismo aparato");
      struct obs_medida m = med(2, OBS_T_WIFI, 0xA4, -61, 2412, "X-invitados"); int i = obs_mide(&o, &m);
      OK(o.e[i].grupo == 0 && o.e[0].grupo == 0, "las dos redes del router, un grupo");
      m = med(2, OBS_T_BT_LE, 0xA5, -61, 0, ""); i = obs_mide(&o, &m);
      OK(o.e[i].grupo == i, "un Bluetooth no se agrupa con un router"); }
    { const uint8_t pub[6] = { 0x10, 0, 0, 0, 0, 1 }, fija[6] = { 0xC5, 0, 0, 0, 0, 1 }, rpa[6] = { 0x45, 0, 0, 0, 0, 1 }, nrpa[6] = { 0x05, 0, 0, 0, 0, 1 }, loc[6] = { 0x02, 0, 0, 0, 0, 1 };
      OK(obs_dir_bt_le(pub, 0) == OBS_D_PUBLICA && obs_dir_bt_le(fija, 1) == OBS_D_ALEATORIA_FIJA && obs_dir_bt_le(rpa, 1) == OBS_D_ROTATORIA && obs_dir_bt_le(nrpa, 1) == OBS_D_ROTATORIA, "clases de direccion LE");
      OK(obs_dir_wifi(pub) == OBS_D_PUBLICA && obs_dir_wifi(loc) == OBS_D_ROTATORIA, "clases de direccion Wi-Fi"); }
    OK(obs_canal_a_mhz(1) == 2412 && obs_canal_a_mhz(13) == 2472 && obs_canal_a_mhz(14) == 2484 && obs_canal_a_mhz(36) == 5180 && obs_canal_a_mhz(165) == 5825 && !obs_canal_a_mhz(0) && !obs_canal_a_mhz(20) && !obs_canal_a_mhz(500), "canales");

    /* 10. mas emisores de los que caben: se reciclan los que callan, sin tocar a los que siguen */
    obs_inicia(&o, 0); t = 0;
    for (int k = 0; k < 2; k++, t += 1000) { struct obs_medida m = med(t, OBS_T_WIFI, 0xA0, -50, 2437, "FIJO"); obs_mide(&o, &m); }
    for (int k = 0; k < 2000; k++, t += 50) {
        struct obs_medida m = med(t, OBS_T_BT_LE, 1, -80, 0, ""); m.dir = OBS_D_ROTATORIA;
        m.id[2] = (uint8_t)(k >> 8); m.id[3] = (uint8_t)k;
        int i = obs_mide(&o, &m); OK(i >= 0 && i < OBS_MAX_EMISORES, "indice dentro");
        if (k % 2) obs_mide(&o, &m);                                      /* la mitad se confirman */
        if (k % 20 == 0) { struct obs_medida f = med(t, OBS_T_WIFI, 0xA0, -50, 2437, "FIJO"); obs_mide(&o, &f); obs_tic(&o, t); }
    }
    OK(o.n == OBS_MAX_EMISORES && o.reciclados > 0, "tabla llena y reciclada (%u)", o.reciclados);
    OK(o.e[0].estado == OBS_E_PRESENTE && !strcmp(o.e[0].nombre, "FIJO") && o.e[0].n_medidas > 50, "el que sigue emitiendo no se recicla");
    OK(o.ev_perdidos > 0 && o.ev_pon - o.ev_saca <= OBS_MAX_EVENTOS, "la cola de avisos no crece sin limite");
    { struct obs_evento ev; int k = 0; while (obs_evento_saca(&o, &ev)) k++; OK(k == OBS_MAX_EVENTOS && !obs_evento_saca(&o, &ev), "se leen los ultimos %d", k); }

    /* 11. puntos de observacion */
    obs_inicia(&o, 0);
    OK(o.punto == 0 && obs_punto_pon(&o, 3000, 0, 0, "salon") == 1 && o.punto == 1 && obs_punto_pon(&o, 0, 0, 0, "x") == 0 && o.punto == 0 && obs_punto_pon(&o, 3000, 0, 0, 0) == 1, "puntos");
    { struct obs_medida m = med(5, OBS_T_WIFI, 0xA0, -50, 2437, ""); int i = obs_mide(&o, &m); OK(o.e[i].h_pos == 0 && o.e[i].hist[0].punto == 1 && o.e[i].punto_ult == 1, "la medida recuerda desde donde"); }
    for (int k = 0; k < 40; k++) obs_punto_pon(&o, k + 1, k, k, "p");
    OK(o.n_puntos == OBS_MAX_PUNTOS && obs_punto_pon(&o, -1, -1, -1, "no") == -1, "tope de puntos");

    /* 12. la grabacion: ida y vuelta */
    { struct obs_medida m = med(123456789012ull, OBS_T_BT_LE, 0xEF, -73, 0, "Mi Band 7 de Ana"), r; m.dir = OBS_D_ROTATORIA; m.rssi2 = -75; m.tx = -4; m.extra = 961; m.mhz = 2402; m.fab = 0x4C;
      char l[160]; uint32_t n = obs_traza_pon(&m, l, sizeof l);
      OK(n && l[n - 1] == '\n' && !strcmp(l, "M 123456789012 L 10:22:33:44:55:ef r -73 -75 -4 2402 961 76 Mi Band 7 de Ana\n"), "linea: %s", l);
      OK(obs_traza_lee(l, n, &r) && !memcmp(&m, &r, sizeof m), "se lee igual");
      OK(obs_traza_lee(l, n - 1, &r) && !memcmp(&m, &r, sizeof m), "tambien sin el salto de linea");
      for (uint32_t c = 0; c < n; c++) { char p[160]; OK(obs_traza_pon(&m, p, c) == 0, "no cabe en %u", c); }
      m = med(7, OBS_T_WIFI, 1, -40, 5180, ""); n = obs_traza_pon(&m, l, sizeof l);
      OK(n && obs_traza_lee(l, n, &r) && !memcmp(&m, &r, sizeof m), "sin nombre: %s", l);
      snprintf(m.nombre, sizeof m.nombre, "a\tb\nc"); n = obs_traza_pon(&m, l, sizeof l);
      OK(n && obs_traza_lee(l, n, &r) && !strcmp(r.nombre, "a?b?c"), "los controles del nombre no rompen la linea");
      static const char *malas[] = { "", "M", "M 1", "X 1 W 10:22:33:44:55:ef p -1 -1 0 0 0 0", "M 1 Z 10:22:33:44:55:ef p -1 -1 0 0 0 0", "M 1 W 10:22:33:44:55 p -1 -1 0 0 0 0",
          "M 1 W 10:22:33:44:55:eg p -1 -1 0 0 0 0", "M 1 W 10:22:33:44:55:ef q -1 -1 0 0 0 0", "M 1 W 10:22:33:44:55:ef p -999 -1 0 0 0 0", "M 1 W 10:22:33:44:55:ef p -1 -1 0 70000 0 0",
          "M 99999999999999999999999 W 10:22:33:44:55:ef p -1 -1 0 0 0 0", "M 1 W 10:22:33:44:55:ef p -1 -1 0 0 0", "M  1 W 10:22:33:44:55:ef p -1 -1 0 0 0 0",
          "M 1 W 10:22:33:44:55:ef p -1 -1 0 0 0 0 un nombre demasiado largo para caber en los treinta y dos" };
      for (unsigned k = 0; k < sizeof malas / sizeof *malas; k++) OK(!obs_traza_lee(malas[k], (uint32_t)strlen(malas[k]), &r), "linea mala aceptada: %s", malas[k]); }

    /* 13. lineas al azar y lineas buenas estropeadas: ni se sale del bufer (ASan) ni da medidas imposibles */
    { struct obs_medida m = med(99, OBS_T_WIFI, 0x77, -60, 2462, "Red"), r; char l[160]; uint32_t n = obs_traza_pon(&m, l, sizeof l); int buenas = 0;
      obs_inicia(&o, 0);
      for (int k = 0; k < 200000; k++) {
        uint32_t len = k % 2 ? n : azar() % 100;
        char *p = malloc(len ? len : 1);                                  /* justo: ASan ve cualquier lectura de mas */
        if (k % 2) { memcpy(p, l, len); for (int c = 0; c < 1 + (int)(azar() % 3); c++) p[azar() % len] = (char)azar(); }
        else for (uint32_t c = 0; c < len; c++) p[c] = (char)azar();
        if (obs_traza_lee(p, len, &r)) { buenas++; if (r.tipo < 1 || r.tipo > 3 || r.dir > 3 || r.nombre[OBS_NOMBRE - 1]) { fallos++; printf("FALLA: medida imposible leida\n"); } obs_mide(&o, &r); }
        free(p);
      }
      OK(buenas > 1000, "de las estropeadas, algunas siguen valiendo (%d)", buenas);
      OK(o.n <= OBS_MAX_EMISORES, "y el nucleo las aguanta"); }

    /* 14. la agenda: "Movil de Marcos" */
    { static struct obs_agenda a, b; const uint8_t m1[6] = { 0x10, 0x22, 0x33, 0x44, 0x55, 0x01 }, m2[6] = { 0x10, 0x22, 0x33, 0x44, 0x55, 0x02 }, cero[6] = { 0 };
      OK(!obs_ag_busca(&a, OBS_T_BT_LE, m1), "agenda vacia");
      OK(obs_ag_pon(&a, OBS_T_BT_LE, m1, "  M\303\263vil de Marcos  ") == 0 && !strcmp(obs_ag_busca(&a, OBS_T_BT_LE, m1), "M\303\263vil de Marcos"), "etiqueta sin espacios de sobra");
      OK(!obs_ag_busca(&a, OBS_T_WIFI, m1) && !obs_ag_busca(&a, OBS_T_BT_LE, m2), "el tipo y la direccion cuentan");
      OK(obs_ag_pon(&a, OBS_T_WIFI, m2, "Router\tdel\nsal\303\263n") == 0 && !strcmp(obs_ag_busca(&a, OBS_T_WIFI, m2), "Router del sal\303\263n"), "sin controles");
      OK(obs_ag_pon(&a, OBS_T_BT_LE, m1, "Marcos") == 0 && a.n == 2 && !strcmp(obs_ag_busca(&a, OBS_T_BT_LE, m1), "Marcos"), "cambiarla no duplica");
      OK(obs_ag_pon(&a, 9, m1, "x") == -1 && obs_ag_pon(&a, OBS_T_WIFI, cero, "x") == -1 && obs_ag_pon(&a, OBS_T_BT_CLASICO, m1, " \t ") == -1 && a.n == 2, "las que no valen");
      char largo[200]; memset(largo, 'a', sizeof largo); memcpy(largo + 45, "\303\261\303\261\303\261", 6); largo[199] = 0;
      OK(obs_ag_pon(&a, OBS_T_BT_CLASICO, m1, largo) == 0 && strlen(obs_ag_busca(&a, OBS_T_BT_CLASICO, m1)) == 47 && (uint8_t)obs_ag_busca(&a, OBS_T_BT_CLASICO, m1)[46] == 0xB1, "larga: cortada sin partir una letra");
      memcpy(largo + 44, "\303\261\303\261\303\261", 6);
      OK(obs_ag_pon(&a, OBS_T_BT_CLASICO, m1, largo) == 0 && strlen(obs_ag_busca(&a, OBS_T_BT_CLASICO, m1)) == 46, "y si la letra no cabe entera, se quita: %zu", strlen(obs_ag_busca(&a, OBS_T_BT_CLASICO, m1)));
      char txt[400]; uint32_t n = obs_ag_guarda(&a, txt, sizeof txt);
      OK(n && !strncmp(txt, "C L 10:22:33:44:55:01 Marcos\nC W 10:22:33:44:55:02 Router del sal\303\263n\nC C ", 68), "texto: %s", txt);
      OK(obs_ag_lee(&b, txt, n) == 3 && b.n == 3 && !memcmp(&a, &b, sizeof a), "se lee igual");
      OK(obs_ag_guarda(&a, txt, 20) == 0, "si no cabe, nada");
      static const char mezcla[] = "basura\nC W 10:22:33:44:55:02 Otro nombre\nC X 10:22:33:44:55:02 no\nC W 10:22:33:44:55 no\n\nC L aa:bb:cc:dd:ee:ff Nuevo";
      OK(obs_ag_lee(&b, mezcla, (uint32_t)sizeof mezcla - 1) == 2 && b.n == 4 && !strcmp(obs_ag_busca(&b, OBS_T_WIFI, m2), "Otro nombre"), "lineas malas se saltan");
      OK(obs_ag_pon(&a, OBS_T_BT_LE, m1, "") == 0 && a.n == 2 && !obs_ag_busca(&a, OBS_T_BT_LE, m1) && obs_ag_busca(&a, OBS_T_WIFI, m2) && obs_ag_busca(&a, OBS_T_BT_CLASICO, m1), "quitar una");
      memset(&a, 0, sizeof a);
      for (int k = 0; k < 200; k++) { uint8_t id[6] = { 1, 2, 3, 4, (uint8_t)(k >> 8), (uint8_t)k }; int r = obs_ag_pon(&a, OBS_T_BT_LE, id, "x"); OK((k < OBS_AG_MAX) == (r == 0), "tope de la agenda"); }
      static char grande[OBS_AG_MAX * 80]; n = obs_ag_guarda(&a, grande, sizeof grande); memset(&b, 0, sizeof b);
      OK(n && obs_ag_lee(&b, grande, n) == OBS_AG_MAX && !memcmp(&a, &b, sizeof a), "llena, ida y vuelta");
      for (int k = 0; k < 100000; k++) { uint32_t len = azar() % 120; char *p = malloc(len ? len : 1); for (uint32_t c = 0; c < len; c++) p[c] = (k % 3) ? (char)azar() : "C WL:0a\n "[azar() % 9]; obs_ag_lee(&b, p, len); free(p); }
      OK(b.n <= OBS_AG_MAX, "lineas al azar"); }

    /* 15. el diario: "salio a las 8:40 y volvio a las 9:20" */
    { obs_inicia(&o, 0); struct obs_evento ev; struct obs_apunte d, r; char l[100]; uint32_t n; int64_t reloj = 1801643400;   /* 3/2/2027, 8:30 UTC */
      char diario[600]; uint32_t dn = 0;
      for (int s = 0; s <= 7200; s += 10) {                               /* dos horas: esta, se va 40 minutos y vuelve */
        if (s < 600 || s >= 3000) { struct obs_medida m = med((uint64_t)s * 1000, OBS_T_BT_LE, 0x01, -60, 0, ""); obs_mide(&o, &m); }
        obs_tic(&o, (uint64_t)s * 1000);
        while (obs_evento_saca(&o, &ev)) if (obs_apunte_de(&o, &ev, reloj + (int64_t)(ev.t_ms / 1000), &d)) { n = obs_diario_pon(&d, diario + dn, (uint32_t)sizeof diario - dn); OK(n, "cabe"); dn += n; }
      }
      OK(!strcmp(diario, "E 1801643410 A L 10:22:33:44:55:01 -15360\nE 1801643990 D L 10:22:33:44:55:01 -15360\nE 1801646400 V L 10:22:33:44:55:01 -15360\n"), "diario:\n%s", diario);
      uint32_t p = 0; int k = 0; int64_t sale = 0, vuelve = 0;
      while (p < dn) { uint32_t f = p; while (diario[f] != '\n') f++; OK(obs_diario_lee(diario + p, f - p + 1, &r), "apunte %d", k); if (r.ev == OBS_EV_DESAPARECE) sale = r.utc_seg; if (r.ev == OBS_EV_VUELVE) vuelve = r.utc_seg; p = f + 1; k++; }
      OK(k == 3 && vuelve - sale == 2410 && r.tipo == OBS_T_BT_LE && r.id[5] == 1 && r.valor_q8 == -15360, "se sabe cuando salio y cuando volvio (%lld s fuera)", (long long)(vuelve - sale));
      ev.emisor = 999; OK(!obs_apunte_de(&o, &ev, 0, &d), "aviso sin emisor");
      d = r; d.ev = 0; OK(!obs_diario_pon(&d, l, sizeof l), "aviso desconocido"); d = r; n = obs_diario_pon(&d, l, sizeof l); OK(n == 42 && obs_diario_pon(&d, l, n + 1) == n, "cabe justo");
      for (uint32_t c = 0; c <= n; c++) OK(!obs_diario_pon(&d, l, c), "no cabe en %u", c);
      memset(&d, 0, sizeof d); d.utc_seg = 77; d.ev = OBS_EV_PARA; n = obs_diario_pon(&d, l, sizeof l);
      OK(n && !strcmp(l, "E 77 P - 00:00:00:00:00:00 0\n") && obs_diario_lee(l, n, &r) && r.ev == OBS_EV_PARA && !r.tipo, "la escucha para: %s", l);
      { struct obs_apunte w; memset(&w, 0, sizeof w); w.utc_seg = 78; w.ev = OBS_EV_REINICIO; w.tipo = OBS_T_WIFI; w.id[5] = 7; char q[64]; uint32_t k = obs_diario_pon(&w, q, sizeof q);   /* SOMA_1068_OBS_METADATOS */
        OK(k && !strcmp(q, "E 78 R W 00:00:00:00:00:07 0\n") && obs_diario_lee(q, k, &r) && r.ev == OBS_EV_REINICIO && r.tipo == OBS_T_WIFI && r.id[5] == 7, "un router que se reinicia: %s", q);
        w.ev = OBS_EV_MOVIMIENTO; w.valor_q8 = 230; k = obs_diario_pon(&w, q, sizeof q); OK(k && !strcmp(q, "E 78 M W 00:00:00:00:00:07 230\n") && obs_diario_lee(q, k, &r) && r.ev == OBS_EV_MOVIMIENTO && r.valor_q8 == 230, "movimiento en la linea de un emisor: %s", q);   /* SOMA_1072_OBS_MOVIMIENTO */
        w.ev = OBS_EV_MOVIMIENTO + 1; OK(!obs_diario_pon(&w, q, sizeof q) && !obs_diario_lee("E 78 R - 00:00:00:00:00:00 0", 28, &r), "y nada mas alla"); }
      OK(!obs_diario_lee("E 1 I L 10:22:33:44:55:01 0", 27, &r) && !obs_diario_lee("E 1 A - 10:22:33:44:55:01 0", 27, &r), "con emisor cuando toca"); d.ev = OBS_EV_VUELVE; d.tipo = OBS_T_BT_LE;
      static const char *malas[] = { "", "E", "E 1 A L 10:22:33:44:55:01", "E 1 Q L 10:22:33:44:55:01 0", "E 1 A L 10:22:33:44:55:01 0 sobra", "E 1 A Z 10:22:33:44:55:01 0", "E -1 A L 10:22:33:44:55:01 0", "E 1 A L 10:22:33:44:55:01 999999999" };
      for (unsigned c = 0; c < sizeof malas / sizeof *malas; c++) OK(!obs_diario_lee(malas[c], (uint32_t)strlen(malas[c]), &r), "apunte malo aceptado: %s", malas[c]);
      n = obs_diario_pon(&d, l, sizeof l);
      for (int c = 0; c < 100000; c++) { char *q = malloc(n); memcpy(q, l, n); q[azar() % n] = (char)azar(); if (c % 2) q[azar() % n] = (char)azar(); obs_diario_lee(q, c % 5 ? n : azar() % n, &r); free(q); } }

    /* 16. la grafica: un punto cada 4 s aunque lleguen 10 medidas por segundo */
    { obs_inicia(&o, 0); for (int k = 0; k < 10000; k++) { struct obs_medida m = med((uint64_t)k * 100, OBS_T_WIFI, 0xA0, -50 - (k > 9950), 2437, ""); obs_mide(&o, &m); }
      const struct obs_emisor *g = &o.e[0]; int mal = 0;
      OK(g->h_n == OBS_HIST, "grafica llena");
      for (int k = 1; k < OBS_HIST; k++) { int a = (g->h_pos + OBS_HIST - k) % OBS_HIST, b2 = (a + 1) % OBS_HIST; if (g->hist[b2].t_ds - g->hist[a].t_ds < 35 || g->hist[b2].t_ds - g->hist[a].t_ds > 45) mal++; }
      OK(!mal && g->hist[g->h_pos].t_ds == 9999 && g->hist[g->h_pos].bruto == -51, "puntos seguidos y el ultimo al dia (%d mal)", mal); }

    /* 17. el giro guiado: emisores en direcciones conocidas, con la sombra del cuerpo y ruido */
    for (int real = 0; real < 360; real += 24) {
        obs_inicia(&o, 0); uint64_t tt = 0; obs_giro_empieza(&o);
        for (uint32_t sec = 0; sec < OBS_GIRO_S; sec++) { obs_giro_sector(&o, sec);
            for (int k = 0; k < 12; k++, tt += 500) {
                double a = (45.0 * sec - real) * M_PI / 180.0;
                struct obs_medida m = med(tt, OBS_T_BT_LE, 1, (int)lround(-60 + 4.0 * cos(a) + ruido(3)), 0, ""); obs_mide(&o, &m);
                m = med(tt, OBS_T_BT_LE, 2, (int)lround(-60 + ruido(3)), 0, ""); obs_mide(&o, &m);          /* este llega igual por todas partes */
                if (sec < 3) { m = med(tt, OBS_T_BT_LE, 3, -50, 0, ""); obs_mide(&o, &m); }                  /* y este solo se oye al principio */
            } }
        OK(obs_giro_medidas(&o, 0) == 3 && obs_giro_medidas(&o, 7) == 2 && obs_giro_medidas(&o, 99) == 0, "cuantos se oyen en cada sector");
        uint32_t nb = obs_giro_fin(&o); int d = abs(o.e[0].rumbo - real); if (d > 180) d = 360 - d;
        OK(o.e[0].rumbo >= 0 && d <= 25 && o.e[0].rumbo_conf >= 25, "rumbo de verdad %d, medido %d (confianza %d)", real, o.e[0].rumbo, o.e[0].rumbo_conf);
        OK(o.e[1].rumbo == -1 && o.e[2].rumbo == -1 && nb == 1 && !o.giro.activo && obs_giro_fin(&o) == 0, "sin direccion clara no se inventa (%d, %d)", o.e[1].rumbo, o.e[2].rumbo);
    }

    /* 18. el movimiento: 60 s quieto, 20 s alguien cruza, 60 s quieto */
    { struct obs_mov v; obs_mov_inicia(&v); int empieza = 0, para = 0, antes = 0, activo_en = 0;
      for (int k = 0; k < 1400; k++) { double amp = 1.0, extra = 0; if (k >= 600 && k < 800) extra = 5.0 * sin(k * 0.45) ; int c = obs_mov_mide(&v, (uint64_t)k * 100, (int)lround(-55 + ruido(amp) + extra)); if (c > 0) { empieza++; if (k < 600) antes++; activo_en = k; } if (c < 0) para++; }
      OK(empieza == 1 && para == 1 && !antes && activo_en < 650 && !v.activo, "movimiento: empieza %d (en %d), para %d", empieza, activo_en, para);
      obs_mov_inicia(&v); int falsos = 0; for (int k = 0; k < 36000; k++) if (obs_mov_mide(&v, (uint64_t)k * 100, (int)lround(-60 + ruido(2.5))) > 0) falsos++;
      OK(falsos == 0, "una hora quieto: %d avisos falsos", falsos);
      obs_mov_inicia(&v); for (int k = 0; k < 100; k++) obs_mov_mide(&v, (uint64_t)k * 4000, -50); OK(v.aprendidas == 0, "con huecos no aprende nada"); }

    /* 19. las escenas */
    { static struct obs_escena s, s2; static char txt[OBS_ESC_MAX * 160]; struct obs_cambio c[32]; int par = 0;
      obs_inicia(&o, 0);
      for (int k = 0; k < 3; k++) for (int i = 0; i < 6; i++) { struct obs_medida m = med((uint64_t)k * 1000, i < 3 ? OBS_T_WIFI : OBS_T_BT_LE, (uint8_t)(16 * i), -50 - 5 * i, 2437, i == 1 ? "" : "Emisor con nombre"); if (i == 5) m.dir = OBS_D_ROTATORIA; obs_mide(&o, &m); }
      obs_escena_toma(&o, "Sal\303\263n por la ma\303\261ana", 1801643400, &s);
      OK(s.n == 5 && s.rotatorios == 1 && s.e[0].rssi == -50 && s.e[0].dist_mm == o.e[0].dist_mm, "escena: %u emisores", s.n);
      OK(obs_escena_compara(&o, &s, c, 32, &par) == 0 && par == 100, "igual que ahora mismo: %d %%", par);
      uint32_t n = obs_escena_guarda(&s, txt, sizeof txt);
      OK(n && obs_escena_lee(txt, n, &s2) && !memcmp(&s, &s2, sizeof s), "ida y vuelta");
      OK(!obs_escena_guarda(&s, txt + 0, 30), "si no cabe, nada"); n = obs_escena_guarda(&s, txt, sizeof txt);
      for (int k = 3; k < 80; k++) { for (int i = 0; i < 7; i++) { if (i == 2 || i == 5) continue; struct obs_medida m = med((uint64_t)k * 1000, i < 3 ? OBS_T_WIFI : OBS_T_BT_LE, (uint8_t)(16 * i), i == 1 ? -80 : i == 3 ? -45 : -50 - 5 * i, 2437, ""); obs_mide(&o, &m); } obs_tic(&o, (uint64_t)k * 1000); }
      uint32_t nc = obs_escena_compara(&o, &s, c, 32, &par);
      OK(nc == 4 && c[0].clase == OBS_C_FALTA && s.e[c[0].escena].id[5] == 32 && c[1].clase == OBS_C_NUEVO && o.e[c[1].emisor].id[5] == 96 && c[2].clase == OBS_C_LEJOS && c[2].dif_db < -20 && c[3].clase == OBS_C_CERCA && c[3].dif_db > 15, "falta uno, hay uno nuevo, uno mas lejos y otro mas cerca (%u)", nc);
      OK(par > 20 && par < 75, "parecido: %d %%", par);
      OK(obs_escena_compara(&o, &s, c, 2, &par) == 2, "como mucho los que caben");
      OK(!obs_escena_lee("X W 10:22:33:44:55:01 -50 1000 a\n", 33, &s2) && !obs_escena_lee("", 0, &s2), "sin cabecera no vale");
      for (int k = 0; k < 60000; k++) { uint32_t len = k % 3 ? n : azar() % n; char *q = malloc(len ? len : 1); memcpy(q, txt, len); for (int z = 0; z < 3 && len; z++) q[azar() % len] = (char)azar(); obs_escena_lee(q, len, &s2); if (s2.n > OBS_ESC_MAX) fallos++; free(q); } }

    /* 20. SOMA_1066_OBS_NOMBRES: la identidad por el nombre, la mediana y la potencia que dice el router */
    { uint8_t a[6], b[6], c[6]; obs_id_de_nombre("iPhone de Marcos", a); obs_id_de_nombre("iPhone de Marcos", b); obs_id_de_nombre("iPhone de Marta", c);
      OK(!memcmp(a, b, 6) && memcmp(a, c, 6) && (a[0] & 2), "mismo nombre, misma identidad");
      obs_inicia(&o, 0); struct obs_medida m = med(0, OBS_T_BT_LE, 1, -60, 0, "iPhone de Marcos"), r; m.dir = OBS_D_NOMBRE; memcpy(m.id, a, 6);
      char l[160]; uint32_t n = obs_traza_pon(&m, l, sizeof l); OK(n && strstr(l, " n -60 ") && obs_traza_lee(l, n, &r) && r.dir == OBS_D_NOMBRE, "se graba: %s", l);
      for (int k = 0; k < 40; k++) { m.t_ms = (uint64_t)k * 1000; m.rssi = (int8_t)(k % 9 == 4 ? -85 : -60); obs_mide(&o, &m); }   /* un pico suelto de 25 dB cada 9 medidas */
      OK(o.e[0].rssi_q8 == -60 * 256 && o.e[0].rssi_min == -85 && o.e[0].dir == OBS_D_NOMBRE, "los picos sueltos no mueven el nivel (%d)", o.e[0].rssi_q8);
      for (int k = 40; k < 60; k++) { m.t_ms = (uint64_t)k * 1000; m.rssi = -75; obs_mide(&o, &m); }
      OK(o.e[0].rssi_q8 < -72 * 256, "un cambio de verdad si (%d)", o.e[0].rssi_q8);
      m = med(0, OBS_T_WIFI, 2, -50, 2437, "R"); m.tx = 14; int i = obs_mide(&o, &m); OK(o.e[i].p0_q8 == o.conf.p0_wifi24_q8 - 6 * 256, "router que dice emitir con 14 dBm");
      m = med(0, OBS_T_WIFI, 3, -50, 2437, "R"); m.tx = 90; i = obs_mide(&o, &m); OK(o.e[i].p0_q8 == o.conf.p0_wifi24_q8 + 10 * 256, "una potencia absurda se acota"); }

    /* 21. SOMA_1066_OBS_RECORRIDO: una casa con emisores en sitios conocidos y potencias que no se saben; se mide desde cinco puntos */
    { OK(obs_rumbo(0, 1000) == 0 && obs_rumbo(1000, 0) == 90 && obs_rumbo(0, -5) == 180 && obs_rumbo(-7, 0) == 270 && abs(obs_rumbo(1000, 1000) - 45) <= 1 && abs(obs_rumbo(-1000, 1732) - 330) <= 1, "rumbos");
      OK(obs_perdida_q8(1000, 768) == 0 && abs(obs_perdida_q8(10000, 768) - 30 * 256) < 40 && abs(obs_perdida_q8(500, 512) + 6 * 256 + 5) < 40, "perdida con la distancia: %d %d", obs_perdida_q8(10000, 768), obs_perdida_q8(500, 512));
      static const struct { double x, y, pot; } E[] = { { 4, 3, 0 }, { -3, 5, 7 }, { 6, -2, -8 }, { -5, -4, 4 }, { 1.5, 7, -5 }, { 8, 6, 9 }, { 0.5, -3, 2 }, { 30, 25, 0 } };
      static const double P[5][2] = { { 0, 0 }, { 3, 0 }, { 3, 3 }, { 0, 3 }, { -2, 1.5 } };
      double peor = 0, suma = 0; int situados = 0, dentro = 0;
      for (int ronda = 0; ronda < 6; ronda++) {
        obs_inicia(&o, 0); uint64_t tt = 0; double sombra[8][5]; for (int q = 0; q < 8; q++) for (int p = 0; p < 5; p++) sombra[q][p] = ruido(3);   /* cada camino, con su obstaculo: no se promedia */
        for (int p = 0; p < 5; p++) { if (p) OK(obs_punto_pon(&o, (int32_t)(P[p][0] * 1000), (int32_t)(P[p][1] * 1000), 0, "") == p, "punto");
            if (p == 2) OK(!obs_puntos_valen(&o), "con dos puntos aun no"); 
            for (int k = 0; k < 25; k++, tt += 400) for (int q = 0; q < 8; q++) { double d = hypot(E[q].x - P[p][0], E[q].y - P[p][1]);
                struct obs_medida m = med(tt, OBS_T_BT_LE, (uint8_t)(q + 1), (int)lround(-59 + E[q].pot - 30 * log10(d) + ruido(4) + sombra[q][p]), 0, ""); obs_mide(&o, &m); } }
        OK(obs_puntos_valen(&o), "cinco puntos valen");
        uint32_t nb = obs_situa(&o); OK(nb >= 2, "situados: %u", nb);
        for (int q = 0; q < 7; q++) { const struct obs_emisor *e = &o.e[q]; if (!e->pos_ok) continue;
            double err = hypot(e->pos_x / 1000.0 - E[q].x, e->pos_y / 1000.0 - E[q].y), lejos = hypot(E[q].x - 0.8, E[q].y - 1.5);
            situados++; suma += err; if (err / lejos > peor) peor = err / lejos; if (err * 1000 <= e->pos_err_mm) dentro++;
            OK(e->pos_n == 5 && e->calibrado == 2 && abs(e->p0_q8 - (int)((-59 + E[q].pot) * 256)) < 10 * 256, "y su potencia sale sola: %d frente a %d", e->p0_q8 / 256, (int)(-59 + E[q].pot)); }
        OK(!o.e[7].pos_ok, "el que esta a 40 m no se situa (podria estar en cualquier sitio)");
      }
      OK(situados >= 20 && suma / situados < 1.8 && peor < 0.75, "error medio %.2f m, peor %.0f %% de su distancia (%d situados)", suma / situados, peor * 100, situados);
      OK(dentro >= situados * 8 / 10, "el margen que se dice contiene al de verdad en %d de %d", dentro, situados);
      /* SOMA_1070_OBS_ESFERA: la altura. Un piso: emisores en la planta de arriba, en la de abajo y en esta; el recorrido guiado de siete
       * sitios (cinco andando y, en el ultimo, el equipo en el suelo y en alto). Y lo mismo sin esos dos: arriba y abajo no se distinguen */
      { static const struct { double x, y, z; } E3[6] = { { -1, 1, 3.0 }, { -2.5, -1, -2.8 }, { 3, 2.5, 0 }, { -4, 3, 0.3 }, { 9, 6, 3.0 }, { 0.5, -2, 3.2 } };
        static const double P7[9][3] = { { 0, 0, 0 }, { 0, 0, -1.0 }, { 0, 0, 0.9 }, { 0, 2, 0 }, { 2, 2, 0 }, { 2, 0, 0 }, { -2, 0, 0 }, { -2, 0, -1.0 }, { -2, 0, 0.9 } };
        int rondas = 60, arriba = 0, abajo = 0, mal_signo = 0, falsa = 0, misma = 0, plano_signo = 0, plano_alt = 0, lejos_dicho = 0; double ez = 0; int nz = 0;
        for (int modo = 0; modo < 2; modo++) for (int ronda = 0; ronda < rondas; ronda++) {
          int np = modo ? 5 : 9; if (modo && ronda >= 20) break;
          obs_inicia(&o, 0); uint64_t tt = 0; double sombra[6][9]; for (int q = 0; q < 6; q++) for (int p = 0; p < 9; p++) sombra[q][p] = ruido(modo ? 0.5 : 2);
          static const double PL[6][2] = { { 0, 0 }, { 0, 2 }, { 2, 2 }, { 2, 0 }, { -2, 0 }, { -1, 3 } };                    /* sin alturas: seis sitios, todos a la misma */
          int npu = modo ? 6 : np;
          for (int p = 0; p < npu; p++) { double px = modo ? PL[p][0] : P7[p][0], py = modo ? PL[p][1] : P7[p][1], pz = modo ? 0 : P7[p][2];
              if (p) obs_punto_pon(&o, (int32_t)(px * 1000), (int32_t)(py * 1000), (int32_t)(pz * 1000), "");
              for (int k = 0; k < 25; k++, tt += 400) for (int q = 0; q < 6; q++) { double d = sqrt((E3[q].x - px) * (E3[q].x - px) + (E3[q].y - py) * (E3[q].y - py) + (E3[q].z - pz) * (E3[q].z - pz));
                  struct obs_medida m = med(tt, OBS_T_BT_LE, (uint8_t)(q + 1), (int)lround(-59 - 30 * log10(d) + ruido(3) + sombra[q][p]), 0, ""); obs_mide(&o, &m); } }
          obs_situa(&o);
          if (!modo) {
              const struct obs_emisor *a = &o.e[0], *b = &o.e[1], *f = &o.e[5];
              if (a->pos_ok && a->pos_z_ok == 2 && a->pos_z > 1400) { arriba++; ez += fabs(a->pos_z / 1000.0 - 3.0); nz++; } if (a->pos_ok && a->pos_z_ok == 2 && a->pos_z < -1400) mal_signo++;
              if (f->pos_ok && f->pos_z_ok == 2 && f->pos_z > 1400) { arriba++; ez += fabs(f->pos_z / 1000.0 - 3.2); nz++; } if (f->pos_ok && f->pos_z_ok == 2 && f->pos_z < -1400) mal_signo++;
              if (b->pos_ok && b->pos_z_ok == 2 && b->pos_z < -1400) { abajo++; ez += fabs(b->pos_z / 1000.0 + 2.8); nz++; } if (b->pos_ok && b->pos_z_ok == 2 && b->pos_z > 1400) mal_signo++;
              for (int q = 2; q < 4; q++) { if (o.e[q].pos_ok && o.e[q].pos_z_ok && abs(o.e[q].pos_z) >= 1400) falsa++; if (o.e[q].pos_ok && o.e[q].pos_z_ok == 2 && abs(o.e[q].pos_z) < 1400) misma++; }
              if (o.e[4].pos_ok && o.e[4].pos_z_ok == 2 && abs(o.e[4].pos_z) >= 1400) lejos_dicho++;
              for (int q = 0; q < 6; q++) OK(o.e[q].pos_z_ok <= 2 && (o.e[q].pos_z_ok != 1 || o.e[q].pos_z > 0) && (o.e[q].pos_z_ok || !o.e[q].pos_z) && abs(o.e[q].pos_z) <= 6650, "la altura, coherente con lo que se dice saber de ella");
          } else for (int q = 0; q < 6; q++) { if (o.e[q].pos_ok && o.e[q].pos_z_ok == 2 && o.e[q].pos_z) plano_signo++; if (o.e[q].pos_ok && o.e[q].pos_z_ok == 1 && (q == 0 || q == 1 || q == 5)) plano_alt++; }
        }
        printf("   altura (60 pisos): los 2 de arriba, vistos arriba %d de 120; el de abajo, abajo %d de 60; con el signo cambiado %d; fallo medio de la altura %.2f m\n", arriba, abajo, mal_signo, nz ? ez / nz : 0);
        printf("   los 2 de esta planta: dados por de otra %d de 120, confirmados en esta %d; el de arriba a 11 m, dicho %d de 60\n", falsa, misma, lejos_dicho);
        printf("   sin medir a dos alturas (20 pisos): se dice arriba o abajo %d veces (debe ser 0); se nota que no estan a esta altura %d de 60\n", plano_signo, plano_alt);
        OK(arriba >= 70 && abajo >= 30, "los que estan encima o debajo, cerca, se situan en su planta (%d de 120 y %d de 60)", arriba, abajo);
        OK(mal_signo <= 4, "y casi nunca en la contraria (%d de 180)", mal_signo);
        OK(falsa <= 12, "los de esta planta casi nunca se dan por de otra (%d de 120)", falsa);
        OK(plano_signo == 0, "sin haber medido a dos alturas no se dice si es arriba o abajo"); }
      /* puntos en linea: no se sabe a que lado esta cada cosa, y no se inventa */
      obs_inicia(&o, 0); for (int p = 0; p < 4; p++) { if (p) obs_punto_pon(&o, p * 2000, 0, 0, ""); for (int k = 0; k < 10; k++) { struct obs_medida m = med((uint64_t)(p * 10 + k) * 400, OBS_T_BT_LE, 1, (int)lround(-59 - 30 * log10(hypot(4 - p * 2, 3))), 0, ""); obs_mide(&o, &m); } }
      OK(!obs_puntos_valen(&o) && obs_situa(&o) == 0 && !o.e[0].pos_ok && o.e[0].pos_n == 4, "en linea no vale");
      obs_puntos_borra(&o); OK(o.n_puntos == 1 && !o.punto && !o.rec_n[0][0], "borrar el recorrido"); }

    /* 22. SOMA_1067_OBS_LUGARES: un lugar aprende lo normal de cada emisor, guarda su plano y distingue lo raro de lo de siempre */
    { static struct obs_escena s, s2; static char txt[OBS_ESC_MAX * 160]; struct obs_cambio c[32]; int par = 0; uint32_t z = 9;
      /* la tele varia mucho de por si (9 dB de vaiven); el router, casi nada; el altavoz del vecino solo esta 1 de cada 4 veces */
      #define VISITA(tele, router, altavoz, t0) do { obs_inicia(&o, t0); for (int k = 0; k < 40; k++) { struct obs_medida m = med((uint64_t)(t0) + (uint64_t)k * 1000, OBS_T_WIFI, 1, router, 2437, "Router"); obs_mide(&o, &m); \
            m = med((uint64_t)(t0) + (uint64_t)k * 1000, OBS_T_BT_LE, 2, tele, 0, "Tele"); obs_mide(&o, &m); if (altavoz) { m = med((uint64_t)(t0) + (uint64_t)k * 1000, OBS_T_BT_LE, 3, -70, 0, "Altavoz"); obs_mide(&o, &m); } } } while (0)
      VISITA(-60, -50, 0, 0); obs_punto_pon(&o, 1000, 0, 0, "p"); o.e[0].pos_ok = 1; o.e[0].pos_x = 3000; o.e[0].pos_y = 4000; o.e[0].pos_err_mm = 900;
      obs_escena_toma(&o, "Sal\303\263n", 1801639800, &s);
      OK(s.n == 2 && s.visitas == 1 && s.e[0].situado && s.e[0].x_mm == 2000 && s.e[0].y_mm == 4000 && s.e[0].err_mm == 900 && !s.e[1].situado && s.e[0].med_q4 == -800, "el lugar guarda el sitio respecto a donde se estaba");
      for (int v = 0; v < 24; v++) { z = z * 1664525u + 1013904223u; VISITA(-60 + (int)((z >> 9) % 19) - 9, -50 + (int)((z >> 15) % 3) - 1, v % 4 == 0, (uint64_t)(v + 1) * 100000); obs_escena_aprende(&o, &s); }
      OK(s.visitas == 25 && s.n == 3 && s.e[1].var_q4 > 12 * 16 && s.e[0].var_q4 < 3 * 16 && s.e[2].veces == 6, "aprende el vaiven de cada uno: tele %u, router %u; altavoz %u veces", s.e[1].var_q4 / 16, s.e[0].var_q4 / 16, s.e[2].veces);
      VISITA(-69, -50, 0, 9000000); OK(obs_escena_compara(&o, &s, c, 32, &par) == 0 && par > 85, "la tele 9 dB mas floja es lo normal en ella, y que falte el altavoz, tambien (%d %%)", par);
      VISITA(-60, -59, 0, 9100000); OK(obs_escena_compara(&o, &s, c, 32, &par) == 1 && c[0].clase == OBS_C_LEJOS && o.e[c[0].emisor].id[5] == 1, "el router 9 dB mas flojo no es normal");
      VISITA(-85, -50, 1, 9200000); OK(obs_escena_compara(&o, &s, c, 32, &par) == 1 && c[0].clase == OBS_C_LEJOS && o.e[c[0].emisor].id[5] == 2, "y la tele 25 dB mas floja, tampoco");
      OK(obs_escena_plano(&o, &s) == 1 && o.e[0].pos_ok && o.e[0].pos_x == 2000 && o.e[0].pos_y == 4000 && o.e[0].pos_err_mm == 900 && !o.e[1].pos_ok, "el plano vuelve a su sitio");
      uint32_t n = obs_escena_guarda(&s, txt, sizeof txt); OK(n && strstr(txt, "\nV 25\n") && strstr(txt, "\nP 1 2000 4000 900 "), "texto:\n%s", txt);
      OK(obs_escena_lee(txt, n, &s2) && !memcmp(&s, &s2, sizeof s), "ida y vuelta con lo aprendido");
      static const char vieja[] = "S 1801639800 0 De antes\nX W 10:22:33:44:55:01 -50 1000 Router\nP 9 x\nX L 10:22:33:44:55:02 -60 2000 Tele\n";
      OK(obs_escena_lee(vieja, (uint32_t)sizeof vieja - 1, &s2) && s2.n == 2 && s2.visitas == 1 && s2.e[0].med_q4 == -800 && s2.e[0].veces == 1 && !s2.e[0].situado, "una escena de antes, o con una linea P mala, se lee igual");
      for (int k = 0; k < 60000; k++) { uint32_t len = k % 3 ? n : azar() % n; char *q = malloc(len ? len : 1); memcpy(q, txt, len); for (int y = 0; y < 3 && len; y++) q[azar() % len] = (char)azar(); obs_escena_lee(q, len, &s2); if (s2.n > OBS_ESC_MAX) fallos++; free(q); } }

    {   /* SOMA_1080_OBS_ARREGLOS: el suelo de la segunda antena */
        static struct obs_suelo su; int n = 0;
        for (int k = 0; k < 40; k++) n += obs_suelo_mira(&su, 100, -72 - (k % 9), -79);
        OK(n >= 28 && obs_suelo_mira(&su, 100, -90, -79) && !obs_suelo_mira(&su, 100, -60, -70), "B clavada y debil mientras A cambia: es su suelo (%d)", n);
        n = 0; for (int k = 0; k < 400; k++) n += obs_suelo_mira(&su, 11, -55 - (k % 7), -60);
        OK(!n, "una B fuerte que no cambia no es ruido");
        n = 0; for (int k = 0; k < 400; k++) n += obs_suelo_mira(&su, 36, -80, -81);
        OK(!n, "sin que A cambie no se da nada por suelo");
        OK(!obs_suelo_mira(&su, 6, -70, -128) && !obs_suelo_mira(&su, 100, -128, -79), "sin una de las antenas no se quita la otra"); }

    printf("test_obs_nucleo: %d comprobaciones, %d fallos\n", hechas, fallos);
    return fallos ? 1 : 0;
}
