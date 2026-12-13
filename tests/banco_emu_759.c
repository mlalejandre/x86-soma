/* SOMA_759_BANCO_SNES: cuanto cuesta un cuadro de la Super Nintendo y cada modo de imagen (emu_filtro.c), medido en el anfitrion
 * con el codigo de verdad compilado como en el proceso de la partida (emusvc: -O2 -march=x86-64 -mgeneral-regs-only; ver la
 * regla banco-emu del Makefile). No es una prueba de si algo esta bien: da los numeros para decidir que arreglar y para comparar
 * antes y despues de cada cambio.
 *   build/tests/banco_emu_759 snes ROM [CUADROS]     ms por cuadro (mediana, p95, maximo), con y sin sacar el sonido
 *   build/tests/banco_emu_759 filtros ROM [VECES]     ms de cada modo de imagen a los tamanos de la ventana
 *   build/tests/banco_emu_759 comprueba ROM           que la ROM del banco hace lo que debe (lo usa make test)
 *   build/tests/banco_emu_759 perfil ROM [CUADROS]    solo emula (para valgrind --tool=callgrind: el reparto por funcion)
 * ROM: la de tests/snes_banco_759.py, o un juego. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "snes.h"
#include "emu_filtro.h"

static struct snes S;
static uint8_t rom[SNES_ROM_MAX + 512];
static int16_t audio[16384];
static struct ef_estado EF;
static uint32_t salida[EF_MAX_W * EF_MAX_H];

static double ahora_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
static int cmp(const void *a, const void *b) { double x = *(const double *)a, y = *(const double *)b; return x < y ? -1 : x > y; }
static void resumen(const char *que, double *t, int n)
{
    qsort(t, (size_t)n, sizeof *t, cmp);
    double s = 0; for (int i = 0; i < n; i++) s += t[i];
    int ancho = 0; for (const char *c = que; *c; c++) ancho += ((unsigned char)*c & 0xC0) != 0x80;   /* letras, no bytes (tildes) */
    printf("  %s%*s media %6.2f  mediana %6.2f  p95 %6.2f  max %6.2f ms\n", que, ancho < 34 ? 34 - ancho : 0, "", s / n, t[n / 2], t[n * 95 / 100], t[n - 1]);
}

static int carga(const char *ruta)
{
    FILE *f = fopen(ruta, "rb");
    if (!f) { printf("no esta %s\n", ruta); return -1; }
    uint32_t n = (uint32_t)fread(rom, 1, sizeof rom, f); fclose(f);
    if (snes_carga(&S, rom, n, -1)) { printf("%s: no es una ROM de Super Nintendo que se pueda jugar\n", ruta); return -1; }
    S.destino = S.pantalla;
    snes_pon_salida(&S, 48000);
    for (int i = 0; i < 120; i++) { snes_cuadro(&S); snes_saca(&S, audio, 8192); }     /* que arranque y suene */
    return 0;
}

static int voces_sonando(void)
{
    int n = 0;
    for (int v = 0; v < 8; v++) if (S.apu.v[v].env > 0) n++;
    return n;
}

static int comprueba(void)
{
    int fallos = 0;
#define CK(c, ...) do { if (!(c)) { fallos++; printf("FALLO: "); printf(__VA_ARGS__); printf("\n"); } } while (0)
    CK(!strncmp(S.titulo, "SOMA BANCO SNES", 15), "titulo '%s'", S.titulo);
    int n0 = S.wram[0x10];
    int pares = 0, pico = 0, voces = 8;
    for (int i = 0; i < 60; i++) {
        snes_cuadro(&S);
        int k = snes_saca(&S, audio, 8192); pares += k;
        for (int j = 0; j < k * 2; j++) { int a = abs(audio[j]); if (a > pico) pico = a; }
        int v = voces_sonando(); if (v < voces) voces = v;
    }
    CK((uint8_t)(S.wram[0x10] - n0) == 60, "60 NMI en 60 cuadros (la CPU no se para): %d", (uint8_t)(S.wram[0x10] - n0));
    CK(voces == 8, "las 8 voces suenan todo el rato: %d", voces);
    CK(pares > 47000 && pares < 49000 && pico > 1000, "sale sonido: %d marcos, pico %d", pares, pico);
    CK((S.apu.dsp[0x6C] & 0x20) == 0 && S.apu.dsp[0x4D] == 0xFF && S.apu.dsp[0x7D] == 4, "eco encendido en las 8 voces (FLG %02X EON %02X EDL %d)",
       S.apu.dsp[0x6C], S.apu.dsp[0x4D], S.apu.dsp[0x7D]);
    /* la imagen: llena de colores distintos y cambiando de un cuadro al siguiente */
    int w = snes_ancho(&S), h = snes_alto(&S);
    static uint32_t antes[SNES_ANCHO * 240];
    memcpy(antes, S.pantalla, sizeof antes);
    int distintos = 0; uint32_t vistos[64]; int nv = 0;
    for (int y = 0; y < h; y += 7) for (int x = 0; x < w; x += 5) {
        uint32_t c = S.pantalla[y * SNES_ANCHO + x]; int ya = 0;
        for (int k = 0; k < nv; k++) if (vistos[k] == c) ya = 1;
        if (!ya && nv < 64) vistos[nv++] = c;
    }
    snes_cuadro(&S); snes_saca(&S, audio, 8192);
    for (int i = 0; i < SNES_ANCHO * h; i++) distintos += S.pantalla[i] != antes[i];
    CK(w == 256 && h == 224, "256x224: %dx%d", w, h);
    CK(nv >= 40, "la imagen tiene muchos colores (planos y sprites): %d", nv);
    CK(distintos > w * h / 3, "la imagen se mueve de un cuadro a otro: %d puntos cambian", distintos);
    printf("banco_emu_759 comprueba: %s\n", fallos ? "FALLA" : "bien");
    return fallos ? 1 : 0;
}

static void banco_snes(int n)
{
    double *t = malloc(sizeof(double) * (size_t)n);
    printf("Super Nintendo, %d cuadros (presupuesto: 16,7 ms por cuadro a 60 Hz)\n", n);
    for (int conson = 1; conson >= 0; conson--) {
        snes_pon_salida(&S, conson ? 48000 : 0);
        for (int i = 0; i < n; i++) {
            double t0 = ahora_ms();
            snes_cuadro(&S); snes_saca(&S, audio, 8192);
            t[i] = ahora_ms() - t0;
        }
        resumen(conson ? "cuadro, sacando el sonido" : "cuadro, sin sacar el sonido", t, n);
    }
    free(t);
}

static void banco_filtros(int veces)
{
    static const int TAM[][2] = { { 768, 672 }, { 1024, 896 }, { 1280, 960 } };
    int w, h, st; const uint32_t *img;
    w = snes_ancho(&S); h = snes_alto(&S); st = SNES_ANCHO; img = S.pantalla;
    double *t = malloc(sizeof(double) * (size_t)veces);
    printf("modos de imagen sobre un cuadro de %dx%d, %d veces cada uno\n", w, h, veces);
    for (int k = 0; k < 3; k++) {
        int ow = TAM[k][0], oh = TAM[k][1];
        for (int m = 0; m < EF_N; m++) {
            ef_aplica(&EF, m, img, w, h, st, salida, ow, oh);                 /* las tablas, fuera de la medida */
            for (int i = 0; i < veces; i++) { double t0 = ahora_ms(); ef_aplica(&EF, m, img, w, h, st, salida, ow, oh); t[i] = ahora_ms() - t0; }
            char que[64]; snprintf(que, sizeof que, "%s a %dx%d", ef_nombre(m), ow, oh);
            resumen(que, t, veces);
        }
    }
    free(t);
}

int main(int argc, char **argv)
{
    if (argc < 3) { printf("uso: %s snes|filtros|comprueba|perfil ROM [N]\n", argv[0]); return 2; }
    if (carga(argv[2])) return 1;
    int n = argc > 3 ? atoi(argv[3]) : 0;
    if (!strcmp(argv[1], "comprueba")) return comprueba();
    if (!strcmp(argv[1], "snes")) { banco_snes(n > 0 ? n : 600); return 0; }
    if (!strcmp(argv[1], "filtros")) { banco_filtros(n > 0 ? n : 30); return 0; }
    if (!strcmp(argv[1], "perfil")) { for (int i = 0; i < (n > 0 ? n : 120); i++) { snes_cuadro(&S); snes_saca(&S, audio, 8192); } return 0; }
    printf("no se que es %s\n", argv[1]);
    return 2;
}
