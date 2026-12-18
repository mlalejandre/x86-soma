/* SOMA_885_SIN_DESGARRO: la linea que esta barriendo la pantalla, leida de la grafica Intel (PIPEDSL), para volcar a la VRAM sin
 * desgarro. El framebuffer de la GOP no avisa del retrazado vertical: cuando el escritorio copiaba un cuadro nuevo mientras el panel
 * lo estaba mostrando, la parte de arriba salia del cuadro anterior y la de abajo del nuevo (en un desplazamiento, una franja que se
 * "despega"). Con fb_sincro activo (los emuladores, mientras se juega), fb_present espera a que el barrido no este dentro de las
 * lineas que va a copiar: copiar 1080 lineas cuesta unos pocos ms y el barrido tarda ~16 ms en recorrerlas, asi que la copia va
 * siempre por delante del barrido y el panel ensena el cuadro entero.
 *   - Solo con una grafica Intel en 00:02.0 (Gen9 en adelante: PIPEDSL bits 12:0) con una tuberia activa de la altura de la pantalla.
 *   - Se calibra al iniciar: lineas totales y tiempo por linea (dos vueltas del barrido, con el TSC). Si algo no cuadra, no se usa.
 *   - Nunca espera mas de un cuadro: si el barrido no sale (la grafica se apago), se copia igual y se cuenta.
 *   - soma.barrido=off lo desactiva. */
#include <stdint.h>
#include "pci.h"
#include "console.h"
#include "thread.h"
#include "arch.h"
#include "acpi_sys.h"
#include "bootfb.h"
#include "barrido.h"

extern uint64_t tsc_freq_mhz;

static volatile uint32_t *r60, *r70;            /* BAR0 + 0x60000 (PIPESRC) y BAR0 + 0x70000 (PIPEDSL, PIPECONF), 3 tuberias */
static struct barrido_info g;

#ifdef BARRIDO_PRUEBA
uint32_t barrido_prueba_linea(void);                    /* tests/test_barrido_885.c: un panel simulado con el reloj */
static inline uint32_t dsl(void) { (void)r70; return barrido_prueba_linea() & 0x1FFFu; }
#else
static inline uint32_t dsl(void) { return r70[(uint32_t)g.tuberia * 0x400u] & 0x1FFFu; }
#endif
static inline uint64_t tsc(void) { return arch_cycle_counter(); }

static int calibra(void)
{
    uint64_t t_us = tsc_freq_mhz ? tsc_freq_mhz : 1000, lim = tsc() + 60000ull * t_us;   /* como mucho 60 ms */
    uint32_t prev = dsl(), maxl = 0; int vueltas = 0; uint64_t t0 = 0, t1 = 0;
    while (tsc() < lim) {
        uint32_t l = dsl();
        if (l > maxl) maxl = l;
        if (l + 64 < prev) {                                    /* dio la vuelta */
            if (vueltas == 0) { t0 = tsc(); maxl = l; }
            else if (vueltas == 2) { t1 = tsc(); break; }
            vueltas++;
        }
        prev = l;
        __asm__ volatile ("pause");
    }
    if (!t1 || t1 <= t0) return -1;
    uint64_t cuadro_ns = (t1 - t0) * 1000ull / t_us / 2ull;     /* dos vueltas */
    if (cuadro_ns < 4000000ull || cuadro_ns > 34000000ull) return -1;   /* 30-240 Hz */
    if (maxl + 1 <= g.activas || maxl > 8191) return -1;
    g.totales = maxl + 1;
    g.cuadro_us = (uint32_t)(cuadro_ns / 1000ull);
    g.linea_ns = (uint32_t)(cuadro_ns / g.totales);
    return 0;
}

int barrido_init(uint32_t alto_pantalla)
{
    g.ok = 0; g.why = ""; g.esperas = g.vencidas = g.max_us = 0; g.esperado_us = 0;
    if (bootinfo_disabled("barrido")) { g.why = "desactivado (soma.barrido=off)"; return -1; }
    uint16_t ven = pci_vendor_id(0, 2, 0);
    uint32_t cls = pci_config_read32(0, 2, 0, 0x08) >> 16;
    if (ven != 0x8086 || (cls >> 8) != 0x03) { g.why = "no hay una grafica Intel en 00:02.0"; return -1; }
    if (!(pci_config_read32(0, 2, 0, 0x04) & 2)) { g.why = "la grafica no tiene la memoria activada"; return -1; }
    uint32_t lo = pci_config_read32(0, 2, 0, 0x10);
    if (lo & 1) { g.why = "BAR0 de la grafica no es de memoria"; return -1; }
    uint64_t bar = lo & ~0xFULL;
    if (((lo >> 1) & 3) == 2) bar |= (uint64_t)pci_config_read32(0, 2, 0, 0x14) << 32;
    if (!bar) { g.why = "BAR0 de la grafica sin asignar"; return -1; }
    r60 = (volatile uint32_t *)acpi_sys_map_mmio(bar + 0x60000u, 0x3000);
    r70 = (volatile uint32_t *)acpi_sys_map_mmio(bar + 0x70000u, 0x3000);
    if (!r60 || !r70) { g.why = "no se pudieron proyectar los registros de las tuberias"; return -1; }
    int elegida = -1, otra = -1;
    for (int p = 0; p < 3; p++) {
        uint32_t conf = r70[(uint32_t)p * 0x400u + 2u];            /* PIPECONF: bit 31 activa */
        if (!(conf >> 31)) continue;
        uint32_t src = r60[(uint32_t)p * 0x400u + 7u];             /* PIPESRC: 27:16 ancho-1, 11:0 alto-1 */
        uint32_t alto = (src & 0xFFFu) + 1u;
        if (otra < 0) otra = p;
        if (alto == alto_pantalla) { elegida = p; g.activas = alto; break; }
    }
    if (elegida < 0) {
        if (otra < 0) { g.why = "ninguna tuberia activa"; return -1; }
        elegida = otra; g.activas = (r60[(uint32_t)otra * 0x400u + 7u] & 0xFFFu) + 1u;
    }
    g.tuberia = elegida;
    if (calibra() != 0) { g.why = "el barrido no avanza como se espera (no se usa)"; return -1; }
    g.ok = 1; g.why = "PIPEDSL de la grafica Intel";
    kprint("Pantalla: barrido de la tuberia "); kputc((char)('A' + elegida)); kprint(", "); kprint_dec(g.activas); kprint(" de ");
    kprint_dec(g.totales); kprint(" lineas, "); kprint_dec(g.cuadro_us); kprint(" us por cuadro (volcado sin desgarro)\n");
    return 0;
}

const struct barrido_info *barrido_estado(void) { return &g; }
int barrido_linea(void) { return g.ok ? (int)dsl() : -1; }

/* espera a que el barrido no este en [y0, y1) (lineas de la pantalla). Devuelve los us esperados. */
uint32_t barrido_espera_fuera(int32_t y0, int32_t y1)
{
    if (!g.ok || y1 <= y0) return 0;
    if (y0 < 0) y0 = 0;
    if (y1 > (int32_t)g.activas) y1 = (int32_t)g.activas;
    uint64_t t_us = tsc_freq_mhz ? tsc_freq_mhz : 1000, t0 = tsc(), lim = t0 + (uint64_t)g.cuadro_us * 3u / 2u * t_us;
    for (;;) {
        uint32_t l = dsl();
        g.ultima_linea = l;
        if ((int32_t)l < y0 || (int32_t)l >= y1) break;
        uint64_t ahora = tsc();
        if (ahora > lim) { g.vencidas++; break; }               /* la grafica no barre: copiar igual */
        uint64_t falta_ns = (uint64_t)((uint32_t)y1 - l) * g.linea_ns;
        if (falta_ns > 2500000ull && arch_puede_ceder()) thread_sleep((uint32_t)(falta_ns / 1000000ull) - 1u);
        else __asm__ volatile ("pause");
    }
    uint32_t us = (uint32_t)((tsc() - t0) / t_us);
    g.esperas++; g.esperado_us += us; if (us > g.max_us) g.max_us = us;
    return us;
}
