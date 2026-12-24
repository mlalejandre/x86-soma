/* SOMA_1069_OBS_POSICION: donde esta el equipo (src/apps/obs_pos.c), con casas simuladas: anclas en sitios conocidos, paredes que quitan o
 * ponen senal al azar (5 dB de desviacion) y un error comun. Lo que se comprueba no es solo que acierte, sino que el margen que da sea
 * verdad: que el sitio real caiga dentro del radio del 95 % mas o menos el 95 % de las veces. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/apps/obs_pos.h"
#include "../src/apps/obs_nucleo.h"

static int fallos, hechas;
#define OK(c, ...) do { hechas++; if (!(c)) { fallos++; printf("FALLA (linea %d): ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static uint32_t semilla = 20261223;
static uint32_t azar(void) { semilla = semilla * 1664525u + 1013904223u; return semilla >> 8; }
static double uni(void) { return (azar() % 1000000 + 0.5) / 1000000.0; }
static double normal(void) { return sqrt(-2.0 * log(uni())) * cos(6.283185307179586 * uni()); }

static struct obs_pos P;                        /* grande: fuera de la pila */
struct casa { int n; struct obs_ancla a[OBS_POS_ANCLAS]; double sombra[OBS_POS_ANCLAS], comun, vx[OBS_POS_ANCLAS], vy[OBS_POS_ANCLAS]; int vf[OBS_POS_ANCLAS]; };

/* lo que de verdad llega de cada ancla al sitio (x, y, planta f), con el modelo, lo particular de cada camino y lo comun */
static void oye(struct casa *c, double x, double y, int f, double ruido)
{
    for (int i = 0; i < c->n; i++) {
        double dx = x - c->vx[i], dy = y - c->vy[i], dz = 2800.0 * (f - c->vf[i]), d = sqrt(dx * dx + dy * dy + dz * dz); if (d < 300) d = 300;
        double p = c->a[i].p0_q8 / 256.0 - 30.0 * log10(d / 1000.0) - 15.0 * (abs(f - c->vf[i]) - abs(c->vf[i])) + c->sombra[i] + c->comun + ruido * normal();   /* P0: como se la oye desde la planta del plano */
        c->a[i].oida = p > -95; c->a[i].rssi_q8 = (int32_t)lround(p * 256);
    }
}
static void casa_nueva(struct casa *c, int n, double sigma, double sesgo)
{
    memset(c, 0, sizeof *c); c->n = n; c->comun = sesgo * normal();
    for (int i = 0; i < n; i++) {
        c->a[i].tipo = OBS_T_WIFI; c->a[i].id[5] = (uint8_t)i; c->a[i].x = (int32_t)(uni() * 14000) - 7000; c->a[i].y = (int32_t)(uni() * 11000) - 5500;
        c->a[i].p0_q8 = (int32_t)((-36 - uni() * 8) * 256); c->sombra[i] = sigma * normal(); c->vx[i] = c->a[i].x; c->vy[i] = c->a[i].y;
    }
}
static double g_map, g_map2;
static double falla(double x, double y) { return hypot(P.x - x, P.y - y); }

static void t_exp(void)
{
    double peor = 0;
    for (uint32_t x = 0; x < 4096; x++) { double v = exp(-(double)x / 256) * 16777216.0, e = fabs(obs_pos_exp_q24(x) - v) / (v > 64 ? v : 64); if (e > peor) peor = e; }
    OK(peor < 0.02 && obs_pos_exp_q24(0) == 16777216u && obs_pos_exp_q24(5000) == 0, "la exponencial en coma fija: error relativo %.4f", peor);
    OK(obs_pos_raiz(0) == 0 && obs_pos_raiz(144) == 12 && obs_pos_raiz(145) == 12 && obs_pos_raiz((uint64_t)3000000000u * 3000000000u) == 3000000000u, "la raiz entera");
}

/* muchas casas: cuanto se falla y si el margen dicho es verdad */
static double g_err_ancla;                      /* si no es 0: el sitio que se cree de cada ancla falla esto (mm, por eje), y se dice */
static void t_cobertura(double sigma, int plantas, const char *que, double *rms_o)
{
    struct obs_pos_conf cf; obs_pos_conf_defecto(&cf); cf.plantas = (uint8_t)plantas;
    int casas = 110, d50 = 0, d68 = 0, d95 = 0, validas = 0; double se = 0, se2 = 0, sc2 = 0, sesc = 0;
    for (int k = 0; k < casas; k++) {
        static struct casa c; casa_nueva(&c, 4 + (int)(azar() % 4), sigma, 4.0);
        if (g_err_ancla > 0) for (int i = 0; i < c.n; i++) { c.a[i].x += (int32_t)(g_err_ancla * normal()); c.a[i].y += (int32_t)(g_err_ancla * normal()); c.a[i].err_mm = (uint32_t)(g_err_ancla * 1.414); }
        double x = uni() * 12000 - 6000, y = uni() * 9000 - 4500; int r = 0;
        obs_pos_inicia(&P, &cf);
        for (int s = 0; s < 8; s++) { oye(&c, x, y, 0, 0.6); r = obs_pos_paso(&P, c.a, (uint32_t)c.n); }
        if (!r) continue;
        double e = falla(x, y); validas++; se += e; se2 += e * e; sc2 += (double)P.cota_mm * P.cota_mm; sesc += P.escala_q8 / 256.0;
        d50 += e <= P.r50; d68 += e <= P.r68; d95 += e <= P.r95;
        OK(P.r50 <= P.r68 && P.r68 <= P.r95 && P.r50 > 0 && P.vxx > 0 && P.vyy > 0 && P.vxy * P.vxy <= P.vxx * P.vyy + 1 && P.gl == P.n_oidas - 2, "los radios, en orden, y la covarianza, valida");
        { double em = hypot(P.mx - x, P.my - y); g_map2 += em * em; g_map += em; }
    }
    printf("   (celda mas probable: fallo medio %.2f m, cuadratico %.2f m)\n", g_map / validas / 1000, sqrt(g_map2 / validas) / 1000); g_map = g_map2 = 0;
    double c50 = 100.0 * d50 / validas, c68 = 100.0 * d68 / validas, c95 = 100.0 * d95 / validas, rms = sqrt(se2 / validas), cota = sqrt(sc2 / validas);
    printf("   %s: %d casas; fallo medio %.2f m, cuadratico %.2f m; cota de Cramer-Rao %.2f m; dentro del radio del 50/68/95 %%: %.0f/%.0f/%.0f %%; s^2 x %.2f\n", que, validas, se / validas / 1000, rms / 1000, cota / 1000, c50, c68, c95, sesc / validas);
    OK(validas > casas * 8 / 10, "%s: casi todas las casas se pueden situar (%d)", que, validas);
    OK(c95 >= 90, "%s: el radio del 95 %% encierra el sitio real el %.1f %% de las veces", que, c95);
    OK(c68 >= 63 && c68 <= 93, "%s: el del 68 %%, el %.1f %%", que, c68);
    OK(c50 >= 45 && c50 <= 82, "%s: el del 50 %%, el %.1f %%", que, c50);
    OK(rms > 0.5 * cota && rms < 4.0 * cota, "%s: el fallo (%.2f m) es del orden de la cota teorica (%.2f m)", que, rms / 1000, cota / 1000);
    if (rms_o) *rms_o = rms;
}

static void t_tiempo(void)
{
    struct obs_pos_conf cf; obs_pos_conf_defecto(&cf); cf.plantas = 0;
    static struct casa c; int menguan = 0, siguen = 0, n = 24;
    for (int k = 0; k < n; k++) {
        casa_nueva(&c, 5, 5.0, 4.0); obs_pos_inicia(&P, &cf); uint32_t r5 = 0;
        for (int s = 0; s < 70; s++) { oye(&c, 1500, -1000, 0, 0.6); obs_pos_paso(&P, c.a, 5); if (s == 5) r5 = P.r68; }
        if (P.r68 * 10 < r5 * 7) menguan++;
        /* el equipo se va 8 m mas alla: en 15 segundos la posicion le sigue */
        for (int i = 0; i < 5; i++) c.sombra[i] = 5.0 * normal();
        for (int s = 0; s < 15; s++) { oye(&c, -5500, 3500, 0, 0.6); obs_pos_paso(&P, c.a, 5); }
        if (falla(-5500, 3500) <= P.r95 + 1500) siguen++;
    }
    OK(menguan <= n / 8, "quedarse quieto no encoge el margen: una medida repetida no es informacion nueva (en %d de %d se encogio)", menguan, n);
    OK(siguen >= n * 8 / 10, "si el equipo se mueve, la posicion le sigue (%d de %d)", siguen, n);
}

static void t_modelo_malo(void)
{
    /* las paredes quitan el doble de lo supuesto: el chi2 lo nota y el margen crece; no se queda corto */
    double rms; t_cobertura(9.0, 0, "paredes peores de lo supuesto (9 dB)", &rms);
    struct obs_pos_conf cf; obs_pos_conf_defecto(&cf); cf.plantas = 0; static struct casa c; double esc = 0;
    for (int k = 0; k < 16; k++) { casa_nueva(&c, 7, 10.0, 4.0); obs_pos_inicia(&P, &cf); for (int s = 0; s < 60; s++) { oye(&c, 0, 0, 0, 0.6); obs_pos_paso(&P, c.a, 7); } esc += P.escala_q8 / 256.0; }
    esc = esc * 30 / 16;
    OK(esc / 30 > 1.8, "con 10 dB reales donde se suponian 5, s^2 se multiplica (por %.2f de media; lo exacto seria 4)", esc / 30);
}

static void t_plantas(void)
{
    struct obs_pos_conf cf; obs_pos_conf_defecto(&cf); static struct casa c; int aqui = 0, otra = 0, arriba = 0, abajo = 0, n = 40;
    for (int k = 0; k < n; k++) {
        casa_nueva(&c, 6, 4.0, 3.0); double x = uni() * 8000 - 4000, y = uni() * 6000 - 3000;
        obs_pos_inicia(&P, &cf); for (int s = 0; s < 8; s++) { oye(&c, x, y, 0, 0.6); obs_pos_paso(&P, c.a, 6); }
        aqui += P.planta == 0;
        obs_pos_inicia(&P, &cf); for (int s = 0; s < 8; s++) { oye(&c, x, y, 1, 0.6); obs_pos_paso(&P, c.a, 6); }
        otra += P.planta != 0;
        /* si se sabe que dos anclas estan en la planta de arriba, se distingue en cual se esta */
        c.a[0].planta = 1; c.vf[0] = 1; c.a[1].planta = 1; c.vf[1] = 1;
        obs_pos_inicia(&P, &cf); for (int s = 0; s < 8; s++) { oye(&c, x, y, 1, 0.6); obs_pos_paso(&P, c.a, 6); }
        arriba += P.planta == 1;
        obs_pos_inicia(&P, &cf); for (int s = 0; s < 8; s++) { oye(&c, x, y, 0, 0.6); obs_pos_paso(&P, c.a, 6); }
        abajo += P.planta == 0;
    }
    printf("   plantas: con todas las anclas en una, acierta en ella %d de %d y nota que esta en otra %d (oirlo todo mas flojo tambien puede ser estar lejos); con anclas en dos plantas, acierta arriba %d y abajo %d\n", aqui, n, otra, arriba, abajo);
    OK(aqui >= n * 85 / 100, "en la planta del plano, dice que esta en ella (%d de %d)", aqui, n);
    OK(arriba >= n * 80 / 100 && abajo >= n * 80 / 100, "con anclas en dos plantas, sabe en cual esta (%d y %d de %d)", arriba, abajo, n);
    OK(P.p_planta[0] + P.p_planta[1] + P.p_planta[2] >= 997 && P.p_planta[0] + P.p_planta[1] + P.p_planta[2] <= 1000, "las probabilidades de las plantas suman 1");
}

static void t_movida(void)
{
    struct obs_pos_conf cf; obs_pos_conf_defecto(&cf); cf.plantas = 0; static struct casa c; int vistas = 0, falsas = 0, vuelven = 0, n = 12;
    for (int k = 0; k < n; k++) {
        casa_nueva(&c, 6, 5.0, 4.0); obs_pos_inicia(&P, &cf);
        for (int s = 0; s < 150; s++) { oye(&c, 500, 500, 0, 0.6); obs_pos_paso(&P, c.a, 6); }
        for (int i = 0; i < 6; i++) falsas += c.a[i].movida;
        for (int i = 0; i < 6; i++) { c.a[i].movida = 0; c.a[i].mal_s = 0; }
        /* alguien trae junto al equipo el ancla que estaba mas lejos (un repetidor que cambia de enchufe): se oye unos 30 dB mas fuerte */
        int m = 0; for (int i = 1; i < 6; i++) if (hypot(c.vx[i] - 500, c.vy[i] - 500) > hypot(c.vx[m] - 500, c.vy[m] - 500)) m = i;
        double vx = c.vx[m], vy = c.vy[m];
        c.vx[m] = 500 + 600; c.vy[m] = 500;
        for (int s = 0; s < 200; s++) { oye(&c, 500, 500, 0, 0.6); obs_pos_paso(&P, c.a, 6); }
        int solo = c.a[m].movida; for (int i = 0; i < 6; i++) if (i != m && c.a[i].movida) solo = 0;
        vistas += solo;
        c.vx[m] = vx; c.vy[m] = vy;                                         /* y la devuelven a su sitio */
        for (int s = 0; s < 150; s++) { oye(&c, 500, 500, 0, 0.6); obs_pos_paso(&P, c.a, 6); }
        vuelven += !c.a[m].movida;
    }
    printf("   anclas: apartadas sin motivo %d de %d; la que se movio, vista %d de %d; al volver, readmitida %d\n", falsas, n * 6, vistas, n, vuelven);
    OK(falsas <= n * 6 / 12, "un ancla en su sitio casi nunca se aparta (%d de %d)", falsas, n * 6);
    OK(vistas >= n * 8 / 10, "la que se han llevado se aparta, y solo ella (%d de %d)", vistas, n);
    OK(vuelven >= n * 6 / 10, "y si vuelve a encajar, se cuenta otra vez con ella (%d de %d)", vuelven, n);
}

static void t_limites(void)
{
    struct obs_pos_conf cf; obs_pos_conf_defecto(&cf); static struct casa c; casa_nueva(&c, 5, 0, 0);
    obs_pos_inicia(&P, &cf); oye(&c, 0, 0, 0, 0);
    OK(obs_pos_paso(&P, c.a, 2) == 0 && !P.listo, "con dos anclas no hay posicion");
    for (int i = 0; i < 5; i++) { c.a[i].x = i * 3000; c.a[i].y = 100; c.vx[i] = c.a[i].x; c.vy[i] = 100; } oye(&c, 0, 0, 0, 0);
    OK(obs_pos_paso(&P, c.a, 5) == 0, "ni con cinco en linea: a un lado y al otro se oiria igual");
    /* sin ningun error: anclas alrededor y el equipo en medio */
    { static const int32_t AX[5] = { -5000, 5000, 5000, -5000, 0 }, AY[5] = { -4000, -4000, 4000, 4000, 6000 }; for (int i = 0; i < 5; i++) { c.a[i].x = AX[i]; c.a[i].y = AY[i]; c.vx[i] = AX[i]; c.vy[i] = AY[i]; } }
    oye(&c, 1200, -700, 0, 0); for (int s = 0; s < 3; s++) obs_pos_paso(&P, c.a, 5);
    OK(P.listo && hypot(P.mx - 1200, P.my + 700) < P.celda && P.chi2_q8 < 64 && falla(1200, -700) <= P.r68, "sin ningun error, la celda mas probable es la del sitio (a %.0f mm), chi2 = %.2f, y la media queda dentro de su margen (a %.0f mm de %u)", hypot(P.mx - 1200, P.my + 700), P.chi2_q8 / 256.0, falla(1200, -700), P.r68);
    for (int i = 0; i < 5; i++) OK(abs((int)c.a[i].d_mm - (int)hypot(P.x - c.a[i].x, P.y - c.a[i].y)) < 3 && abs(c.a[i].rssi_q8 - c.a[i].esp_q8 - P.sesgo_est_q8 - c.a[i].res_q8) < 2, "cada ancla: su distancia y su residuo cuadran con lo dicho");
    c.a[0].oida = c.a[1].oida = 0; OK(obs_pos_paso(&P, c.a, 5) == 1 && P.n_oidas == 3, "con tres que se oigan, basta");
    c.a[2].oida = 0; OK(obs_pos_paso(&P, c.a, 5) == 0, "con dos, no");
    /* anclas muy lejos unas de otras: la rejilla se queda en su tamano y nada se sale */
    casa_nueva(&c, 6, 5, 4); for (int i = 0; i < 6; i++) { c.a[i].x *= 40; c.a[i].y *= 40; c.vx[i] = c.a[i].x; c.vy[i] = c.a[i].y; } obs_pos_inicia(&P, &cf); oye(&c, 0, 0, 0, 1);
    for (int i = 0; i < 6; i++) c.a[i].oida = 1;
    obs_pos_paso(&P, c.a, 6); OK(P.celda * OBS_POS_G <= 76000, "la rejilla no pasa de su tamano (%d mm)", P.celda * OBS_POS_G);
    /* al azar: nada se rompe (lo vigila ASan) */
    for (int v = 0; v < 300; v++) {
        struct obs_ancla a[OBS_POS_ANCLAS + 2]; uint32_t na = azar() % (OBS_POS_ANCLAS + 3);
        for (uint32_t i = 0; i < OBS_POS_ANCLAS + 2; i++) { memset(&a[i], 0, sizeof a[i]); a[i].x = (int32_t)(azar() % 2000000) - 1000000; a[i].y = (int32_t)(azar() % 2000000) - 1000000; a[i].planta = (int8_t)(azar() % 3 - 1);
            a[i].oida = azar() & 1; a[i].movida = (azar() & 7) == 0; a[i].p0_q8 = (int32_t)(azar() % 60000) - 40000; a[i].rssi_q8 = (int32_t)(azar() % 60000) - 40000; a[i].z_q8 = (int32_t)(azar() % 4000) - 2000; a[i].mal_s = (uint16_t)azar(); }
        if (v % 9 == 0) { cf.sigma_q8 = (int32_t)(azar() % 3000); cf.sesgo_q8 = (int32_t)(azar() % 3000); cf.alfa_q8 = (int32_t)(azar() % 257); cf.n_q8 = 256 + (int32_t)(azar() % 1024); obs_pos_inicia(&P, &cf); }
        obs_pos_paso(&P, a, na);
        OK(!P.listo || (P.r50 <= P.r68 && P.r68 <= P.r95 && P.planta >= -1 && P.planta <= 1), "al azar: lo que sale es coherente"); if (fallos) return;
    }
}

static struct obs_huella huella(const int *db, int n, double ruido)
{
    struct obs_huella h; memset(&h, 0, sizeof h);
    for (int i = 0; i < n; i++) { if (db[i] < -92) continue; h.e[h.n].tipo = OBS_T_WIFI; h.e[h.n].id[5] = (uint8_t)i; h.e[h.n].med_q4 = (int16_t)lround((db[i] + ruido * normal()) * 16); h.n++; }
    return h;
}
static void t_sitios(void)
{
    static struct obs_lugar_pos L, M; memset(&L, 0, sizeof L);
    static const int SOFA[6] = { -45, -60, -72, -80, -100, -66 }, COCINA[6] = { -63, -48, -70, -100, -85, -75 }, CAMA[6] = { -70, -74, -52, -64, -79, -100 }, CALLE[6] = { -88, -90, -86, -100, -100, -89 };
    struct obs_huella h = huella(SOFA, 6, 0);
    OK(obs_sitio_pon(&L.s, "", &h, 0, 0, 0) < 0 && obs_sitio_pon(&L.s, "Sof\303\241", &h, 1, 1000, 2000) == 0, "un sitio con nombre");
    h = huella(COCINA, 6, 0); OK(obs_sitio_pon(&L.s, "Cocina", &h, 0, 0, 0) == 1, "otro");
    h = huella(CAMA, 6, 0); OK(obs_sitio_pon(&L.s, "Cama", &h, 1, -3000, 500) == 2 && L.s.n == 3, "y otro");
    int bien = 0, calle = 0, mil = 0, minmil = 1000; int32_t rms = 0;
    for (int v = 0; v < 300; v++) {
        const int *Q = v % 3 == 0 ? SOFA : v % 3 == 1 ? COCINA : CAMA; int desp[6]; int com = (int)lround(3 * normal()); for (int i = 0; i < 6; i++) desp[i] = Q[i] + (Q[i] > -95 ? com : 0);
        h = huella(desp, 6, 3.0); int r = obs_sitio_reconoce(&L.s, &h, 5 * 256, &mil, &rms);
        if (r == v % 3) { bien++; if (mil < minmil) minmil = mil; }
        h = huella(CALLE, 6, 3.0); calle += obs_sitio_reconoce(&L.s, &h, 5 * 256, &mil, &rms) < 0;
    }
    printf("   sitios: reconocidos %d de 300 (con 3 dB de ruido y 3 dB de error comun); fuera de todos, dicho %d de 300\n", bien, calle);
    OK(bien >= 285, "cada sitio se reconoce por como se oye todo desde el (%d de 300)", bien);
    OK(calle >= 285, "y donde no es ninguno, no se inventa uno (%d de 300)", calle);
    h = huella(SOFA, 6, 0); OK(obs_sitio_reconoce(&L.s, &h, 5 * 256, &mil, &rms) == 0 && mil > 950 && rms < 64, "sin ruido, seguro (%d por mil, %d)", mil, rms);
    /* repasar un sitio: media con lo de antes */
    { static const int S2[6] = { -49, -60, -72, -80, -100, -66 }; h = huella(S2, 6, 0); OK(obs_sitio_pon(&L.s, "Sof\303\241", &h, 1, 2000, 2000) == 0 && L.s.n == 3 && L.s.s[0].veces == 2 && L.s.s[0].h.e[0].med_q4 == -47 * 16 && L.s.s[0].x == 1500, "repasado: %d, x %d", L.s.s[0].h.e[0].med_q4, L.s.s[0].x); }
    /* las anclas de un lugar, y todo a texto y de vuelta */
    { uint8_t id[6] = { 0x10, 0x27, 0xAB, 0, 0, 7 }; struct obs_ancla_g *a = obs_ancla_g_de(&L, OBS_T_WIFI, id, 0); OK(!a, "un ancla que no esta");
      a = obs_ancla_g_de(&L, OBS_T_WIFI, id, 1); OK(a && a->usar == 1 && L.na == 1 && obs_ancla_g_de(&L, OBS_T_WIFI, id, 1) == a, "se crea una vez"); a->planta = 1; a->p0_q8 = -9911; id[5] = 8; a = obs_ancla_g_de(&L, OBS_T_WIFI, id, 1); a->usar = 0; a->planta = -1;
      struct obs_alto_g *z = obs_alto_g_de(&L, OBS_T_BT_LE, id, 1); OK(z && L.nz == 1 && obs_alto_g_de(&L, OBS_T_BT_LE, id, 0) == z && !obs_alto_g_de(&L, OBS_T_WIFI, id, 0), "la altura de un emisor"); z->z = -2800; z->ok = 2; }
    static char t[8000]; uint32_t n = obs_lugar_pos_guarda(&L, t, sizeof t);
    OK(n > 100 && strstr(t, "A W 10:27:ab:00:00:07 1 1 -9911\n") && strstr(t, "A W 10:27:ab:00:00:08 -1 0 0\n") && strstr(t, "Z L 10:27:ab:00:00:08 -2800 2\n") && strstr(t, "H 1500 2000 1 2 Sof\303\241\n") && strstr(t, "h W 00:00:00:00:00:00 -752\n"), "el texto:\n%s", t);
    obs_lugar_pos_lee(&M, t, n); OK(!memcmp(&L, &M, sizeof L), "guardado y leido, igual");
    for (uint32_t c = 0; c < n; c++) OK(obs_lugar_pos_guarda(&L, t + 4000, c) == 0, "si no cabe, nada");
    obs_lugar_pos_guarda(&L, t, sizeof t);
    for (uint32_t c = 0; c <= n; c++) { char *q = malloc(c ? c : 1); memcpy(q, t, c); obs_lugar_pos_lee(&M, q, c); free(q); OK(M.na <= OBS_ANCLAS_G && M.s.n <= OBS_SITIOS, "recortado: no se sale"); }
    for (int v = 0; v < 30000; v++) { char *q = malloc(n); memcpy(q, t, n); for (int k = 0; k < 1 + v % 4; k++) q[azar() % n] = (char)azar(); obs_lugar_pos_lee(&M, q, n); free(q);
        int ok = M.na <= OBS_ANCLAS_G && M.nz <= OBS_ALTOS_G && M.s.n <= OBS_SITIOS; for (uint32_t k = 0; k < M.s.n && ok; k++) ok = M.s.s[k].h.n <= OBS_SITIO_E && M.s.s[k].nombre[OBS_SITIO_N - 1] == 0; OK(ok, "estropeado: no se sale"); if (fallos) return; }
    for (int k = 0; k < 20; k++) { char nom[16]; snprintf(nom, sizeof nom, "S%d", k); h = huella(SOFA, 6, 0); obs_sitio_pon(&L.s, nom, &h, 0, 0, 0); }
    OK(L.s.n == OBS_SITIOS, "no caben mas de %d", OBS_SITIOS); obs_sitio_quita(&L.s, 0); OK(L.s.n == OBS_SITIOS - 1 && !strcmp(L.s.s[0].nombre, "Cocina"), "quitar uno"); obs_sitio_quita(&L.s, 99);
}

static void t_geo(void)
{
    struct obs_geo_ap a[3] = { { { 0x3C, 0x37, 0x86, 0x5D, 0x75, 0xD4 }, -35 }, { { 0x30, 0x86, 0x2D, 0xC4, 0x29, 0xD0 }, -71 }, { { 1, 2, 3, 4, 5, 6 }, -90 } }; char t[400]; int32_t la, lo; uint32_t m;
    uint32_t n = obs_geo_pide(a, 2, t, sizeof t);
    OK(n && !strcmp(t, "{\"considerIp\":false,\"wifiAccessPoints\":[{\"macAddress\":\"3c:37:86:5d:75:d4\",\"signalStrength\":-35},{\"macAddress\":\"30:86:2d:c4:29:d0\",\"signalStrength\":-71}]}"), "la peticion: %s", t);
    OK(!obs_geo_pide(a, 1, t, sizeof t) && !obs_geo_pide(a, 3, t, 60), "con una sola red no se pregunta, y si no cabe, nada");
    const char *r = "{\"location\": {\"lat\": 40.416775, \"lng\": -3.70379}, \"accuracy\": 35.4}";
    OK(obs_geo_lee(r, (uint32_t)strlen(r), &la, &lo, &m) && la == 40416775 && lo == -3703790 && m == 35, "la respuesta: %d %d %u", la, lo, m);
    r = "{\"location\":{\"lat\":-33,\"lng\":151.2093001999},\"accuracy\":1458.5570522410717}";
    OK(obs_geo_lee(r, (uint32_t)strlen(r), &la, &lo, &m) && la == -33000000 && lo == 151209300 && m == 1458, "otra: %d %d %u", la, lo, m);
    static const char *malas[] = { "", "{}", "{\"error\":{\"code\":404,\"message\":\"Not found\"}}", "{\"location\":{\"lat\":91.0,\"lng\":2}}", "{\"location\":{\"lat\":\"x\",\"lng\":2}}", "{\"location\":{\"lat\":0,\"lng\":0}}", "{\"lat\":4" };
    for (unsigned k = 0; k < sizeof malas / sizeof *malas; k++) OK(!obs_geo_lee(malas[k], (uint32_t)strlen(malas[k]), &la, &lo, &m), "respuesta mala aceptada: %s", malas[k]);
    for (int v = 0; v < 40000; v++) { uint32_t k = (uint32_t)strlen(r); char *q = malloc(k); memcpy(q, r, k); q[azar() % k] = (char)azar(); q[azar() % k] = (char)azar(); uint32_t c = v % 3 ? k : azar() % k; char *z = malloc(c ? c : 1); memcpy(z, q, c); if (obs_geo_lee(z, c, &la, &lo, &m)) OK(la >= -90000000 && la <= 90000000 && lo >= -180000000 && lo <= 180000000, "al azar: dentro del mundo"); free(q); free(z); }
}

int main(void)
{
    t_exp(); t_limites();
    t_cobertura(5.0, 0, "una planta", 0); t_cobertura(5.0, 1, "con plantas", 0);
    g_err_ancla = 1200; t_cobertura(5.0, 0, "anclas situadas con 1,2 m de error", 0); g_err_ancla = 0;
    t_tiempo(); t_modelo_malo(); t_plantas(); t_movida(); t_sitios(); t_geo();
    printf("test_obs_pos: %d comprobaciones, %d fallos\n", hechas, fallos);
    return fallos != 0;
}
