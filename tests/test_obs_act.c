/* SOMA_1072_OBS_MOVIMIENTO: por donde se mueve algo con el equipo quieto (src/apps/obs_act.h). Las cuentas de e^x y ln contra las de
 * verdad; y casas simuladas con decimales: emisores fijos, el equipo quieto, ruido en cada senal, y alguien que se mueve en un sitio.
 * La perturbacion simulada sigue otra ley que la que supone el programa (no se le regala el modelo). Se mide: cuantas veces avisa sin
 * que se mueva nada, cuantas lo nota cuando si, si el sitio de verdad cae en la zona que pinta, y cuanto se estrecha esa zona con mas
 * emisores. */
#define _GNU_SOURCE
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/apps/obs_act.h"

static int fallos, hechas;
#define OK(c, ...) do { hechas++; if (!(c)) { fallos++; printf("FALLA (linea %d): ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static uint32_t semilla = 20261224;
static uint32_t azar(void) { semilla = semilla * 1664525u + 1013904223u; return semilla >> 8; }
static double uni(void) { return (azar() % 1000000) / 1000000.0; }
static double gau(void) { double a = uni() + 1e-9, b = uni(); return sqrt(-2 * log(a)) * cos(2 * M_PI * b); }

static void t_cuentas(void)
{
    for (int x = -16 * 256; x <= 16 * 256; x += 7) { double v = exp(x / 256.0), g = obs_act_exp_q16(x) / 65536.0; OK(fabs(g - v) <= v * 0.004 + 2.0 / 65536, "exp(%f): %f y %f", x / 256.0, g, v); }
    OK(obs_act_exp_q16(-5000) == 0 && obs_act_exp_q16(0) == 65536, "extremos");
    for (double y = 0.0002; y < 30000; y *= 1.07) { int32_t g = obs_act_ln_q8((int64_t)(y * 65536)); OK(fabs(g / 256.0 - log(floor(y * 65536) / 65536)) < 0.012, "ln(%f): %f y %f", y, g / 256.0, log(y)); }
    OK(obs_act_ln_q8(65536) == 0 && obs_act_ln_q8(0) == -16 * 256, "ln en 1 y en 0");
    for (uint64_t v = 0; v < 2000000; v += 997) OK(obs_act_raiz(v * v) == v && obs_act_raiz(v * v + v) == v, "raiz");
}

struct casa { int n; double ex[OBS_ACT_ENLACES], ey[OBS_ACT_ENLACES], s0[OBS_ACT_ENLACES], media[OBS_ACT_ENLACES], cada[OBS_ACT_ENLACES], prox[OBS_ACT_ENLACES]; double qx, qy; };
static void casa_nueva(struct casa *c, int n)
{
    c->n = n; c->qx = 1.0 + uni() * 2; c->qy = 1.0 + uni() * 2;
    for (int i = 0; i < n; i++) {
        do { c->ex[i] = uni() * 10; c->ey[i] = uni() * 8; } while (hypot(c->ex[i] - c->qx, c->ey[i] - c->qy) < 2.5);
        c->s0[i] = 0.6 + uni() * 0.9; c->media[i] = -45 - uni() * 30; c->cada[i] = 0.35 + uni() * 0.6; c->prox[i] = uni();
    }
}
/* cuanto tiembla de mas el enlace i si alguien se mueve en (px, py): otra ley que la del programa (cae como 1/(1+(exceso/0,12)^2)) */
static double extra(const struct casa *c, int i, double px, double py)
{
    double d = hypot(c->ex[i] - c->qx, c->ey[i] - c->qy), ex = hypot(px - c->qx, py - c->qy) + hypot(px - c->ex[i], py - c->ey[i]) - d;
    return 3.5 / (1 + (ex / 0.12) * (ex / 0.12));
}
/* avanza el tiempo de t0 a t1 (segundos); si hay alguien, en (px, py), dando pasos de medio metro alrededor */
static void corre(struct obs_act *a, struct casa *c, double t0, double t1, int hay, double px, double py)
{
    for (;;) {
        int i = 0; for (int k = 1; k < c->n; k++) if (c->prox[k] < c->prox[i]) i = k;
        double t = c->prox[i]; if (t >= t1) break;
        if (t >= t0) { double s = c->s0[i], x = px + 0.25 * sin(t * 2.1), y = py + 0.25 * cos(t * 1.7); if (hay) { double e = extra(c, i, x, y); s = sqrt(s * s + e * e); } obs_act_mide(a, (uint16_t)i, (uint64_t)(t * 1000), (int)lrint(c->media[i] + s * gau())); }
        c->prox[i] = t + c->cada[i] * (0.7 + 0.6 * uni());
    }
}
static void mapa(struct obs_act *a, struct casa *c, double t, struct obs_act_mapa *m)
{
    for (int i = 0; i < c->n; i++) obs_act_situa(a, (uint16_t)i, 1, (int32_t)(c->ex[i] * 1000), (int32_t)(c->ey[i] * 1000));
    obs_act_mapa(a, (uint64_t)(t * 1000), (int32_t)(c->qx * 1000), (int32_t)(c->qy * 1000), -1000, -1000, 300, m);
}
static void t_casas(void)
{
    static struct obs_act a; static struct obs_act_mapa m; struct casa c;
    /* 1) sin que se mueva nada: no avisa */
    { long ev = 0, av = 0, pmax = 0;
      for (int v = 0; v < 40; v++) { casa_nueva(&c, 4 + v % 7); obs_act_inicia(&a); corre(&a, &c, 0, 60, 0, 0, 0); int hay, li = obs_act_listos(&a, &hay); OK(li == c.n && hay == c.n, "aprendidos %d de %d", li, c.n);
        for (int s = 60; s < 660; s++) { corre(&a, &c, s, s + 1, 0, 0, 0); mapa(&a, &c, s + 1, &m); ev++; if (m.p_mil >= 800) av++; if (m.p_mil > pmax) pmax = m.p_mil; } }
      printf("   en reposo: %ld segundos en 40 casas, avisos (P >= 80 %%) en %ld; la P mayor vista, %ld por mil\n", ev, av, pmax);
      OK(av * 1000 <= ev * 2, "demasiados avisos en reposo: %ld de %ld", av, ev); }
    { long ev = 0, av = 0;                                           /* lo mismo sin ningun emisor situado */
      for (int v = 0; v < 20; v++) { casa_nueva(&c, 4 + v % 7); obs_act_inicia(&a); corre(&a, &c, 0, 60, 0, 0, 0);
        for (int s = 60; s < 660; s++) { corre(&a, &c, s, s + 1, 0, 0, 0); obs_act_mapa(&a, (uint64_t)(s + 1) * 1000, 0, 0, -1000, -1000, 300, &m); ev++; if (m.p_mil >= 800) av++; } }
      printf("   en reposo y sin situar ninguno: avisos en %ld de %ld segundos\n", av, ev); OK(av * 1000 <= ev * 2, "avisos en reposo sin situar: %ld de %ld", av, ev); }
    /* 2) alguien se mueve en un sitio: lo nota, y el sitio cae en la zona. Con 3, 6 y 10 emisores */
    for (int ne = 3; ne <= 10; ne += ne == 3 ? 3 : 4) {
        int casos = 0, visto = 0, notado = 0, dentro = 0, dentro95 = 0; double area = 0, dang = 0, ddist = 0; int nang = 0;
        for (int v = 0; v < 150; v++) {
            casa_nueva(&c, ne); obs_act_inicia(&a); corre(&a, &c, 0, 60, 0, 0, 0);
            double px = uni() * 10, py = uni() * 8, emax = 0; for (int i = 0; i < ne; i++) { double e = extra(&c, i, px, py); if (e > emax) emax = e; }
            corre(&a, &c, 60, 75, 1, px, py); mapa(&a, &c, 75, &m); casos++;
            if (emax < 2.0) { if (m.p_mil >= 800) { } continue; }      /* lejos de todas las lineas: no se puede notar, y no cuenta */
            visto++; if (m.p_mil < 800) continue;
            notado++; int cx = (int)((px * 1000 + 1000) / 300), cy = (int)((py * 1000 + 1000) / 300);
            if (cx >= 0 && cx < OBS_ACT_G && cy >= 0 && cy < OBS_ACT_G) { int s = m.S[cy * OBS_ACT_G + cx]; if (s >= m.nivel68_q6) dentro++; if (s >= m.smax_q6 - 4 * 64) dentro95++; }
            area += m.area68_dm2 / 100.0;
            if (hypot(px - c.qx, py - c.qy) > 1.0) { double a1 = atan2(px - c.qx, py - c.qy), a2 = atan2(m.mx / 1000.0 - c.qx, m.my / 1000.0 - c.qy), d = fabs(a1 - a2); if (d > M_PI) d = 2 * M_PI - d; dang += d * 180 / M_PI; ddist += hypot(px - m.mx / 1000.0, py - m.my / 1000.0); nang++; }
        }
        printf("   con %2d emisores: de %d sitios, %d junto a alguna linea; notados %d; el sitio dentro de la zona del 68 %%: %d (a menos de 4 nats de la mejor celda: %d); zona media %.1f m2; error medio de direccion %.0f grados, de sitio %.1f m\n",
               ne, casos, visto, notado, dentro, dentro95, notado ? area / notado : 0, nang ? dang / nang : 0, nang ? ddist / nang : 0);
        OK(visto >= 20 && notado * 100 >= visto * 60, "con %d emisores se nota poco: %d de %d", ne, notado, visto);
        OK(dentro95 * 100 >= notado * 80, "el sitio cae fuera de lo pintado demasiadas veces: %d de %d", dentro95, notado);
    }
    /* 3) junto al equipo: tiemblan todas */
    { int junto = 0, n = 0; for (int v = 0; v < 40; v++) { casa_nueva(&c, 6); obs_act_inicia(&a); corre(&a, &c, 0, 60, 0, 0, 0); corre(&a, &c, 60, 75, 1, c.qx + 0.2, c.qy - 0.1); mapa(&a, &c, 75, &m); n++; junto += m.junto && m.p_mil >= 800; }
      printf("   alguien junto al equipo: dicho en %d de %d\n", junto, n); OK(junto * 100 >= n * 85, "junto al equipo"); }
    /* 4) deja de moverse: en medio minuto ya no avisa; y un enlace que calla deja de opinar */
    { int sigue = 0; for (int v = 0; v < 40; v++) { casa_nueva(&c, 6); obs_act_inicia(&a); corre(&a, &c, 0, 60, 0, 0, 0); corre(&a, &c, 60, 80, 1, c.qx + 0.2, c.qy); corre(&a, &c, 80, 110, 0, 0, 0); mapa(&a, &c, 110, &m); sigue += m.p_mil >= 500; }
      OK(sigue <= 1, "tras parar sigue avisando en %d de 40", sigue);
      mapa(&a, &c, 110 + 60, &m); OK(m.enlaces == 0 && m.p_mil <= 100, "enlaces callados: %d opinan, P %d", m.enlaces, m.p_mil); }
    /* 5) sin emisores situados se nota que algo se mueve, pero no se dice donde; y olvidar vuelve a aprender */
    { casa_nueva(&c, 5); obs_act_inicia(&a); corre(&a, &c, 0, 60, 0, 0, 0); corre(&a, &c, 60, 75, 1, c.qx, c.qy); obs_act_mapa(&a, 75000, 0, 0, -1000, -1000, 300, &m); OK(m.p_mil >= 800 && m.sin_sitio && m.junto && m.enlaces == 5 && m.alterados >= 4, "sin situar se nota (y, como tiemblan casi todas, junto al equipo), pero no se pinta donde: P %d, %d enlaces, %d alterados", m.p_mil, m.enlaces, m.alterados);
      obs_act_olvida(&a); int hay; OK(obs_act_listos(&a, &hay) == 0 && hay == 5, "olvida"); for (int i = 0; i < 40; i++) OK(obs_act_enlace_de(&a, (uint16_t)(100 + i), 1) >= 0 || i >= OBS_ACT_ENLACES - 5, "caben"); obs_act_quita(&a, 100); OK(obs_act_enlace_de(&a, 100, 0) < 0, "quita"); }
}
int main(void)
{
    t_cuentas(); t_casas();
    printf("test_obs_act: %d comprobaciones, %d fallos\n", hechas, fallos);
    return fallos != 0;
}
