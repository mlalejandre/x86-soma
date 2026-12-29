/* SOMA_1304_RUEDA: el movimiento de src/ui/rueda.h: llega justo, no se pasa, no da tirones y se para */
#include <stdio.h>
#include <stdlib.h>
#include "rueda.h"
static int mal, bien; static uint32_t sem = 7;
static uint32_t al(void) { sem ^= sem << 13; sem ^= sem >> 17; sem ^= sem << 5; return sem; }
static void di(int v, const char *q) { if (v) bien++; else { mal++; printf("MAL %s\n", q); } }
int main(void)
{
    struct rueda r = { 0 }; uint64_t t = 1000; int64_t s = 0; int32_t d, ant, max;
    /* una muesca: exacta, sin pasarse, arrancando despacio */
    rueda_gira(&r, RU_M, t); int n = 0; max = 0; int primero = -1, pasa = 0, atras = 0, tope = 0;
    while (rueda_viva(&r) && n < 200) { t += 16; d = rueda_avanza(&r, t); if (primero < 0) primero = d; s += d; n++; if (d > max) { max = d; tope = n; } if (s > RU_M) pasa = 1; if (d < 0) atras = 1; }
    di(s == RU_M, "una muesca mueve justo una muesca"); di(!pasa && !atras, "sin pasarse ni volver"); di(n * 16 >= 120 && n * 16 <= 330, "dura entre 12 y 33 centesimas"); di(primero < max && tope >= 2, "arranca suave: el primer cuadro no es el mayor"); di(max < RU_M * 25 / 100, "ningun cuadro se lleva mas de la cuarta parte");
    /* girando seguido, una muesca cada 50 ms: velocidad casi constante (antes, de 35 puntos a 5) */
    rueda_para(&r); int32_t mn = 1 << 30; max = 0; s = 0;
    for (int k = 0; k < 1600; k += 2) { t += 2; if (k % 50 == 0) rueda_gira(&r, RU_M, t); if (k % 16 == 0) { d = rueda_avanza(&r, t); s += d; if (k > 500) { if (d < mn) mn = d; if (d > max) max = d; } } }
    di(max * 10 < mn * 17, "girando seguido, sin pulsos"); while (rueda_viva(&r)) { t += 16; s += rueda_avanza(&r, t); } di(s == 32ll * RU_M, "y llegan las 32 muescas");
    /* al azar: siempre llega justo lo que ha entrado (sin cambiar de sentido) y se para */
    int malas = 0, vivas = 0;
    for (int c = 0; c < 3000; c++) {
        rueda_para(&r); s = 0; int64_t e = 0; const int sg = al() & 1 ? 1 : -1, dedo = al() & 1;
        for (int k = 0; k < 40; k++) { t += 1 + al() % 40; if (al() % 3 == 0) { const int64_t q = sg * (int64_t)(dedo ? 1 + al() % 40000 : RU_M * (1 + al() % 3)); if (dedo) rueda_dedo(&r, q, t); else rueda_gira(&r, q, t); e += q; } s += rueda_avanza(&r, t); if (rueda_viva(&r) && (s - e) * sg > 0) malas++; }
        int g = 0; while (rueda_viva(&r) && g++ < 2000) { t += 7 + al() % 20; s += rueda_avanza(&r, t); } vivas += g >= 2000; malas += llabs(s - e) > 1;
    }
    di(!malas, "tres mil recorridos al azar: justo lo que ha entrado"); di(!vivas, "y siempre se para");
    /* los dedos: 80 avisos por segundo en una pantalla a 60: sin temblor */
    rueda_para(&r); double sig = 0; mn = 1 << 30; max = 0;
    for (int k = 0; k < 1000; k++) { t++; if (k >= sig) { rueda_dedo(&r, 4000, t); sig += 12.5; } if (k % 16 == 0) { d = rueda_avanza(&r, t); if (k > 200) { if (d < mn) mn = d; if (d > max) max = d; } } }
    di(max * 100 < mn * 150, "dos dedos a velocidad constante: cuadros parecidos");
    /* se levantan en marcha: sigue y se va parando, cada vez mas despacio */
    rueda_suelta(&r, t); di(r.modo == RU_INERCIA, "al levantarlos en marcha, sigue"); s = 0; ant = 1 << 30; atras = 0; n = 0;
    while (rueda_viva(&r) && n < 400) { t += 16; d = rueda_avanza(&r, t); if (n > 0 && d > ant + 2 && rueda_viva(&r)) atras = 1; ant = d; s += d; n++; }
    di(!atras && n * 16 > 700 && n * 16 < 3500, "frena poco a poco"); di(s > 50000 && s < 200000, "y recorre lo que toca (320 por ms, 300 ms)");
    /* quietos antes de levantarse: no sigue. Un toque la para */
    rueda_para(&r); for (int k = 0; k < 10; k++) { t += 12; rueda_dedo(&r, 4000, t); (void)rueda_avanza(&r, t); } t += 80; (void)rueda_avanza(&r, t); rueda_suelta(&r, t); di(r.modo != RU_INERCIA, "parados antes de levantarse: no sigue");
    for (int k = 0; k < 10; k++) { t += 12; rueda_dedo(&r, 9000, t); } rueda_suelta(&r, t); rueda_para(&r); di(!rueda_viva(&r) && rueda_avanza(&r, t + 16) == 0, "tocar la para");
    /* cambiar de sentido: responde al momento */
    rueda_gira(&r, 5 * RU_M, t); for (int k = 0; k < 4; k++) { t += 16; (void)rueda_avanza(&r, t); } rueda_gira(&r, -RU_M, t); t += 16; di(rueda_avanza(&r, t) < 0, "al reves: en el siguiente cuadro ya va al reves");
    /* las teclas, en puntos */
    { int64_t f = 700 * 1024, v = 0; int g = 0; while (f && g < 100) { (void)rueda_muelle(&f, &v, 16); g++; } di(!f && g > 8 && g < 30, "una pagina con el teclado"); }
    printf("test_rueda_1304: %d bien, %d mal\n", bien, mal); return mal != 0;
}
