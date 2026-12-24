/* SOMA_1076_OBS_GRABADORA: la grabacion de lo que oye el equipo (src/apps/obs_graba.h): cada linea, ida y vuelta; que llenarse no rompe nada
 * ni deja lineas a medias; archivos estropeados; y lo que importa: una grabacion inventada (emisores fijos, alguien que se mueve) se
 * vuelve a pasar por el calculo del movimiento y da lo mismo que cuando se grabo. */
#define _GNU_SOURCE
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/apps/obs_graba.h"
#include "../src/apps/obs_act.h"

static int fallos, hechas;
#define OK(c, ...) do { hechas++; if (!(c)) { fallos++; printf("FALLA (linea %d): ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static uint32_t semilla = 99;
static uint32_t azar(void) { semilla = semilla * 1664525u + 1013904223u; return semilla >> 8; }
static double gau(void) { double a = (azar() % 1000000 + 1) / 1000001.0, b = (azar() % 1000000) / 1000000.0; return sqrt(-2 * log(a)) * cos(2 * M_PI * b); }

int main(void)
{
    static char buf[400000]; struct obs_graba g; obs_graba_inicia(&g, buf, sizeof buf);
    /* cada linea, ida y vuelta */
    struct obs_graba_m m = { 123456789012ull, 37, 'L', 2, -67, -128, 0, 127, 1 }, r; OK(obs_graba_medida(&g, &m), "medida");
    OK(!strcmp(buf, "M 123456789012 37 L 2 -67 -128 0 127 1\n") || (buf[g.n] = 0, 0), "texto: %.60s", buf); OK(obs_graba_lee_medida(buf, g.n - 1, &r) && !memcmp(&r, &m, sizeof m), "ida y vuelta");
    { int64_t v[5] = { 5000, 3, -2000, 1500, -900 }, w[8]; uint32_t n0 = g.n; OK(obs_graba_linea(&g, 'P', v, 5), "punto"); OK(buf[n0] == 'P' && obs_graba_lee(buf + n0, g.n - n0 - 1, w, 8) == 5 && !memcmp(v, w, sizeof v), "numeros de una linea"); }
    { uint32_t n0 = g.n; OK(obs_graba_nota(&g, "paso 3: junto al router\nsegunda linea"), "nota"); OK(!strncmp(buf + n0, "# paso 3: junto al router segunda linea\n", 40), "la nota, en una sola linea"); }
    { int16_t p[160], q[160]; for (int i = 0; i < 160; i++) p[i] = (int16_t)((int)(azar() % 3000) - 1500); p[3] = 4000; p[4] = -4000; uint32_t n0 = g.n; uint64_t t; int vu, ca;
      OK(obs_graba_perfil(&g, 777, 1, 83, p, 160), "perfil"); OK(obs_graba_lee_perfil(buf + n0, g.n - n0 - 1, &t, &vu, &ca, q, 160) == 160 && t == 777 && vu == 1 && ca == 83, "perfil, ida y vuelta");
      for (int i = 0; i < 160; i++) { int e = p[i] > 1016 ? 1016 : p[i] < -1016 ? -1016 : p[i]; OK(abs(q[i] - e) < 8, "valor %d: %d y %d", i, q[i], p[i]); } }
    OK(g.lineas == 4 && !g.llena, "cuatro lineas");
    /* llenarse: ni una linea a medias, y lo anterior sigue valiendo */
    { static char poco[100]; struct obs_graba h; obs_graba_inicia(&h, poco, sizeof poco); int c = 0; while (obs_graba_medida(&h, &m)) c++; OK(c == 2 && h.llena && h.lineas == 2 && h.n == 78 && poco[h.n - 1] == '\n', "llena tras %d lineas (%u)", c, h.n); OK(!obs_graba_nota(&h, "x") && !obs_graba_linea(&h, 'Y', 0, 0), "llena: no apunta mas"); }
    /* lineas estropeadas */
    { const char *M[] = { "M", "M 1 2", "M 1 2 X 0 -60 -128 1 127 0", "M 1 2 W 0 -60", "M -5 2 W 0 -60 -128 1 127 0", "M 1 2 W 0 60 -128 1 127 0", "X 1 2 W 0 -60 -128 1 127 0", "M 1 999999999999999999999999 W 0 -60 -128 1 127 0" };
      for (unsigned k = 0; k < sizeof M / sizeof M[0]; k++) OK(!obs_graba_lee_medida(M[k], (uint32_t)strlen(M[k]), &r), "no vale: %s", M[k]);
      for (int v = 0; v < 3000; v++) { char l[64]; int n = (int)(azar() % 60); for (int i = 0; i < n; i++) l[i] = "M 0123456789-WLC#\n"[azar() % 18]; (void)obs_graba_lee_medida(l, (uint32_t)n, &r); int64_t w[4]; (void)obs_graba_lee(l, (uint32_t)n, w, 4); int16_t q[160]; uint64_t t; int a, b; (void)obs_graba_lee_perfil(l, (uint32_t)n, &t, &a, &b, q, 160); } OK(1, "al azar no se rompe"); }
    /* una grabacion inventada: 6 emisores fijos, un minuto de reposo y 20 s con alguien en la linea del emisor 2; se graba y, a la vez,
     * se calcula el movimiento. Despues se lee la grabacion, se vuelve a calcular y tiene que dar lo mismo */
    static struct obs_act a1, a2; static struct obs_act_mapa m1, m2; obs_act_inicia(&a1); obs_act_inicia(&a2); obs_graba_inicia(&g, buf, sizeof buf);
    static const int32_t EX[6] = { 4000, -3000, 500, 5000, -2000, 3000 }, EY[6] = { 3000, 2500, 5000, -1000, -4000, 4500 };
    for (int t = 0; t < 80000; t += 100) for (int i = 0; i < 6; i++) if ((t / 100 + i * 3) % 7 == 0) {
        double s = 1.0 + (t > 60000 && i == 2 ? 3.5 : 0); struct obs_graba_m q = { (uint64_t)t, (uint32_t)i, 'W', 0, (int)lrint(-55 - 3 * i + s * gau()), -128, 1 + i, 127, 1 };
        OK(obs_graba_medida(&g, &q), "graba"); obs_act_mide(&a1, (uint16_t)i, (uint64_t)t, q.r1);
    }
    for (int i = 0; i < 6; i++) { obs_act_situa(&a1, (uint16_t)i, 1, EX[i], EY[i]); int64_t v[9] = { i, 1, 0, 1, EX[i], EY[i], 0, 0, 1 }; obs_graba_linea(&g, 'E', v, 9); }
    obs_act_mapa(&a1, 80000, 0, 0, -6000, -6000, 300, &m1);
    { uint32_t i = 0, med = 0, emi = 0; uint64_t tmax = 0;
      while (i < g.n) { uint32_t f = i; while (f < g.n && buf[f] != '\n') f++; struct obs_graba_m q; int64_t v[9];
        if (obs_graba_lee_medida(buf + i, f - i, &q)) { med++; if (q.fijo) obs_act_mide(&a2, (uint16_t)q.i, q.t, q.r2 > q.r1 ? q.r2 : q.r1); if (q.t > tmax) tmax = q.t; }
        else if (buf[i] == 'E' && obs_graba_lee(buf + i, f - i, v, 9) == 9) { emi++; obs_act_situa(&a2, (uint16_t)v[0], (int)v[3], (int32_t)v[4], (int32_t)v[5]); }
        i = f + 1; }
      obs_act_mapa(&a2, 80000, 0, 0, -6000, -6000, 300, &m2);
      printf("   reproducida: %u medidas de %u emisores en %llu s; movimiento: P = %d por mil al grabar y %d al reproducir, lo mas probable en (%d,%d) y (%d,%d)\n", med, emi, (unsigned long long)(tmax / 1000), m1.p_mil, m2.p_mil, m1.mx, m1.my, m2.mx, m2.my);
      OK(med == g.lineas - 6 && emi == 6, "todas las lineas leidas"); OK(m1.p_mil >= 800 && !memcmp(&m1, &m2, sizeof m1), "al reproducir sale lo mismo"); OK(m1.S[28 * OBS_ACT_G + 20] >= m1.smax_q6 - 96 && m1.S[10 * OBS_ACT_G + 30] < m1.smax_q6 - 256, "la linea hacia el emisor 2, y no otro sitio: %d %d de %d", m1.S[28 * OBS_ACT_G + 20], m1.S[10 * OBS_ACT_G + 30], m1.smax_q6); }
    printf("test_obs_graba: %d comprobaciones, %d fallos\n", hechas, fallos);
    return fallos != 0;
}
