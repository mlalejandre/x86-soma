/* SOMA_1268_MIDI: el sintetizador General MIDI: cada instrumento da su nota, ninguno se dispara ni se queda mudo, y nada de lo que llegue por el cable lo rompe */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define PCS_HZ 49716u
#include "pc_midi.h"
#include "pc_midi.inc"
static struct pc_midi G; static int fallos; static float X[PCS_HZ * 2];
#define OK(x, ...) do { if (!(x)) { printf("test_pc_midi_1268: FALLO linea %d: %s ", __LINE__, #x); printf(__VA_ARGS__); printf("\n"); fallos++; } } while (0)
static void da(int n, ...) { __builtin_va_list a; __builtin_va_start(a, n); while (n--) gm_byte(&G, (uint8_t)__builtin_va_arg(a, int)); __builtin_va_end(a); }
static double suena(int n) { double e = 0; for (int i = 0; i < n; i++) { int32_t o[2]; gm_par(&G, o); if (o[0] > 32767 || o[0] < -32768) abort(); X[i] = (float)(o[0] + o[1]); e += (double)X[i] * X[i]; } return sqrt(e / n); }
static double fuerza(int n, double f) { double a = 0, b = 0; for (int i = 0; i < n; i++) { double w = .5 - .5 * cos(2 * M_PI * i / n), p = 2 * M_PI * f * i / PCS_HZ; a += X[i] * w * cos(p); b += X[i] * w * sin(p); } return sqrt(a * a + b * b); }
int main(void)
{
    double r[128]; const char *gn = getenv("GANANCIAS");
    for (int p = 0; p < 128; p++) {                                          /* un la de 440 Hz con cada uno */
        gm_reinicia(&G); da(2, 0xC0, p); da(3, 0xB0, 91, 0); da(3, 0x90, 69, 100); r[p] = suena(PCS_HZ / 2);
        if (gn) { double u = 0, w = 0; int n = PCS_HZ / 10; for (int i = 0; i < (int)PCS_HZ / 2; i++) *(i < n ? &u : &w) += (double)X[i] * X[i]; r[p] = (sqrt(u / n) * 1.2 + sqrt(w / (4 * n))) / 2; }
        double m = 0, ot = 0; for (int k = 1; k <= 8; k++) { double v = fuerza(PCS_HZ / 2, 220.0 * k); if (v > m) m = v; } for (int k = 0; k < 8; k++) { double v = fuerza(PCS_HZ / 2, 220.0 * k + 113); if (v > ot) ot = v; }
        if (p < 112 && !gn) OK(m > ot * 4, "(programa %d: %.0f y %.0f)", p, m, ot);
        if (!gn) OK(r[p] > 350 && r[p] < 6000, "(programa %d: %.0f)", p, r[p]);
        da(3, 0x80, 69, 0); (void)suena(PCS_HZ * 2); (void)suena(PCS_HZ); if (p < 88) { double q = suena(PCS_HZ / 4); if (!gn) OK(q < 40, "(programa %d sigue sonando: %.0f)", p, q); }
    }
    if (getenv("TIMBRES")) for (int p = 0; p < 120; p += 1) { gm_reinicia(&G); da(2, 0xC0, p); da(3, 0xB0, 91, 0); da(3, 0x90, 57, 100); (void)suena(PCS_HZ / 5); (void)suena(PCS_HZ / 2); printf("%3d/%2d:", p, GM_P[p]); double m = 0; for (int k = 1; k <= 12; k++) { double v = fuerza(PCS_HZ / 2, 220 * k); if (v > m) m = v; } for (int k = 1; k <= 12; k++) printf(" %4.0f", 20 * log10(fuerza(PCS_HZ / 2, 220 * k) / m + 1e-4)); printf("\n"); }
    if (gn) { for (int b = 0; b < 72; b++) { double s = 0; int n = 0; for (int p = 0; p < 128; p++) if (GM_P[p] == b) { s += r[p]; n++; } double g = n ? GM_GAN[b] * 1900.0 / (s / n) : 64; printf("%d ", g > 330 ? 330 : (int)(g + .5)); } printf("\n"); return 0; }
    for (int n = 35; n <= 81; n++) { gm_reinicia(&G); da(3, 0xB9, 91, 0); da(3, 0x99, n, 110); double a = suena(PCS_HZ / 10); OK(a > 300 && a < 9000, "(bateria %d: %.0f)", n, a); (void)suena(PCS_HZ * 2); (void)suena(PCS_HZ * 2); a = suena(PCS_HZ / 10); OK(a < 60, "(bateria %d no acaba: %.0f)", n, a); }
    /* la rueda: dos semitonos, y doce si se pide; el pedal; y el volumen */
    gm_reinicia(&G); da(2, 0xC0, 73); da(3, 0x90, 69, 100); da(3, 0xE0, 127, 127); (void)suena(PCS_HZ / 4); (void)suena(PCS_HZ / 2); OK(fuerza(PCS_HZ / 2, 493.9) > 4 * fuerza(PCS_HZ / 2, 440), " ");
    da(9, 0xB0, 101, 0, 100, 0, 6, 12, 0xE0, 127); da(1, 127); (void)suena(PCS_HZ / 4); (void)suena(PCS_HZ / 2); OK(fuerza(PCS_HZ / 2, 880) > 4 * fuerza(PCS_HZ / 2, 493.9), " ");
    gm_reinicia(&G); da(2, 0xC0, 19); da(3, 0xB0, 64, 127); da(3, 0x90, 60, 100); da(3, 0x80, 60, 0); (void)suena(PCS_HZ); double a = suena(PCS_HZ / 4); da(3, 0xB0, 7, 50); (void)suena(PCS_HZ / 4); double b = suena(PCS_HZ / 4); OK(a > 500 && b < a / 3 && b > a / 6, "(%.0f %.0f)", a, b);
    da(3, 0xB0, 64, 0); (void)suena(PCS_HZ * 2); (void)suena(PCS_HZ * 2); OK(suena(PCS_HZ / 4) < 40, " ");
    /* estado corrido, reloj por medio, y el reinicio */
    gm_reinicia(&G); da(8, 0x90, 60, 100, 0xF8, 64, 100, 67, 100); int v = 0; for (int i = 0; i < GM_VOCES; i++) v += G.v[i].viva; OK(v == 3, "(%d)", v); da(6, 0xF0, 0x7E, 0x7F, 9, 1, 0xF7); v = 0; for (int i = 0; i < GM_VOCES; i++) v += G.v[i].viva; OK(v == 0, " ");
    da(11, 0xF0, 0x41, 0x10, 0x16, 0x12, 0x7F, 0, 0, 0, 1, 0xF7); OK(G.mt32 == 1, " ");
    /* todo a la vez no pasa del tope, y la basura tampoco */
    gm_reinicia(&G); for (int i = 0; i < 40; i++) da(3, 0x90 + (i & 15), 30 + i * 2, 127); a = suena(PCS_HZ); OK(a > 3000, " ");
    uint32_t x = 99; for (int i = 0; i < 400000; i++) { x ^= x << 13; x ^= x >> 17; x ^= x << 5; gm_byte(&G, (uint8_t)(x >> 8 & (x & 0x30000 ? 0x7F : 0xFF))); if (!(i & 15)) { int32_t o[2]; for (int k = 0; k < 40; k++) gm_par(&G, o); } }
    if (fallos) return 1;
    printf("test_pc_midi_1268: OK (128 instrumentos, 47 de percusion)\n"); return 0;
}
