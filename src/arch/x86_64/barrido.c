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
#ifdef BARRIDO_PRUEBA
uint64_t barrido_prueba_tsc(void);                      /* SOMA_903: el contador tambien lo pone la prueba (reloj virtual) */
static inline uint64_t tsc(void) { return barrido_prueba_tsc(); }
#else
static inline uint64_t tsc(void) { return arch_cycle_counter(); }
#endif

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

/* ---------------------------------------------------------------- SOMA_903_MEDIR_VOLCADO
 * Lo que ve megadrive medir de cada volcado de la zona del juego. Un desgarro necesita que el barrido muestre unas filas de la zona
 * antes de que la copia las cambie y otras despues. Con la copia de arriba abajo a velocidad pareja (d us en copiar [y0, y1)) y el
 * barrido en la linea s al empezar:
 *   - s dentro de [y0, y1): las filas de y0 a s ya salieron con lo viejo y las de debajo saldran con lo nuevo: desgarro seguro.
 *   - s fuera: la copia va por delante mientras el barrido llegue a la fila y1 despues de acabarla, es decir, mientras
 *     d < (lineas de s a y1) * linea_ns. La diferencia es el margen (us); si es negativa, el barrido alcanza a la copia: desgarro.
 * Es un modelo: con la copia repartida entre nucleos no va pareja, pero si un nucleo tarda en despertar, d lo incluye. */
static struct barrido_medida gm;
static int32_t c_y0, c_y1; static uint64_t c_t0; static uint32_t c_l0; static int c_val;
static uint64_t u_t1; static uint32_t u_l1; static int u_val;           /* donde y cuando acabo la ultima copia */
static int m_hay;                                                      /* ya hay un margen (para el minimo) */
static uint64_t v_t; static uint32_t v_l; static int v_val;             /* ... y la de la ultimo cuadro nuevo del juego contado */

static uint64_t ticks_ns(uint64_t t) { return t * 1000ull / (tsc_freq_mhz ? tsc_freq_mhz : 1000); }

void barrido_copia_empieza(int32_t y0, int32_t y1)
{
    if (!g.ok || y1 <= y0) { c_val = 0; return; }
    if (y0 < 0) y0 = 0;
    if (y1 > (int32_t)g.activas) y1 = (int32_t)g.activas;
    c_y0 = y0; c_y1 = y1; c_t0 = tsc(); c_l0 = dsl(); c_val = 1;
    gm.copias++;
    if ((int32_t)c_l0 >= y0 && (int32_t)c_l0 < y1) gm.dentro_ini++;
    gm.ini_hist[(uint64_t)(c_l0 < g.totales ? c_l0 : g.totales - 1u) * MB_CUBOS / g.totales]++;
}

void barrido_copia_acaba(void)
{
    if (!g.ok || !c_val) return;
    c_val = 0;
    uint64_t t1 = tsc(); uint32_t l1 = dsl();
    uint64_t d_ns = ticks_ns(t1 - c_t0);
    uint32_t us = (uint32_t)(d_ns / 1000ull);
    gm.copia_us_suma += us; if (us > gm.copia_us_max) gm.copia_us_max = us;
    gm.filas_suma += (uint32_t)(c_y1 - c_y0);
    int64_t margen_ns;
    int dentro = (int32_t)c_l0 >= c_y0 && (int32_t)c_l0 < c_y1;
    if (dentro) margen_ns = -(int64_t)(c_l0 - (uint32_t)c_y0 + 1u) * (int64_t)g.linea_ns;
    else {
        uint32_t a = (int32_t)c_l0 < c_y1 ? (uint32_t)c_y1 - c_l0 : g.totales - c_l0 + (uint32_t)c_y1;   /* lineas hasta que el barrido llegue a y1 */
        margen_ns = (int64_t)a * (int64_t)g.linea_ns - (int64_t)d_ns;
    }
    int32_t m_us = (int32_t)(margen_ns / 1000);
    if (!m_hay || m_us < gm.margen_min_us) gm.margen_min_us = m_us;
    m_hay = 1;
    gm.margen_suma_us += m_us;
    if (margen_ns < 0) gm.desgarros++;
    u_t1 = t1; u_l1 = l1; u_val = 1;
}

/* cuantos retrazados del panel pasaron entre la copia de ayer y la de ahora: la diferencia de lineas dice cuanto, y los cuadros
 * enteros (k) salen del tiempo que sobra */
static uint32_t retrazos_entre(uint64_t dt_ns, uint32_t l_ant, uint32_t l_ahora)
{
    uint64_t cuadro_ns = (uint64_t)g.linea_ns * g.totales;
    uint32_t dl = (l_ahora + g.totales - l_ant) % g.totales;
    int64_t resto = (int64_t)dt_ns - (int64_t)dl * (int64_t)g.linea_ns;
    uint32_t k = resto <= 0 ? 0u : (uint32_t)(((uint64_t)resto + cuadro_ns / 2u) / cuadro_ns);
    return k + (l_ahora < l_ant ? 1u : 0u);
}

void barrido_cuadro_visto(void)
{
    if (!g.ok || !u_val) return;
    if (v_val) {
        uint64_t dt = ticks_ns(u_t1 - v_t);
        if (dt < 500000000ull) {                                 /* mas de medio segundo: una pausa, no un tiron */
            uint32_t r = retrazos_entre(dt, v_l, u_l1);
            gm.cuadros++;
            if (r == 0) gm.retr0++;
            else if (r == 1) gm.retr1++;
            else { gm.retr2++; gm.rep_extra += r - 1u; if (r - 1u > gm.rep_max) gm.rep_max = r - 1u; }
        }
    }
    v_t = u_t1; v_l = u_l1; v_val = 1;
}

void barrido_medida_cero(void)
{
    uint8_t *b = (uint8_t *)&gm;
    for (uint32_t i = 0; i < sizeof gm; i++) b[i] = 0;
    v_val = 0; c_val = 0; m_hay = 0;
}

void barrido_medida_lee(struct barrido_medida *o)
{
    *o = gm;
    o->hay = (uint32_t)g.ok; o->cuadro_us = g.cuadro_us; o->linea_ns = g.linea_ns; o->activas = g.activas; o->totales = g.totales; o->why = g.why;
}

const struct barrido_med_ops barrido_med_ops = { barrido_copia_empieza, barrido_copia_acaba, barrido_cuadro_visto, barrido_medida_cero, barrido_medida_lee };
