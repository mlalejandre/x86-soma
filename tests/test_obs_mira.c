/* SOMA_1073_OBS_MEDIR: medir una habitacion con la camara y unos pasos (src/apps/obs_mira.h). Las cuentas de angulos contra las de verdad;
 * la triangulacion con rumbos exactos y con error; y habitaciones dibujadas: paredes con cuadros, muebles y trozos lisos, una camara
 * que gira (con su ruido, su cambio de exposicion y sin estar justo sobre el eje de giro), alguien que apunta a cada esquina con su
 * pulso, camina unos pasos que no miden lo que cree y da otra vuelta. Se mide cuanto se equivoca la camara como brujula y a cuanto
 * quedan las esquinas de donde estan. */
#define _GNU_SOURCE
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/apps/obs_mira.h"

static int fallos, hechas;
#define OK(c, ...) do { hechas++; if (!(c)) { fallos++; printf("FALLA (linea %d): ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static uint32_t semilla = 31415;
static uint32_t azar(void) { semilla = semilla * 1664525u + 1013904223u; return semilla >> 8; }
static double uni(void) { return (azar() % 1000000) / 1000000.0; }
static double gau(void) { double a = uni() + 1e-9, b = uni(); return sqrt(-2 * log(a)) * cos(2 * M_PI * b); }
#define G(r) ((r) * 180 / M_PI)
#define R(g) ((g) * M_PI / 180)

static void t_cuentas(void)
{
    for (int i = -4000; i <= 4000; i++) { double y = i / 100.0, v = atan(y / 7.3), g = obs_mira_atan((int64_t)lrint(y * 1000), 7300) / 16777216.0; OK(fabs(g - v) < 3e-5, "atan(%f): %f y %f", y / 7.3, g, v); }
    for (int mg = -400000; mg <= 400000; mg += 137) { double v = sin(R(mg / 1000.0)), g = obs_mira_sen(mg) / 65536.0, c = obs_mira_cos(mg) / 65536.0; OK(fabs(g - v) < 6e-5 && fabs(c - cos(R(mg / 1000.0))) < 6e-5, "sen(%d): %f y %f", mg, g, v); }
    /* triangular con rumbos exactos: una esquina cualquiera, dos sitios */
    for (int k = 0; k < 4000; k++) {
        double px = (uni() - 0.5) * 12, py = (uni() - 0.5) * 12, b = 1 + uni() * 3; if (fabs(px) < 0.5) continue;
        double a = G(atan2(px, py)), c = G(atan2(px, py - b)); int64_t x, y; int r = obs_mira_cruza((int32_t)lrint(a * 1000), (int32_t)lrint(c * 1000), (int32_t)lrint(b * 1000), &x, &y);
        double par = fabs(c - a); if (par > 180) par = 360 - par;
        if (par > 6 && par < 174) OK(!r && hypot(x / 1000.0 - px, y / 1000.0 - py) < 0.02 + 0.004 * hypot(px, py) * hypot(px, py), "cruce (%f,%f) b %f: %d (%f,%f)", px, py, b, r, x / 1000.0, y / 1000.0);
    }
    { int64_t x, y; OK(obs_mira_cruza(30000, 31000, 2000, &x, &y) == -1 && obs_mira_cruza(30000, 20000, 2000, &x, &y) == -1 && obs_mira_cruza(0, 0, 2000, &x, &y) == -1, "visuales que no se cruzan, o se cruzan detras"); }
}

/* una habitacion: un poligono; cada pared con su dibujo (una fila de tonos); la luz de un punto de la pared */
struct sala { int n; double x[8], y[8]; uint8_t tono[8][4096]; uint32_t acum[8][4097]; double liso0[8], liso1[8]; };
static void sala_pinta(struct sala *s, double liso)
{
    for (int w = 0; w < s->n; w++) {
        int base = 90 + (int)(azar() % 80), v = base; s->liso0[w] = s->liso1[w] = -1;
        for (int i = 0; i < 4096; i++) { if (azar() % 37 == 0) v = 40 + (int)(azar() % 180); else if (azar() % 5 == 0) v += (int)(azar() % 21) - 10; if (v < 20) v = 20; if (v > 235) v = 235; s->tono[w][i] = (uint8_t)v; }
        if (liso > 0 && uni() < 0.5) { s->liso0[w] = uni() * (1 - liso); s->liso1[w] = s->liso0[w] + liso; int a = (int)(s->liso0[w] * 4096), b = (int)(s->liso1[w] * 4096); for (int i = a; i < b && i < 4096; i++) s->tono[w][i] = (uint8_t)base; }
        s->acum[w][0] = 0; for (int i = 0; i < 4096; i++) s->acum[w][i + 1] = s->acum[w][i] + s->tono[w][i];
    }
}
/* lo que ve la camara en (cx, cy) mirando con rumbo psi (radianes, hacia la derecha desde +y): una imagen de w x 12. Cada punto de la
 * imagen recoge la luz de todo el trozo de pared que abarca (como una camara de verdad), no la de un solo punto */
static int rayo(const struct sala *s, double cx, double cy, double ang, double *tm, double *um)
{
    double dx = sin(ang), dy = cos(ang); int wm = -1; *tm = 1e9;
    for (int k = 0; k < s->n; k++) {
        int j = (k + 1) % s->n; double ex = s->x[j] - s->x[k], ey = s->y[j] - s->y[k], den = dx * ey - dy * ex; if (fabs(den) < 1e-12) continue;
        double t = ((s->x[k] - cx) * ey - (s->y[k] - cy) * ex) / den, u = ((s->x[k] - cx) * dy - (s->y[k] - cy) * dx) / den;
        if (t > 1e-6 && u >= -1e-9 && u <= 1 + 1e-9 && t < *tm) { *tm = t; *um = u < 0 ? 0 : u > 1 ? 1 : u; wm = k; }
    }
    return wm;
}
static void foto(const struct sala *s, double cx, double cy, double psi, double f_px, int w, uint32_t *rgb, double gan, double ruido)
{
    for (int px = 0; px < w; px++) {
        double t0, u0, t1, u1, tm, um, tono; int w0 = rayo(s, cx, cy, psi + atan((px - w / 2.0) / f_px), &t0, &u0), w1 = rayo(s, cx, cy, psi + atan((px + 1 - w / 2.0) / f_px), &t1, &u1), wm = rayo(s, cx, cy, psi + atan((px + 0.5 - w / 2.0) / f_px), &tm, &um);
        if (wm < 0) { wm = 0; tm = 1; um = 0; }
        double larg = hypot(s->x[(wm + 1) % s->n] - s->x[wm], s->y[(wm + 1) % s->n] - s->y[wm]);           /* un tono cada 2,5 mm */
        if (w0 == wm && w1 == wm) { int a = (int)(u0 * larg * 400), b = (int)(u1 * larg * 400); if (a > b) { int q = a; a = b; b = q; } if (a > 4095) a = 4095; if (b > 4095) b = 4095; tono = (double)(s->acum[wm][b + 1] - s->acum[wm][a]) / (b + 1 - a); }
        else { int idx = (int)(um * larg * 400); tono = s->tono[wm][idx > 4095 ? 4095 : idx]; }
        double luz = tono * gan * (0.75 + 0.25 / (1 + tm * 0.15));
        for (int y = 0; y < 12; y++) { int v = (int)lrint(luz + ruido * gau()); if (v < 0) v = 0; if (v > 255) v = 255; rgb[y * w + px] = (uint32_t)(v << 16 | v << 8 | v); }
    }
}
/* una vuelta entera desde (sx, sy): se apunta a cada punto de la lista (rumbos de verdad), con pulso; devuelve los rumbos medidos */
static int g_dep, g_n, g_m, g_c, g_cv, g_mp[16], g_mr[16]; static struct obs_vg VG;
struct vuelta { int n; int32_t mg[OBS_VG_MARCAS]; int campo, r, orden[OBS_VG_MARCAS]; double err_max; };
static void da_vuelta(const struct sala *s, double sx, double sy, double brazo, const double *px, const double *py, const int *tipo, int n, double hfov, double pulso, double vel, int sentido, struct vuelta *o)
{
    static uint32_t rgb[640 * 12]; int w = 640; double f = w / 2.0 / tan(R(hfov) / 2), gan = 1.0;
    double rumbo[OBS_VG_MARCAS], psi; int orden[OBS_VG_MARCAS];
    for (int i = 0; i < n; i++) rumbo[i] = atan2(px[i] - sx, py[i] - sy);
    obs_vg_inicia(&VG); psi = rumbo[0] + R(pulso) * gau(); double psi0 = psi; o->n = n + 1;
    for (int i = 0; i < n; i++) orden[i] = i;
    /* el orden en que van saliendo al girar en ese sentido */
    for (int a = 1; a < n; a++) for (int b = a; b > 1; b--) { double d1 = fmod((rumbo[orden[b]] - rumbo[0]) * sentido + 4 * M_PI, 2 * M_PI), d0 = fmod((rumbo[orden[b - 1]] - rumbo[0]) * sentido + 4 * M_PI, 2 * M_PI); if (d1 < d0) { int t = orden[b]; orden[b] = orden[b - 1]; orden[b - 1] = t; } }
    #define VE() do { gan += 0.01 * gau(); if (gan < 0.8) gan = 0.8; if (gan > 1.2) gan = 1.2; foto(s, sx + brazo * sin(psi), sy + brazo * cos(psi), psi, f, w, rgb, gan, 1.5); int q_ = obs_vg_cuadro(&VG, rgb, (uint32_t)w, 12); if (g_dep) { double tr = 0; for (int j_ = 0; j_ < VG.n_pasos; j_++) tr += atan(VG.paso_q4[j_] / 16.0 * (w / (double)OBS_VG_NC) / f); tr += atan(VG.res_q4 / 16.0 * (w / (double)OBS_VG_NC) / f); printf("      total %.2f seguido %.2f q %d res %d pasos %d perdido %d\n", G(sentido * total), G(tr), q_, VG.res_q4, VG.n_pasos, VG.perdido); } } while (0)
    double total = 0;
    VE(); VE(); obs_vg_marca(&VG, OBS_VG_ESQUINA);
    for (int k = 1; k <= n; k++) {
        double meta = k < n ? fmod((rumbo[orden[k]] - rumbo[0]) * sentido + 4 * M_PI, 2 * M_PI) : 2 * M_PI; meta += R(pulso) * gau() * (k < n);
        while (total < meta) { double d = R(vel) * (0.6 + 0.8 * uni()); if (total + d > meta) d = meta - total; total += d; psi = psi0 + sentido * total; VE(); }
        VE(); obs_vg_marca(&VG, k < n ? tipo[orden[k]] : OBS_VG_CIERRE);
    }
    #undef VE
    g_n = VG.n_pasos; g_m = VG.n_marcas; g_c = VG.cierre_q4; g_cv = VG.cierre_visto; for (int i = 0; i < VG.n_marcas; i++) { g_mp[i] = VG.marca[i].paso; g_mr[i] = VG.marca[i].res_q4; }
    int32_t mg[OBS_VG_MARCAS]; o->r = obs_vg_rumbos(&VG, mg, 0, &o->campo); o->err_max = 0; for (int k = 0; k < n; k++) o->orden[k] = orden[k];
    if (o->r) return;
    for (int k = 0; k < n; k++) { double verdad = fmod(G(rumbo[orden[k]] - rumbo[0]) + 720, 360), e = fabs(mg[k] / 1000.0 - verdad); if (e > 180) e = 360 - e; if (e > o->err_max) o->err_max = e; o->mg[orden[k]] = mg[k]; }
}
static void t_salas(void)
{
    /* la camara como brujula: una vuelta en una sala de 5 x 4 con seis puntos marcados; varias camaras, velocidades y sentidos */
    for (int caso = 0; caso < 5; caso++) {
        static const double CAMPO[5] = { 60, 70, 78, 55, 70 }, VEL[5] = { 2, 3, 5, 2, 8 }, BRAZO[5] = { 0, 0.12, 0.12, 0.35, -0.12 }, LISO[5] = { 0, 0, 0.1, 0, 0.1 };
        int bien = 0, mal = 0, n = 60; double sm = 0, peor = 0, sc = 0;
        for (int v = 0; v < n; v++) {
            struct sala s; s.n = 4; double W = 3 + uni() * 3, H = 3 + uni() * 3; s.x[0] = 0; s.y[0] = 0; s.x[1] = W; s.y[1] = 0; s.x[2] = W; s.y[2] = H; s.x[3] = 0; s.y[3] = H; sala_pinta(&s, LISO[caso]);
            double sx = W * (0.3 + 0.4 * uni()), sy = H * (0.3 + 0.4 * uni()), px[6] = { 0, W, W, 0, W / 2, 0 }, py[6] = { 0, 0, H, H, H, H / 2 }; int tipo[6] = { 0, 0, 0, 0, 1, 0 };
            struct vuelta o; da_vuelta(&s, sx, sy, BRAZO[caso], px, py, tipo, 6, CAMPO[caso], 0, VEL[caso], v & 1 ? 1 : -1, &o);
            if (o.r) { mal++; continue; }
            bien++; sm += o.err_max; if (o.err_max > peor) peor = o.err_max; sc += fabs(o.campo - CAMPO[caso]);
        }
        printf("   brujula: camara de %2.0f grados, %1.0f grados por imagen, a %+.2f m del eje, %s: validas %d de %d; error mayor de rumbo, de media %.2f grados (la peor %.2f); el campo de vision sale con %.1f grados de error\n",
               CAMPO[caso], VEL[caso], BRAZO[caso], LISO[caso] > 0 ? "con trozos lisos" : "paredes con dibujo", bien, n, bien ? sm / bien : 0, peor, bien ? sc / bien : 0);
        OK(bien >= n * 8 / 10, "caso %d: demasiadas vueltas que no valen: %d de %d", caso, mal, n);
        if (caso < 2) OK(bien && sm / bien < 2.0, "caso %d: la brujula se equivoca %.2f grados de media", caso, bien ? sm / bien : 0);   /* los otros tres son para ver hasta donde aguanta: se ensenan, no se exigen */
    }
    /* una pared toda lisa: no vale, y lo dice (no se inventa una vuelta) */
    { struct sala s; s.n = 4; s.x[0] = 0; s.y[0] = 0; s.x[1] = 5; s.y[1] = 0; s.x[2] = 5; s.y[2] = 4; s.x[3] = 0; s.y[3] = 4; sala_pinta(&s, 0); memset(s.tono[1], 128, 4096); memset(s.tono[2], 128, 4096); for (int w = 1; w <= 2; w++) for (int i = 0; i < 4096; i++) s.acum[w][i + 1] = s.acum[w][i] + 128;
      double px[4] = { 0, 5, 5, 0 }, py[4] = { 0, 0, 4, 4 }; int tipo[4] = { 0, 0, 0, 0 }; struct vuelta o; da_vuelta(&s, 2.5, 2, 0.1, px, py, tipo, 4, 70, 0.5, 3, 1, &o); OK(o.r != 0, "con dos paredes lisas la vuelta no puede valer: %d", o.r); }
    /* entero: dos vueltas y unos pasos. Rectangulos y una sala de cinco paredes */
    for (int caso = 0; caso < 3; caso++) {
        int hechos = 0, validos = 0, rect = 0, dentro = 0, tot = 0, n = 60, nq = 0, porque[8] = { 0 }, flojas = 0, nb = 0; double se = 0, sf = 0, peor = 0, sr = 0, s0 = 0, sq = 0, sb = 0;
        for (int v = 0; v < n; v++) {
            struct sala s; int ne = caso == 2 ? 5 : 4; double W = 3 + uni() * 3, H = 3.5 + uni() * 3; s.n = ne;
            if (ne == 4) { s.x[0] = 0; s.y[0] = 0; s.x[1] = W; s.y[1] = 0; s.x[2] = W; s.y[2] = H; s.x[3] = 0; s.y[3] = H; }
            else { s.x[0] = 0; s.y[0] = 0; s.x[1] = W; s.y[1] = 0; s.x[2] = W + 0.8; s.y[2] = H * 0.6; s.x[3] = W * 0.5; s.y[3] = H; s.x[4] = 0; s.y[4] = H * 0.8; }
            sala_pinta(&s, 0.08);
            double sx = W * (0.35 + 0.3 * uni()), sy = H * 0.22 + 0.2 * uni(), b = 1.2 + uni() * 0.9, bcree = b / (1 + (caso ? 0.08 * gau() : 0)), rxp = sx + (uni() - 0.5) * 0.6, ryp = H;     /* la referencia: algo en la pared de enfrente */
            if (ne == 5) { rxp = (s.x[3] + s.x[4]) / 2; ryp = (s.y[3] + s.y[4]) / 2; if (b > 0.55 * hypot(rxp - sx, ryp - sy)) { bcree *= 0.55 * hypot(rxp - sx, ryp - sy) / b; b = 0.55 * hypot(rxp - sx, ryp - sy); } }   /* en la de cinco paredes, hacia el centro de una pared que no tenga una esquina detras */
            double dl = hypot(rxp - sx, ryp - sy), ux = (rxp - sx) / dl, uy = (ryp - sy) / dl, tx = sx + b * ux, ty = sy + b * uy;
            double px[OBS_MIRA_ESQ + 1], py[OBS_MIRA_ESQ + 1]; int tipo[OBS_MIRA_ESQ + 1]; for (int i = 0; i < ne; i++) { px[i] = s.x[i]; py[i] = s.y[i]; tipo[i] = 0; } px[ne] = rxp; py[ne] = ryp; tipo[ne] = 1;
            static struct obs_vg v1, v2; struct vuelta o1, o2; double brazo = caso == 0 ? 0.12 : v % 3 == 0 ? -0.15 : v % 3 == 1 ? 0.12 : 0.30, cree = brazo + (caso ? 0.04 * gau() : 0);
            da_vuelta(&s, sx, sy, brazo, px, py, tipo, ne + 1, 70, caso ? 0.8 : 0, 3, 1, &o1); v1 = VG; da_vuelta(&s, tx, ty, brazo, px, py, tipo, ne + 1, 70, caso ? 0.8 : 0, 3, 1, &o2); v2 = VG; hechos++;
            struct obs_mira_sol so, sin; int campo = 0, r = obs_mira_mide(&v1, &v2, (int32_t)lrint(bcree * 1000), (int32_t)lrint(cree * 1000), 1500, &so, &campo); if (r) { porque[-r]++; continue; }
            int r0 = obs_mira_mide(&v1, &v2, (int32_t)lrint(bcree * 1000), 0, 1500, &sin, 0);
            validos++; rect += so.es_rect; if (ne == 4) sr += so.rect_rms_mm / 1000.0;
            for (int i = 0, q = 0; i <= ne; i++) {                      /* la esquina de verdad, en los ejes de la medida: el primer sitio en el origen y +y hacia la referencia */
                int k = o1.orden[i]; if (k == ne) continue;
                double qx = (s.x[k] - sx) * uy - (s.y[k] - sy) * ux, qy = (s.x[k] - sx) * ux + (s.y[k] - sy) * uy, e = hypot(so.x[q] / 1000.0 - qx, so.y[q] / 1000.0 - qy), ef = hypot(so.x[q] / 1000.0 * b / bcree - qx, so.y[q] / 1000.0 * b / bcree - qy);
                se += e; sf += ef; tot++; if (e > peor) peor = e; if (ef <= 2 * so.err_mm[q] / 1000.0) dentro++;
                if (so.floja[q] || so.err_mm[q] > 600) flojas++; else { sb += ef; nb++; }
                if (!r0) s0 += hypot(sin.x[q] / 1000.0 * b / bcree - qx, sin.y[q] / 1000.0 * b / bcree - qy);
                if (so.es_rect) { sq += hypot(so.rx[q] / 1000.0 * b / bcree - qx, so.ry[q] / 1000.0 * b / bcree - qy); nq++; }
                q++;
            }
        }
        printf("   %s: medidas validas %d de %d; error medio de una esquina %.2f m (la peor %.2f); quitando el error de los pasos, %.2f m; dentro de dos veces su margen, %d de %d%s\n",
               caso == 0 ? "rectangulos, pasos exactos, pulso perfecto, camara a 12 cm del eje (sabido)" : caso == 1 ? "rectangulos, pasos con un 8 % de error, pulso de 0,8 grados, camara a -15, 12 o 30 cm del eje (sabido con 4 cm de error)" : "salas de cinco paredes, lo mismo",
               validos, hechos, tot ? se / tot : 0, peor, tot ? sf / tot : 0, dentro, tot, caso < 2 ? "" : "");
        printf("      no valen: %d por una vuelta sin cerrar, %d por una vuelta que no cuadra, %d por focales distintas, %d por visuales casi paralelas\n", porque[1], porque[2], porque[4], porque[5]);
        printf("      avisadas como mal situadas (visuales muy juntas o margen de mas de 0,6 m): %d de %d; las demas quedan a %.2f m de media\n", flojas, tot, nb ? sb / nb : 0);
        printf("      sin corregir que la camara no esta en el eje, %.2f m", tot ? s0 / tot : 0);
        if (caso < 2) printf("; reconocidas como rectangulo %d de %d (se apartan de el %.2f m de media); cuadradas, sus esquinas quedan a %.2f m", rect, validos, validos ? sr / validos : 0, nq ? sq / nq : 0);
        printf("\n");
        OK(validos >= hechos * 7 / 10, "caso %d: pocas medidas validas: %d de %d", caso, validos, hechos);
        OK(nb && sb / nb < (caso ? 0.40 : 0.12), "caso %d: las esquinas bien situadas quedan a %.2f m sin contar los pasos", caso, nb ? sb / nb : 0);
        OK(dentro * 100 >= tot * 80, "caso %d: el margen dicho se queda corto: %d de %d", caso, dentro, tot);
        if (caso < 2) OK(rect * 100 >= validos * 70, "caso %d: pocos reconocidos como rectangulo: %d de %d", caso, rect, validos);
    }
}
int main(void)
{
    t_cuentas(); t_salas();
    printf("test_obs_mira: %d comprobaciones, %d fallos\n", hechas, fallos);
    return fallos != 0;
}
