/* SOMA_451_PARTITURAS: el sintetizador (src/apps/sinte.c) en el anfitrion.
 *   - cada familia suena (ni silencio ni saturado) y se apaga al soltarla (o sola: piano, cuerda pulsada, bateria)
 *   - la afinacion: la4 = 440 Hz y la cuerda pulsada (Karplus-Strong) del la2 en 110 Hz (contando cruces por cero)
 *   - mas notas que voces: se roban, sin romperse; el volumen del canal y el pan
 *   - lo que cuesta: 16 voces durante 10 s
 *     cc ... tests/test_sinte_451.c src/apps/sinte.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>
#include "sinte.h"

static int fails, checks;
#define CK(c, ...) do { checks++; if (!(c)) { fails++; printf("FALLO (%d): ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static struct sinte S;
static int16_t buf[48000 * 2 * 4];
static int32_t pico(const int16_t *b, int n, int canal) { int32_t m = 0; for (int i = 0; i < n; i++) { int32_t v = b[2 * i + canal]; if (v < 0) v = -v; if (v > m) m = v; } return m; }
static double hz(const int16_t *b, int n)                               /* por autocorrelacion: el retardo que mas se parece */
{
    double mejor = -1e30; int lag = 0;
    for (int L = 30; L < 1200 && L < n / 2; L++) {
        double c = 0, e = 0; for (int i = 0; i + L < n; i++) { c += (double)b[2 * i] * b[2 * (i + L)]; e += (double)b[2 * (i + L)] * b[2 * (i + L)]; }
        if (e > 0) c /= e;
        if (c > mejor * 1.0001 + (mejor > 0 ? 0 : 0)) { mejor = c; lag = L; }
        if (mejor > 0.9 && c < mejor * 0.5) break;                     /* el primer pico bueno */
    }
    if (lag < 2) return 0;
    double y0 = 0, y1 = 0, y2 = 0;                                       /* interpolacion parabolica alrededor del pico */
    for (int i = 0; i + lag + 1 < n; i++) { y0 += (double)b[2 * i] * b[2 * (i + lag - 1)]; y1 += (double)b[2 * i] * b[2 * (i + lag)]; y2 += (double)b[2 * i] * b[2 * (i + lag + 1)]; }
    double d = (y0 - y2) / (2 * (y0 - 2 * y1 + y2));
    return 48000.0 / (lag + d);
}
int main(void)
{
    sn_init(&S, 48000);
    static const struct { int prog; const char *n; int suelta_sola; } F[] = {
        { 0, "piano", 1 }, { 11, "vibrafono", 1 }, { 19, "organo", 0 }, { 25, "guitarra", 1 }, { 33, "bajo", 1 }, { 48, "cuerdas", 0 },
        { 52, "coro", 0 }, { 56, "trompeta", 0 }, { 65, "saxo", 0 }, { 73, "flauta", 0 }, { 80, "sintetizador", 0 } };
    for (unsigned k = 0; k < sizeof F / sizeof F[0]; k++) {
        sn_init(&S, 48000);
        sn_evento(&S, 2, 0, F[k].prog, 0);
        sn_evento(&S, 1, 0, 60, 100); sn_evento(&S, 1, 0, 64, 100); sn_evento(&S, 1, 0, 67, 100);
        sn_mezcla(&S, buf, 24000);
        int32_t p1 = pico(buf, 24000, 0);
        sn_evento(&S, 0, 0, 60, 0); sn_evento(&S, 0, 0, 64, 0); sn_evento(&S, 0, 0, 67, 0);
        sn_mezcla(&S, buf, 48000 * 3);
        int vivas = sn_activas(&S); int32_t p2 = pico(buf + 2 * 48000 * 2, 48000, 0);
        printf("  %-13s pico %5d, tras soltar %5d, voces %d\n", F[k].n, p1, p2, vivas);
        CK(p1 > 3000 && p1 < 32000, "%s: suena (pico %d)", F[k].n, p1);
        CK(vivas == 0 && p2 < 200, "%s: se apaga al soltar (%d voces, %d)", F[k].n, vivas, p2);
    }
    /* afinacion */
    sn_init(&S, 48000); sn_evento(&S, 2, 0, 73, 0); sn_evento(&S, 1, 0, 69, 100); sn_mezcla(&S, buf, 48000);
    double f = hz(buf + 2 * 24000, 24000); CK(f > 437 && f < 443, "flauta: la4 en 440 Hz (%.1f)", f);
    sn_init(&S, 48000); sn_evento(&S, 2, 0, 25, 0); sn_evento(&S, 1, 0, 45, 110); sn_mezcla(&S, buf, 48000);
    f = hz(buf + 2 * 4800, 24000); CK(f > 108 && f < 112, "guitarra: la2 en 110 Hz (%.1f)", f);
    sn_init(&S, 48000); sn_evento(&S, 2, 0, 25, 0); sn_evento(&S, 1, 0, 76, 110); sn_mezcla(&S, buf, 48000);
    f = hz(buf + 2 * 2400, 12000); CK(f > 650 && f < 668, "guitarra: mi5 en 659 Hz (%.1f)", f);
    /* bateria: suenan y se acaban solas */
    sn_init(&S, 48000);
    int golpes[] = { 36, 38, 42, 46, 49, 51, 45, 39 };
    for (unsigned k = 0; k < 8; k++) sn_evento(&S, 1, 9, golpes[k], 110);
    sn_mezcla(&S, buf, 12000); int32_t pb = pico(buf, 12000, 0);
    sn_mezcla(&S, buf, 48000 * 4); sn_mezcla(&S, buf, 48000 * 2);
    CK(pb > 3000 && sn_activas(&S) == 0, "bateria: suena (%d) y se apaga sola (%d voces)", pb, sn_activas(&S));
    /* mas notas que voces */
    sn_init(&S, 48000); sn_evento(&S, 2, 0, 48, 0);
    for (int n = 30; n < 90; n++) sn_evento(&S, 1, 0, n, 90);
    sn_mezcla(&S, buf, 48000);
    CK(sn_activas(&S) == SN_VOCES && pico(buf, 48000, 0) < 32767, "60 notas a la vez: 32 voces, sin pasarse");
    for (int n = 30; n < 90; n++) sn_evento(&S, 0, 0, n, 0);
    sn_mezcla(&S, buf, 48000 * 2);
    CK(sn_activas(&S) == 0, "y se sueltan todas");
    /* volumen y pan */
    sn_init(&S, 48000); sn_evento(&S, 2, 1, 19, 0); sn_evento(&S, 4, 1, 0, 0); sn_evento(&S, 1, 1, 60, 100); sn_mezcla(&S, buf, 9600);
    CK(pico(buf, 9600, 0) > 2000 && pico(buf, 9600, 1) == 0, "pan a la izquierda: nada por la derecha");
    sn_init(&S, 48000); sn_evento(&S, 2, 1, 19, 0); sn_evento(&S, 3, 1, 20, 0); sn_evento(&S, 1, 1, 60, 100); sn_mezcla(&S, buf, 9600);
    int32_t bajo = pico(buf, 9600, 0);
    sn_init(&S, 48000); sn_evento(&S, 2, 1, 19, 0); sn_evento(&S, 1, 1, 60, 100); sn_mezcla(&S, buf, 9600);
    CK(bajo * 4 < pico(buf, 9600, 0), "volumen del canal 20: mucho mas bajo (%d frente a %d)", bajo, pico(buf, 9600, 0));
    /* lo que cuesta */
    sn_init(&S, 48000);
    for (int k = 0; k < 16; k++) { sn_evento(&S, 2, k % 8, (k * 13) % 96, 0); sn_evento(&S, 1, k % 8, 48 + k, 90); }
    clock_t t0 = clock(); for (int k = 0; k < 10; k++) sn_mezcla(&S, buf, 48000); double seg = (double)(clock() - t0) / CLOCKS_PER_SEC;
    printf("  16 voces, 10 s de sonido: %.0f ms de calculo\n", seg * 1000);
    CK(seg < 2.5, "16 voces en tiempo real holgado (%.2f s para 10 s)", seg);
    printf("%s: %d comprobaciones, %d fallos\n", fails ? "FALLO" : "OK", checks, fails);
    return fails != 0;
}
