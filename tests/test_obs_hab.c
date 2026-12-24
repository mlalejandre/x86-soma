/* SOMA_1071_OBS_PLANO: el plano de habitaciones (src/apps/obs_hab.h): areas, lados y centro contra la cuenta con decimales; estar dentro o
 * fuera contra otro metodo (suma de angulos) en miles de puntos al azar; que vale y que no como habitacion; guardar y leer, tambien
 * archivos rotos y al azar. */
#define _GNU_SOURCE
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/apps/obs_hab.h"

static int fallos, hechas;
#define OK(c, ...) do { hechas++; if (!(c)) { fallos++; printf("FALLA (linea %d): ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static uint32_t semilla = 777;
static uint32_t azar(void) { semilla = semilla * 1664525u + 1013904223u; return semilla >> 8; }
static int entre(int a, int b) { return a + (int)(azar() % (uint32_t)(b - a + 1)); }

/* dentro, por la suma de los angulos con que se ve cada pared desde el punto: una vuelta entera si esta dentro, nada si esta fuera */
static int dentro_ang(const struct obs_hab *h, double px, double py)
{
    double s = 0;
    for (int i = 0; i < h->n; i++) { int j = (i + 1) % h->n; double a = atan2(h->y[i] - py, h->x[i] - px), b = atan2(h->y[j] - py, h->x[j] - px), d = b - a; while (d > M_PI) d -= 2 * M_PI; while (d < -M_PI) d += 2 * M_PI; s += d; }
    return fabs(s) > M_PI;
}
static double a_pared(const struct obs_hab *h, double px, double py)
{
    double m = 1e18;
    for (int i = 0; i < h->n; i++) {
        int j = (i + 1) % h->n; double ax = h->x[i], ay = h->y[i], dx = h->x[j] - ax, dy = h->y[j] - ay, t = ((px - ax) * dx + (py - ay) * dy) / (dx * dx + dy * dy);
        t = t < 0 ? 0 : t > 1 ? 1 : t;
        double d = hypot(px - ax - t * dx, py - ay - t * dy); if (d < m) m = d;
    }
    return m;
}
/* una habitacion al azar que vale: un poligono en estrella alrededor de un centro (asi sus paredes no se cruzan) */
static void al_azar(struct obs_hab *h)
{
    for (;;) {
        memset(h, 0, sizeof *h);
        int n = entre(3, OBS_HAB_V), cx = entre(-20000, 20000), cy = entre(-20000, 20000); double a0 = entre(0, 359) * M_PI / 180;
        h->n = (uint8_t)n; h->piso = (int8_t)entre(-3, 3);
        for (int i = 0; i < n; i++) { double a = a0 + 2 * M_PI * (i + entre(-25, 25) / 100.0) / n, r = entre(1500, 6000); h->x[i] = cx + (int32_t)lrint(r * cos(a)); h->y[i] = cy + (int32_t)lrint(r * sin(a)); }
        if (obs_hab_valida(h)) return;
    }
}

static void t_geometria(void)
{
    struct obs_hab h; memset(&h, 0, sizeof h);
    obs_hab_rect(&h, 3000, -1000, -1000, 2000);                      /* dada del reves: queda ordenada */
    OK(h.n == 4 && h.x[0] == -1000 && h.y[0] == -1000 && h.x[2] == 3000 && h.y[2] == 2000, "rectangulo");
    OK(obs_hab_area_mm2(&h) == 12000000, "area %lld", (long long)obs_hab_area_mm2(&h)); OK(obs_hab_area2(&h) > 0, "sentido");
    OK(obs_hab_lado_mm(&h, 0) == 4000 && obs_hab_lado_mm(&h, 1) == 3000 && obs_hab_lado_mm(&h, 3) == 3000, "lados");
    { int32_t cx, cy; obs_hab_centro(&h, &cx, &cy); OK(cx == 1000 && cy == 500, "centro %d %d", cx, cy); }
    OK(obs_hab_valida(&h), "vale");
    OK(obs_hab_dentro(&h, 0, 0) && obs_hab_dentro(&h, -1000, 0) && obs_hab_dentro(&h, 3000, 2000) && obs_hab_dentro(&h, 1000, -1000), "dentro y en el borde");
    OK(!obs_hab_dentro(&h, -1001, 0) && !obs_hab_dentro(&h, 0, 2001) && !obs_hab_dentro(&h, 5000, 500) && !obs_hab_dentro(&h, -5000, -1000), "fuera");
    OK(obs_hab_a_pared(&h, 0, 0) == 1000 && obs_hab_a_pared(&h, 2900, 500) == 100 && obs_hab_a_pared(&h, 6000, 6000) == 5000, "a la pared");
    /* una ele */
    struct obs_hab l; memset(&l, 0, sizeof l); l.n = 6; { int32_t X[6] = { 0, 5000, 5000, 2000, 2000, 0 }, Y[6] = { 0, 0, 2000, 2000, 4000, 4000 }; for (int i = 0; i < 6; i++) { l.x[i] = X[i]; l.y[i] = Y[i]; } }
    OK(obs_hab_valida(&l) && obs_hab_area_mm2(&l) == 14000000, "ele"); OK(obs_hab_dentro(&l, 1000, 3000) && !obs_hab_dentro(&l, 3000, 3000) && obs_hab_dentro(&l, 4000, 1000), "ele dentro");
    { int32_t cx, cy; obs_hab_centro(&l, &cx, &cy); OK(abs(cx - 2071) <= 1 && abs(cy - 1571) <= 1, "centro de la ele %d %d", cx, cy); }
    /* lo que no vale */
    struct obs_hab m = h; m.n = 2; OK(!obs_hab_valida(&m), "dos esquinas"); m = h; m.n = 9; OK(!obs_hab_valida(&m), "nueve");
    m = h; m.x[1] = m.x[0] + 300; OK(!obs_hab_valida(&m), "lado enano"); m = h; m.x[2] = 90000; OK(!obs_hab_valida(&m), "lejos"); m = h; m.piso = 4; OK(!obs_hab_valida(&m), "piso");
    m = h; { int32_t t = m.x[2]; m.x[2] = m.x[3]; m.x[3] = t; } OK(!obs_hab_valida(&m), "paredes cruzadas (un lazo)");
    obs_hab_rect(&m, 0, 0, 700, 700); OK(!obs_hab_valida(&m), "menos de medio metro cuadrado"); obs_hab_rect(&m, 0, 0, 800, 800); OK(obs_hab_valida(&m), "0,64 m2 vale");
    /* al azar, contra la cuenta con decimales */
    for (int v = 0; v < 400; v++) {
        al_azar(&h); double a = 0, sx = 0, sy = 0;
        for (int i = 0; i < h.n; i++) { int j = (i + 1) % h.n; double c = (double)h.x[i] * h.y[j] - (double)h.x[j] * h.y[i]; a += c; sx += (h.x[i] + h.x[j]) * c; sy += (h.y[i] + h.y[j]) * c; }
        OK(llabs(obs_hab_area_mm2(&h) - llrint(fabs(a) / 2)) <= 1, "area al azar");
        { int32_t cx, cy; obs_hab_centro(&h, &cx, &cy); OK(fabs(cx - sx / (3 * a)) <= 2 && fabs(cy - sy / (3 * a)) <= 2, "centro al azar"); }
        for (int i = 0; i < h.n; i++) { int j = (i + 1) % h.n; OK(fabs(obs_hab_lado_mm(&h, i) - hypot(h.x[j] - h.x[i], h.y[j] - h.y[i])) <= 1, "lado al azar"); }
        for (int q = 0; q < 60; q++) {
            int px = entre(-28000, 28000), py = entre(-28000, 28000); if (q & 1) { px = h.x[0] + entre(-7000, 7000); py = h.y[0] + entre(-7000, 7000); }
            double d = a_pared(&h, px, py); OK(fabs(obs_hab_a_pared(&h, px, py) - d) <= 2, "a la pared al azar: %u y %.1f", obs_hab_a_pared(&h, px, py), d);
            if (d > 2) OK(obs_hab_dentro(&h, px, py) == dentro_ang(&h, px, py), "dentro al azar (%d,%d) a %.1f de la pared", px, py, d);
        }
        for (int i = 0; i < h.n; i++) OK(obs_hab_dentro(&h, h.x[i], h.y[i]), "la esquina cuenta como dentro");
    }
}
static void t_plano(void)
{
    static struct obs_plano p, q; struct obs_hab h; memset(&p, 0, sizeof p); memset(&h, 0, sizeof h);
    obs_hab_rect(&h, -2500, -2000, 2500, 3000); strcpy(h.nombre, "Sal\303\263n"); OK(obs_plano_pon(&p, -1, &h) == 0, "salon");
    obs_hab_rect(&h, 2500, -2000, 5500, 1000); strcpy(h.nombre, "Cocina"); OK(obs_plano_pon(&p, -1, &h) == 1, "cocina");
    obs_hab_rect(&h, -1000, 500, 500, 2000); strcpy(h.nombre, "Armario"); OK(obs_plano_pon(&p, -1, &h) == 2, "armario, dentro del salon");
    obs_hab_rect(&h, -2500, -2000, 2500, 3000); strcpy(h.nombre, "Dormitorio"); h.piso = 1; h.medida = 1; h.err_mm = 180; OK(obs_plano_pon(&p, -1, &h) == 3, "arriba");
    OK(obs_plano_donde(&p, 0, 0, 0) == 0 && obs_plano_donde(&p, 0, 3000, 0) == 1 && obs_plano_donde(&p, 0, 0, 1000) == 2, "donde");
    OK(obs_plano_donde(&p, 1, 0, 0) == 3 && obs_plano_donde(&p, 1, 3000, 0) == -1 && obs_plano_donde(&p, -1, 0, 0) == -1 && obs_plano_donde(&p, 0, 9000, 0) == -1, "donde, por pisos");
    h.piso = 0; h.x[0] = 99999; OK(obs_plano_pon(&p, -1, &h) == -1 && p.n == 4, "la que no vale no entra"); OK(obs_plano_pon(&p, 7, &p.h[0]) == -1, "cambiar una que no hay");
    char t[4096]; uint32_t n = obs_plano_guarda(&p, t, sizeof t); OK(n > 40 && n < sizeof t, "guarda %u", n);
    OK(obs_plano_lee(&q, t, n) == 4, "lee"); OK(q.n == 4 && !memcmp(&q.h[3].x, &p.h[3].x, sizeof p.h[3].x) && !strcmp(q.h[0].nombre, "Sal\303\263n") && q.h[3].piso == 1 && q.h[3].medida == 1 && q.h[3].err_mm == 180 && !strcmp(q.h[2].nombre, "Armario"), "lo mismo");
    for (uint32_t k = 0; k < 4; k++) OK(!memcmp(q.h[k].x, p.h[k].x, sizeof p.h[k].x) && !memcmp(q.h[k].y, p.h[k].y, sizeof p.h[k].y) && q.h[k].n == p.h[k].n, "esquinas %u", k);
    /* sin nombre, con espacios en el nombre, y lineas que no son */
    { const char *s = "algo\nH 0 0 0 4 0 0 3000 0 3000 3000 0 3000 \nH 1 1 250 3 0 0 4000 0 0 4000 El cuarto de Ana\nH 0 0 0 4 0 0 1 1 2 2 3 3 mala\nH 9 0 0 4 0 0 3000 0 3000 3000 0 3000 x\nH 0 0 0 4 0 0 3000 0\nX\n";
      OK(obs_plano_lee(&q, s, (uint32_t)strlen(s)) == 2, "dos buenas de seis lineas: %u", q.n); OK(q.h[0].nombre[0] == 0 && !strcmp(q.h[1].nombre, "El cuarto de Ana") && q.h[1].n == 3 && q.h[1].err_mm == 250, "sus datos"); }
    OK(obs_plano_quita(&p, 1) == 0 && p.n == 3 && !strcmp(p.h[1].nombre, "Armario") && obs_plano_quita(&p, 5) == -1, "quitar");
    /* lleno */
    memset(&p, 0, sizeof p); obs_hab_rect(&h, 0, 0, 3000, 3000); h.piso = 0; for (int k = 0; k < OBS_HAB_MAX; k++) OK(obs_plano_pon(&p, -1, &h) == k, "cabe"); OK(obs_plano_pon(&p, -1, &h) == -1, "no caben mas");
    { static char g[16384]; n = obs_plano_guarda(&p, g, sizeof g); OK(obs_plano_lee(&q, g, n) == OBS_HAB_MAX, "lleno, ida y vuelta"); n = obs_plano_guarda(&p, g, 200); OK(n <= 200 && obs_plano_lee(&q, g, n) >= 1 && q.n < OBS_HAB_MAX, "sin sitio: las que quepan, enteras"); }
    /* ida y vuelta al azar, y archivos estropeados: ni se cuelga ni deja pasar una habitacion imposible */
    for (int v = 0; v < 300; v++) {
        memset(&p, 0, sizeof p); int c = entre(1, 8); for (int k = 0; k < c; k++) { al_azar(&h); snprintf(h.nombre, sizeof h.nombre, "Hab %d", k); h.err_mm = (uint16_t)entre(0, 900); h.medida = (uint8_t)entre(0, 1); obs_plano_pon(&p, -1, &h); }
        static char g[8192]; n = obs_plano_guarda(&p, g, sizeof g); { int l = obs_plano_lee(&q, g, n); OK(l == c, "ida y vuelta al azar: %d de %d", l, c); for (int k = 0; k < c && k < l; k++) OK(!memcmp(&p.h[k], &q.h[k], sizeof p.h[k]), "ida y vuelta al azar, la %d: %.200s", k, g); }
        for (int r = 0; r < 12; r++) g[azar() % n] = azar() & 1 ? (char)azar() : "0123456789 -H\n"[azar() % 14];
        obs_plano_lee(&q, g, n); OK(q.n <= OBS_HAB_MAX, "roto"); for (uint32_t k = 0; k < q.n; k++) OK(obs_hab_valida(&q.h[k]), "de un archivo roto no sale una habitacion imposible");
        obs_plano_lee(&q, g, azar() % (n + 1)); for (uint32_t k = 0; k < q.n; k++) OK(obs_hab_valida(&q.h[k]), "cortado");
    }
}
int main(void)
{
    t_geometria(); t_plano();
    printf("test_obs_hab: %d comprobaciones, %d fallos\n", hechas, fallos);
    return fallos != 0;
}
