/* SOMA_905_ATAR_RETRAZADO: prueba de anfitrion de la consola atada al retrazado, con el panel simulado y reloj virtual (como el 903):
 *   - barrido_espera_cruce: vuelve justo despues de que el barrido pase por la linea pedida, desde cualquier sitio, en menos de un
 *     cuadro; con el panel parado no se cuelga;
 *   - er_atable: Mega Drive y NES en un panel de 60 Hz si; PAL, WonderSwan o un panel de 75 Hz no;
 *   - el camino entero simulado (el hilo emula y filtra de 2 a 15 ms; el escritorio espera a que el barrido salga de la imagen,
 *     copia y cuenta): atado, todos los cuadros a un retrazado cada uno; por reloj (59,92 Hz) y con el mismo trabajo, no. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "barrido.h"
#include "emu_ritmo.h"

static int fallos, total;
#define CK(c, ...) do { total++; if (!(c)) { fallos++; printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

uint64_t tsc_freq_mhz = 1000;
static uint32_t r60[0x3000 / 4], r70[0x3000 / 4], r45[0x1000 / 4];
void *acpi_sys_map_mmio(uint64_t phys, uint64_t len) { (void)len; switch (phys & 0xFFFFF) { case 0x60000: return r60; case 0x70000: return r70; case 0x45000: return r45; default: return 0; } }
int bootinfo_disabled(const char *f) { (void)f; return 0; }
uint16_t pci_vendor_id(uint8_t b, uint8_t s, uint8_t f) { (void)b; (void)s; (void)f; return 0x8086; }
uint32_t pci_config_read32(uint8_t b, uint8_t s, uint8_t f, uint8_t off) { (void)b; (void)s; (void)f; return off == 0x08 ? 0x03000000u : off == 0x04 ? 7u : off == 0x10 ? 0xE0000004u : 0; }
void kprint(const char *s) { (void)s; }
void kputc(char c) { (void)c; }
void kprint_dec(uint32_t v) { (void)v; }

static uint64_t vt;
#define T 1112
#define ACT 1080
#define CUADRO_NS 16662000ull                         /* el T480s: 60,02 Hz y 1112 lineas */
static int parado; static uint32_t linea_parada;
static int g_durmiendo; static int *durmio_p;
void thread_sleep(uint32_t ms) { vt += (uint64_t)ms * 1000000ull; g_durmiendo = 1; if (durmio_p) *durmio_p = 1; }
static uint64_t girado, t_ant; static int durmio;    /* SOMA_1618: lo que se pasa girando (entre dos miradas al reloj sin haber dormido) */
uint64_t barrido_prueba_tsc(void); uint64_t barrido_prueba_tsc(void) { vt += 100; if (!durmio && vt - t_ant < 2000) girado += vt - t_ant; durmio = 0; t_ant = vt; return vt; }
static uint32_t linea(void) { return parado ? linea_parada : (uint32_t)((vt % CUADRO_NS) * T / CUADRO_NS); }
uint32_t barrido_prueba_linea_p(int p); uint32_t barrido_prueba_linea_p(int p) { return p == 0 ? linea() : 0; }

static uint32_t azar = 12345;
static uint32_t aleat(uint32_t n) { azar = azar * 1103515245u + 12345u; return (azar >> 8) % n; }

/* el camino de un cuadro listo a tiempo vt: el escritorio lo copia cuando el barrido sale de la imagen [y0, y1) */
static void escritorio(int32_t y0, int32_t y1)
{
    vt += 300000;                                        /* despertar y pintar la imagen en la ventana */
    barrido_espera_fuera(y0, y1);
    barrido_copia_empieza(y0, y1);
    vt += 300000;                                        /* la copia */
    barrido_copia_acaba();
    barrido_cuadro_visto();
}

int main(void)
{
    setvbuf(stdout, 0, _IONBF, 0);
    r60[7] = (1919u << 16) | (ACT - 1u);
    CK(barrido_init(ACT) == 0, "se calibra: %s", barrido_estado()->why);
    const struct barrido_info *b = barrido_estado();
    CK(b->totales == T && barrido_panel_us() > 16500 && barrido_panel_us() < 16800, "panel %u lineas, %u us", b->totales, barrido_panel_us());
    CK(barrido_med_ops.cruce == barrido_espera_cruce && barrido_med_ops.panel_us == barrido_panel_us, "las operaciones nuevas");

    /* ---- 1. el cruce, desde 200 sitios distintos y a lineas distintas */
    int malos = 0, largos = 0;
    for (int i = 0; i < 200; i++) {
        vt += aleat(20000000);
        int32_t L = (int32_t)aleat(T);
        uint32_t us = barrido_espera_cruce(L);
        uint32_t l = linea(), d = (l + T - (uint32_t)L) % T;
        if (d > 3) { malos++; if (getenv("VER")) printf("  L %d linea %u\n", L, l); }   /* justo pasada (unas lineas como mucho) */
        if (us > 16800) largos++;
    }
    CK(malos == 0, "%d cruces no vuelven justo despues de la linea", malos);
    CK(largos == 0, "%d esperas de mas de un cuadro", largos);
    { uint32_t v0 = b->vencidas; parado = 1; linea_parada = 300; uint64_t t0 = vt; barrido_espera_cruce(500); parado = 0;
      CK(b->vencidas == v0 + 1 && vt - t0 < 30000000ull, "panel parado: vuelve (%llu us)", (unsigned long long)((vt - t0) / 1000)); }

    /* ---- 2. cuando se ata */
    CK(er_atable(16689, 16662) && er_atable(16639, 16662), "Mega Drive (59,92 Hz) y NES (60,10 Hz) en un panel de 60,02");
    CK(!er_atable(19968, 16662) && !er_atable(13245, 16662) && !er_atable(16689, 13333), "PAL, WonderSwan, panel de 75 Hz: no");
    CK(!er_atable(0, 16662) && !er_atable(16689, 0), "sin datos: no");

    /* ---- 3. el camino entero: atado */
    int32_t y0 = 120, y1 = 1027;                         /* la imagen maximizada: 907 filas, como en la medida del T480s */
    barrido_medida_cero();
    for (int i = 0; i < 1200; i++) {
        barrido_espera_cruce(y0);
        vt += 2000000ull + aleat(13000000);               /* emular y filtrar: de 2 a 15 ms */
        escritorio(y0, y1);
    }
    struct barrido_medida m; barrido_medida_lee(&m);
    if (getenv("VER")) printf("  atado: %u cuadros, %u bien, %u repetidos, %u perdidos, %u desgarros\n", m.cuadros, m.retr1, m.retr2, m.retr0, m.desgarros);
    CK(m.cuadros == 1199 && m.retr1 == m.cuadros && m.desgarros == 0, "atado: %u de %u a un retrazado (repetidos %u, perdidos %u), %u desgarros", m.retr1, m.cuadros, m.retr2, m.retr0, m.desgarros);

    /* ---- 4. por reloj, a 59,92 Hz, con el mismo trabajo */
    barrido_medida_cero();
    uint64_t sig = vt;
    for (int i = 0; i < 1200; i++) {
        if (vt < sig) vt = sig;
        sig += 16689000ull;
        vt += 2000000ull + aleat(13000000);
        escritorio(y0, y1);
    }
    barrido_medida_lee(&m);
    if (getenv("VER")) printf("  reloj: %u cuadros, %u bien, %u repetidos, %u perdidos\n", m.cuadros, m.retr1, m.retr2, m.retr0);
    CK(m.retr2 + m.retr0 > 20, "por reloj se repiten o se pierden (%u y %u)", m.retr2, m.retr0);

    /* ---- 5. SOMA_1618_SIN_GIRAR: el cambio lo hace la grafica al empezar el retrazado. El hilo casi no gira, y cada cuadro del panel sigue
     * ensenando un cuadro nuevo del juego */
    durmio_p = &durmio;
    uint64_t gira[2] = { 0, 0 }; int saltos = 0;
    for (int h = 0; h < 2; h++) {
        barrido_med_ops.holgado(h); girado = 0; uint64_t ult = 0;
        for (int i = 0; i < 1200; i++) {
            barrido_espera_cruce(y0);
            if (h) { const uint32_t l = linea(); if (l < ACT && l > 130) saltos++; }   /* como mucho 2 ms despues de empezar el retrazado */
            vt += 2000000ull + aleat(12000000) + 600000ull;      /* emular, despertar y copiar en la que no se ve */
            const uint64_t visto = (vt + (T - ACT) * (CUADRO_NS / T)) / CUADRO_NS;   /* el retrazado en el que se ensena */
            if (h && i > 1 && visto != ult + 1) saltos++;
            ult = visto;
        }
        gira[h] = girado / 1200;
    }
    barrido_med_ops.holgado(0); durmio_p = 0;
    if (getenv("VER")) printf("  girando por cuadro: %llu us antes, %llu us ahora; %d saltos\n", (unsigned long long)gira[0] / 1000, (unsigned long long)gira[1] / 1000, saltos);
    CK(gira[0] > 800000 && gira[1] < 50000, "girando por cuadro: %llu us y %llu us", (unsigned long long)gira[0] / 1000, (unsigned long long)gira[1] / 1000);
    CK(saltos == 0, "%d cuadros repetidos, perdidos o tarde", saltos);

    printf("%s  atar al retrazado (905): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok ", total, fallos);
    return fallos ? 1 : 0;
}
