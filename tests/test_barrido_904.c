/* SOMA_904_LEER_BARRIDO: prueba de anfitrion de la busqueda del barrido en barrido.c con registros simulados y reloj virtual (como el 903).
 * En el ThinkPad T480s el 903 dijo "ninguna tuberia activa": PIPECONF no marcaba ninguna. Se comprueba que:
 *   - sin grafica Intel, sin memoria activada, sin BAR0, con soma.barrido=off: se dice por que;
 *   - con PIPECONF activa y la altura de la pantalla: como siempre (885);
 *   - con PIPECONF a cero pero una linea que se mueve: se elige esa tuberia (A o B), con la altura de la pantalla, y se calibra;
 *   - con todo parado: no se usa, y el motivo trae las lineas que se vieron y la orden para ver mas;
 *   - barrido_reintenta: falla mientras todo esta parado y acierta en cuanto una linea se mueve;
 *   - barrido_diag: vuelca los registros tal como estan (hexadecimal) y lo que se vio moverse. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "barrido.h"

static int fallos, total;
#define CK(c, ...) do { total++; if (!(c)) { fallos++; printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

uint64_t tsc_freq_mhz = 1000;                           /* 1 tick = 1 ns */
static uint32_t r60[0x3000 / 4], r70[0x3000 / 4], r45[0x1000 / 4];
static int map_falla;
void *acpi_sys_map_mmio(uint64_t phys, uint64_t len)
{
    (void)len;
    if (map_falla) return 0;
    switch (phys & 0xFFFFF) { case 0x60000: return r60; case 0x70000: return r70; case 0x45000: return r45; default: return 0; }
}
static int off_barrido, hay_intel = 1, mem_on = 1; static uint32_t bar_lo = 0xE0000004u, bar_hi;
int bootinfo_disabled(const char *f) { (void)f; return off_barrido; }
uint16_t pci_vendor_id(uint8_t b, uint8_t s, uint8_t f) { (void)b; (void)s; (void)f; return hay_intel ? 0x8086 : 0x10EC; }
uint32_t pci_config_read32(uint8_t b, uint8_t s, uint8_t f, uint8_t off)
{
    (void)b; (void)s; (void)f;
    if (off == 0x00) return 0x59178086u;                /* UHD Graphics 620 */
    if (off == 0x08) return 0x03000000u;
    if (off == 0x04) return mem_on ? 7u : 5u;
    if (off == 0x10) return bar_lo;
    if (off == 0x14) return bar_hi;
    return 0;
}
void kprint(const char *s) { (void)s; }
void kputc(char c) { (void)c; }
void kprint_dec(uint32_t v) { (void)v; }

static uint64_t vt;                                     /* ns virtuales */
#define T 1125
#define ACT 1080
#define CUADRO_NS 16666667ull
void thread_sleep(uint32_t ms) { vt += (uint64_t)ms * 1000000ull; }
uint64_t barrido_prueba_tsc(void); uint64_t barrido_prueba_tsc(void) { vt += 100; return vt; }
static int mueve[3];                                    /* 1 = esa tuberia barre; si no, se queda en fija[] */
static uint32_t fija[3];
uint32_t barrido_prueba_linea_p(int p); uint32_t barrido_prueba_linea_p(int p)
{
    if (!mueve[p]) return fija[p];
    if (mueve[p] == 2) return 100u + (uint32_t)((vt / 1000u) & 3u);           /* un temblor de 3 lineas: no es un barrido */
    return (uint32_t)(((vt + (uint64_t)p * 3000000ull) % CUADRO_NS) * T / CUADRO_NS);
}

static void registros_ok(int p)                         /* PIPECONF activa y PIPESRC 1920x1080 en la tuberia p */
{
    r70[(uint32_t)p * 0x400u + 2u] = 0x80000000u; r60[(uint32_t)p * 0x400u + 7u] = (1919u << 16) | (ACT - 1u);
}
static void limpia(void)
{
    memset(r60, 0, sizeof r60); memset(r70, 0, sizeof r70); memset(r45, 0, sizeof r45);
    for (int i = 0; i < 3; i++) { mueve[i] = 0; fija[i] = 0; }
}

int main(void)
{
    setvbuf(stdout, 0, _IONBF, 0);
    const struct barrido_info *b = barrido_estado();
    static char d[1200];
    int r;

    /* ---- 1. por que no, sin tocar registros */
    hay_intel = 0; r = barrido_init(ACT);
    CK(r != 0 && strstr(b->why, "no hay una grafica Intel"), "sin Intel: %s", b->why);
    CK(barrido_diag(d, sizeof d) > 0 && strstr(d, "no hay una grafica Intel"), "diag sin Intel: %s", d);
    hay_intel = 1; off_barrido = 1; r = barrido_init(ACT);
    CK(r != 0 && strstr(b->why, "soma.barrido=off"), "apagado: %s", b->why);
    off_barrido = 0; mem_on = 0; r = barrido_init(ACT);
    CK(r != 0 && strstr(b->why, "memoria activada"), "sin memoria: %s", b->why);
    mem_on = 1; bar_lo = 0xE0000001u; r = barrido_init(ACT);
    CK(r != 0 && strstr(b->why, "no es de memoria"), "BAR0 de puertos: %s", b->why);
    bar_lo = 0x00000004u; r = barrido_init(ACT);
    CK(r != 0 && strstr(b->why, "sin asignar"), "BAR0 a cero: %s", b->why);
    bar_lo = 0xE0000004u; map_falla = 1; r = barrido_init(ACT);
    CK(r != 0 && strstr(b->why, "proyectar"), "sin proyectar: %s", b->why);
    map_falla = 0;

    /* ---- 2. lo de siempre: PIPECONF activa con la altura de la pantalla */
    limpia(); registros_ok(0); mueve[0] = 1;
    r = barrido_init(ACT);
    CK(r == 0 && b->ok && b->tuberia == 0 && b->activas == ACT && b->totales == T && !strstr(b->why, "movimiento"), "PIPECONF activa: r %d tuberia %d activas %u (%s)", r, b->tuberia, b->activas, b->why);
    CK(b->cuadro_us > 16500 && b->cuadro_us < 16800, "calibrado: %u us", b->cuadro_us);
    limpia(); registros_ok(1); mueve[1] = 1;
    r = barrido_init(ACT);
    CK(r == 0 && b->tuberia == 1, "la B marcada activa: tuberia %d", b->tuberia);

    /* ---- 3. el T480s: PIPECONF a cero en las tres; una linea se mueve */
    limpia(); mueve[0] = 1;
    r = barrido_init(ACT);
    CK(r == 0 && b->ok && b->tuberia == 0 && b->activas == ACT && b->totales == T && strstr(b->why, "movimiento"), "A por su movimiento: r %d tuberia %d activas %u (%s)", r, b->tuberia, b->activas, b->why);
    CK(b->cuadro_us > 16500 && b->cuadro_us < 16800 && b->linea_ns > 14000 && b->linea_ns < 15500, "calibrado: %u us, %u ns por linea", b->cuadro_us, b->linea_ns);
    limpia(); mueve[1] = 1;
    r = barrido_init(ACT);
    CK(r == 0 && b->tuberia == 1 && strstr(b->why, "movimiento"), "B por su movimiento: r %d tuberia %d", r, b->tuberia);
    limpia(); mueve[2] = 1; fija[0] = 77; fija[1] = 5000;                       /* las otras paradas, con valores raros: no cuentan */
    r = barrido_init(ACT);
    CK(r == 0 && b->tuberia == 2, "C por su movimiento: r %d tuberia %d", r, b->tuberia);
    CK(barrido_espera_fuera(0, ACT) < 40000 && b->esperas == 1, "y se puede esperar al barrido");

    /* ---- 4. todo parado: no se usa y se dice por que */
    limpia();
    r = barrido_init(ACT);
    CK(r != 0 && !b->ok && strstr(b->why, "ninguna tuberia activa y ninguna linea de barrido se mueve") && strstr(b->why, "A 0...0") && strstr(b->why, "pantalla barrido"), "parado: %s", b->why);
    limpia(); fija[0] = 300; fija[1] = 300;                                    /* constantes distintas de cero: tampoco */
    r = barrido_init(ACT);
    CK(r != 0 && strstr(b->why, "A 300...300"), "constante: %s", b->why);

    limpia(); mueve[0] = 2;                                                    /* una linea que solo tiembla: tampoco */
    r = barrido_init(ACT);
    CK(r != 0 && !b->ok, "un temblor de unas lineas no es un barrido");

    /* ---- 5. reintentar: falla parado, acierta cuando una linea se mueve, y ya en uso no vuelve a calibrar */
    limpia();
    CK(barrido_init(ACT) != 0 && barrido_reintenta() != 0 && !b->ok, "reintento con todo parado");
    mueve[0] = 1;
    CK(barrido_reintenta() == 0 && b->ok && b->tuberia == 0, "reintento cuando se mueve");
    { uint32_t c = b->cuadro_us; mueve[0] = 0; CK(barrido_reintenta() == 0 && b->cuadro_us == c, "ya en uso: no se vuelve a calibrar"); }
    mueve[0] = 1;

    /* ---- 6. el volcado de registros */
    limpia(); registros_ok(0); mueve[0] = 1; r70[2] = 0x80000000u | 0x40000000u; r60[3] = 0x04650464u; r70[0x180 / 4] = 0xC0000000u; r45[0x504 / 4] = 0x00000003u; r45[0x404 / 4] = 0xA0000000u;
    CK(barrido_init(ACT) == 0, "para el volcado");
    uint32_t n = barrido_diag(d, sizeof d);
    if (getenv("VER")) printf("%s", d);
    CK(n == strlen(d) && n > 300 && n < 1100, "tamano %u", n);
    CK(strstr(d, "grafica 8086:0x00005917, BAR0 0xe0000000, orden PCI 0x00000007"), "grafica y BAR0");
    CK(strstr(d, "DC_STATE_EN 0x00000003") && strstr(d, "CTL2 0xa0000000"), "energia de la pantalla");
    CK(strstr(d, "tuberia A: CONF 0xc0000000 SRC 0x077f0437") && strstr(d, "VTOTAL 0x04650464") && strstr(d, "PLANO1 0xc0000000"), "tuberia A");
    CK(strstr(d, "tuberia B: CONF 0x00000000") && strstr(d, "tuberia C: CONF 0x00000000"), "tuberias B y C");
    CK(strstr(d, "en 25 ms entre 0 y 11") || strstr(d, "en 25 ms entre 1 y 11") || strstr(d, "en 25 ms entre 2 y 11"), "lo que se vio moverse en la A");
    CK(strstr(d, "tuberia B: CONF 0x00000000 SRC 0x00000000 HTOTAL 0x00000000 VTOTAL 0x00000000 PLANO1 0x00000000 DSL 0x00000000, en 25 ms entre 0 y 0"), "la B quieta");
    CK(strstr(d, "estado: en uso, tuberia A, 166") && strstr(d, "1125 lineas"), "estado en uso");
    limpia();
    CK(barrido_init(ACT) != 0, "otra vez parado");
    barrido_diag(d, sizeof d);
    CK(strstr(d, "estado: sin usar: ninguna tuberia activa y ninguna linea de barrido se mueve"), "estado sin usar: %s", strstr(d, "estado:") ? strstr(d, "estado:") : "?");
    printf("%s  leer el barrido (904): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok ", total, fallos);
    return fallos ? 1 : 0;
}
