/* SOMA_885_SIN_DESGARRO: prueba de anfitrion de barrido.c, con un panel simulado: barrido.c (compilado con BARRIDO_PRUEBA) lee la
 * linea de barrido_prueba_linea, que la calcula con el reloj (1080 activas de 1125, 60 Hz). Sin hilos: el resultado no depende de
 * como reparta la CPU el anfitrion (las pruebas rapidas corren varias a la vez). Se comprueba la calibracion, que la espera nunca
 * decide salir con el barrido dentro de las lineas pedidas (ultima_linea: lo que vio al decidir), lo que tarda, la pantalla entera
 * (al retrazado) y que con el panel parado no se cuelga. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>
#include <unistd.h>
#include "barrido.h"

static int fallos, total;
#define CK(c, ...) do { total++; if (!(c)) { fallos++; printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* lo que barrido.c usa del nucleo */
uint64_t tsc_freq_mhz;
static uint32_t r60[0x3000 / 4], r70[0x3000 / 4];
void *acpi_sys_map_mmio(uint64_t phys, uint64_t len) { (void)len; return (phys & 0xFFFFF) == 0x60000 ? (void *)r60 : (phys & 0xFFFFF) == 0x70000 ? (void *)r70 : 0; }
int bootinfo_disabled(const char *f) { (void)f; return 0; }
uint16_t pci_vendor_id(uint8_t b, uint8_t s, uint8_t f) { (void)b; (void)s; (void)f; return 0x8086; }
uint32_t pci_config_read32(uint8_t b, uint8_t s, uint8_t f, uint8_t off)
{
    (void)b; (void)s; (void)f;
    if (off == 0x08) return 0x03000000u;                 /* clase 03 (pantalla) */
    if (off == 0x04) return 7u;                          /* memoria activada */
    if (off == 0x10) return 0xE0000004u;                 /* BAR0 de 64 bits */
    return 0;
}
void kprint(const char *s) { (void)s; }
void kputc(char c) { (void)c; }
void kprint_dec(uint32_t v) { (void)v; }
void thread_sleep(uint32_t ms) { usleep(ms * 1000u); }

static double ahora_ns(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e9 + t.tv_nsec; }
static const double CUADRO_NS = 1e9 / 60.0; static const int TOTALES = 1125;
static double t0; static int parado; static uint32_t linea_parada;
uint64_t barrido_prueba_tsc(void);
uint64_t barrido_prueba_tsc(void) { return __builtin_ia32_rdtsc(); }   /* SOMA_903: el contador, ahora tambien de la prueba */
uint32_t barrido_prueba_linea_p(int p);
uint32_t barrido_prueba_linea(void);
uint32_t barrido_prueba_linea(void)
{
    if (parado) return linea_parada;
    double f = (ahora_ns() - t0) / CUADRO_NS; f -= (long)f;
    return (uint32_t)(f * TOTALES);
}

uint32_t barrido_prueba_linea_p(int p) { (void)p; return barrido_prueba_linea(); }   /* SOMA_904: una linea por tuberia; aqui todas iguales */

int main(void)
{
    setvbuf(stdout, 0, _IONBF, 0);
    { uint64_t c0 = __builtin_ia32_rdtsc(); double n0 = ahora_ns(); usleep(200000); tsc_freq_mhz = (uint64_t)((__builtin_ia32_rdtsc() - c0) * 1000.0 / (ahora_ns() - n0)); }
    r70[2] = 0x80000000u;                                 /* PIPECONF A: activa */
    r60[7] = (1919u << 16) | 1079u;                       /* PIPESRC A: 1920x1080 */
    t0 = ahora_ns();
    /* la calibracion: con el anfitrion cargado un intento puede salir torcido (el hilo pierde la CPU a mitad); hasta 30 */
    int ok = 0; const struct barrido_info *b = barrido_estado();
    for (int k = 0; k < 30 && !ok; k++)
        ok = barrido_init(1080) == 0 && b->totales >= 1100 && b->totales <= (uint32_t)TOTALES && b->cuadro_us > 16000 && b->cuadro_us < 17400;
    CK(ok, "se calibra: %s (%u lineas, %u us)", b->why, b->totales, b->cuadro_us);
    CK(b->tuberia == 0 && b->activas == 1080, "la tuberia A, 1080 lineas activas");
    if (!ok) { printf("MAL  barrido (885): %d comprobaciones, %d fallos\n", total, fallos); return 1; }
    int dentro = 0, largas = 0; uint32_t peor = 0;
    for (int i = 0; i < 300; i++) {
        int32_t y0 = (int32_t)((i * 97) % 900), y1 = y0 + 60 + (i * 31) % 400; if (y1 > 1080) y1 = 1080;   /* (las visibles) */
        usleep((useconds_t)((i * 1337) % 9000));
        uint32_t v0 = b->vencidas;
        uint32_t us = barrido_espera_fuera(y0, y1);
        uint32_t l = b->ultima_linea;
        if (b->vencidas == v0 && (int32_t)l >= y0 && (int32_t)l < y1) { dentro++; if (getenv("VER")) printf("  dentro: y0 %d y1 %d linea %u\n", y0, y1, l); }
        if (us > 17500) largas++;                          /* (con el anfitrion cargado, alguna; no la mayoria) */
        if (us > peor) peor = us;
    }
    CK(dentro == 0, "%d veces decidio salir con el barrido dentro", dentro);
    CK(largas <= 15, "%d esperas de mas de un cuadro (la peor %u us)", largas, peor);
    { uint32_t v0 = b->vencidas; barrido_espera_fuera(0, 1080);   /* (vencida: el hilo perdio la CPU; no cuenta) */
      CK(b->ultima_linea >= 1080 || b->vencidas != v0, "la pantalla entera: al retrazado (%u)", b->ultima_linea); }
    /* panel parado dentro de la zona: vuelve igual, en ~1,5 cuadros (vencida) */
    uint32_t v0 = b->vencidas; parado = 1; linea_parada = 500;
    double t = ahora_ns(); barrido_espera_fuera(400, 600); t = (ahora_ns() - t) / 1000.0;
    CK(b->vencidas == v0 + 1 && t >= 20000 && t < 2000000, "con el panel parado no se cuelga (%.0f us, vencidas %u)", t, b->vencidas - v0);
    printf("%s  barrido (885): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok ", total, fallos);
    return fallos ? 1 : 0;
}
