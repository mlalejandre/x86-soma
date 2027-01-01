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
uint32_t barrido_prueba_linea_p(int tuberia);           /* tests/test_barrido_885.c y 904: un panel simulado con el reloj (una linea por tuberia) */
static inline uint32_t dsl_p(int p) { return barrido_prueba_linea_p(p) & 0x1FFFu; }
#else
static inline uint32_t dsl_p(int p) { return r70[(uint32_t)p * 0x400u] & 0x1FFFu; }
#endif
static inline uint32_t dsl(void) { return dsl_p(g.tuberia); }
#ifdef BARRIDO_PRUEBA
#define arch_puede_ceder() 1                              /* SOMA_1618: en la prueba tambien se duerme (thread_sleep adelanta el reloj) */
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

/* ---------------------------------------------------------------- SOMA_904_LEER_BARRIDO
 * En el ThinkPad T480s el 903 dijo "ninguna tuberia activa": las tres tuberias salian sin el bit de activa en PIPECONF y el barrido del
 * 885 nunca se uso. Ahora (1) se vuelve a mirar al empezar a jugar, por si al arrancar la grafica aun no estaba como luego; (2) si
 * PIPECONF no marca ninguna activa, se mira cual de las tres lineas PIPEDSL se mueve (una tuberia encendida barre sola); y (3) la
 * orden `pantalla barrido` vuelca los registros tal como estan para saber que pasa de verdad. */
static volatile uint32_t *r45;                  /* BAR0 + 0x45000: DC_STATE_EN (0x45504) y los pozos de energia de la pantalla (0x45400, 0x45404) */
static uint32_t g_alto, g_vid, g_orden_pci; static uint64_t g_bar;
static char why_buf[200];
static uint32_t g_dsl_mn[3], g_dsl_mx[3];       /* lo que se vio moverse en la ultima busqueda */

static void ps(char *o, uint32_t cap, uint32_t *p, const char *t) { while (*t && *p + 1u < cap) o[(*p)++] = *t++; if (cap) o[*p < cap ? *p : cap - 1u] = 0; }
static void pd(char *o, uint32_t cap, uint32_t *p, uint64_t v)
{
    char t[24]; int n = 0; do { t[n++] = (char)('0' + v % 10u); v /= 10u; } while (v);
    while (n && *p + 1u < cap) o[(*p)++] = t[--n];
    if (cap) o[*p < cap ? *p : cap - 1u] = 0;
}
static void ph(char *o, uint32_t cap, uint32_t *p, uint64_t v)
{
    ps(o, cap, p, "0x");
    int n = v > 0xFFFFFFFFull ? 16 : 8;
    for (int i = n - 1; i >= 0 && *p + 1u < cap; i--) o[(*p)++] = "0123456789abcdef"[(v >> (i * 4)) & 15u];
    if (cap) o[*p < cap ? *p : cap - 1u] = 0;
}

static int mapea(void)
{
    if (r60 && r70) return 0;
    if (bootinfo_disabled("barrido")) { g.why = "desactivado (soma.barrido=off)"; return -1; }
    uint16_t ven = pci_vendor_id(0, 2, 0);
    uint32_t cls = pci_config_read32(0, 2, 0, 0x08) >> 16;
    if (ven != 0x8086 || (cls >> 8) != 0x03) { g.why = "no hay una grafica Intel en 00:02.0"; return -1; }
    g_orden_pci = pci_config_read32(0, 2, 0, 0x04);
    g_vid = pci_config_read32(0, 2, 0, 0x00) >> 16;
    if (!(g_orden_pci & 2)) { g.why = "la grafica no tiene la memoria activada"; return -1; }
    uint32_t lo = pci_config_read32(0, 2, 0, 0x10);
    if (lo & 1) { g.why = "BAR0 de la grafica no es de memoria"; return -1; }
    uint64_t bar = lo & ~0xFULL;
    if (((lo >> 1) & 3) == 2) bar |= (uint64_t)pci_config_read32(0, 2, 0, 0x14) << 32;
    if (!bar) { g.why = "BAR0 de la grafica sin asignar"; return -1; }
    g_bar = bar;
    volatile uint32_t *a = (volatile uint32_t *)acpi_sys_map_mmio(bar + 0x60000u, 0x3000);
    volatile uint32_t *b = (volatile uint32_t *)acpi_sys_map_mmio(bar + 0x70000u, 0x3000);
    r45 = (volatile uint32_t *)acpi_sys_map_mmio(bar + 0x45000u, 0x1000);
    if (!a || !b) { g.why = "no se pudieron proyectar los registros de las tuberias"; return -1; }
    r60 = a; r70 = b;
    return 0;
}

/* mira las tres lineas durante ms milisegundos: minimo y maximo de cada una */
static void muestrea(uint32_t ms)
{
    uint64_t t_us = tsc_freq_mhz ? tsc_freq_mhz : 1000, lim = tsc() + (uint64_t)ms * 1000u * t_us;
    for (int i = 0; i < 3; i++) { g_dsl_mn[i] = 0xFFFFFFFFu; g_dsl_mx[i] = 0; }
    do {
        for (int i = 0; i < 3; i++) { uint32_t l = dsl_p(i); if (l < g_dsl_mn[i]) g_dsl_mn[i] = l; if (l > g_dsl_mx[i]) g_dsl_mx[i] = l; }
        __asm__ volatile ("pause");
    } while (tsc() < lim);
}

static void why_rangos(const char *pre)
{
    uint32_t p = 0;
    ps(why_buf, sizeof why_buf, &p, pre);
    for (int i = 0; i < 3; i++) {
        ps(why_buf, sizeof why_buf, &p, i == 0 ? " (lineas vistas A " : i == 1 ? ", B " : ", C ");
        pd(why_buf, sizeof why_buf, &p, g_dsl_mn[i] == 0xFFFFFFFFu ? 0 : g_dsl_mn[i]); ps(why_buf, sizeof why_buf, &p, "..."); pd(why_buf, sizeof why_buf, &p, g_dsl_mx[i]);
    }
    ps(why_buf, sizeof why_buf, &p, "; orden: pantalla barrido)");
    g.why = why_buf;
}

int barrido_init(uint32_t alto_pantalla)
{
    g.ok = 0; g.why = ""; g.esperas = g.vencidas = g.max_us = 0; g.esperado_us = 0;
    g_alto = alto_pantalla;
    if (mapea() != 0) return -1;
    int elegida = -1, otra = -1, por_mov = 0;
    for (int p = 0; p < 3; p++) {
        uint32_t conf = r70[(uint32_t)p * 0x400u + 2u];            /* PIPECONF: bit 31 activa */
        if (!(conf >> 31)) continue;
        uint32_t src = r60[(uint32_t)p * 0x400u + 7u];             /* PIPESRC: 27:16 ancho-1, 11:0 alto-1 */
        uint32_t alto = (src & 0xFFFu) + 1u;
        if (otra < 0) otra = p;
        if (alto == alto_pantalla) { elegida = p; g.activas = alto; break; }
    }
    if (elegida < 0) {
        if (otra >= 0) { elegida = otra; g.activas = (r60[(uint32_t)otra * 0x400u + 7u] & 0xFFFu) + 1u; }
        else {                                                      /* PIPECONF no marca ninguna: la que tenga el barrido en marcha */
            muestrea(25);
            uint32_t mejor = 0;
            for (int p = 0; p < 3; p++) { uint32_t r = g_dsl_mx[p] - g_dsl_mn[p]; if (g_dsl_mx[p] >= g_dsl_mn[p] && r >= 200u && r > mejor) { mejor = r; elegida = p; } }
            if (elegida < 0) { why_rangos("ninguna tuberia activa y ninguna linea de barrido se mueve"); return -1; }
            g.activas = alto_pantalla; por_mov = 1;                 /* PIPESRC tampoco es de fiar: la altura de la pantalla */
        }
    }
    g.tuberia = elegida;
    if (calibra() != 0) { why_rangos("el barrido no avanza como se espera (no se usa)"); return -1; }
    g.ok = 1; g.why = por_mov ? "PIPEDSL de la grafica Intel (la tuberia se eligio por su movimiento: PIPECONF no marca ninguna activa)" : "PIPEDSL de la grafica Intel";
    kprint("Pantalla: barrido de la tuberia "); kputc((char)('A' + elegida)); kprint(", "); kprint_dec(g.activas); kprint(" de ");
    kprint_dec(g.totales); kprint(" lineas, "); kprint_dec(g.cuadro_us); kprint(" us por cuadro (volcado sin desgarro)\n");
    return 0;
}

/* volver a probar (al empezar a jugar, o con `pantalla barrido reintenta`): a lo mejor la grafica ya esta como hace falta */
int barrido_reintenta(void)
{
    if (g.ok) return 0;
    return barrido_init(g_alto);
}

/* los registros tal como estan ahora, en texto, para `pantalla barrido` */
uint32_t barrido_diag(char *o, uint32_t cap)
{
    uint32_t p = 0;
    if (cap) o[0] = 0;
    if (mapea() != 0) { ps(o, cap, &p, "barrido: "); ps(o, cap, &p, g.why); ps(o, cap, &p, "\n"); return p; }
    ps(o, cap, &p, "barrido: grafica 8086:"); ph(o, cap, &p, g_vid); ps(o, cap, &p, ", BAR0 "); ph(o, cap, &p, g_bar); ps(o, cap, &p, ", orden PCI "); ph(o, cap, &p, g_orden_pci);
    ps(o, cap, &p, "\n  energia de la pantalla: DC_STATE_EN "); ph(o, cap, &p, r45 ? r45[0x504 / 4] : 0); ps(o, cap, &p, ", pozos CTL1 "); ph(o, cap, &p, r45 ? r45[0x400 / 4] : 0);
    ps(o, cap, &p, " CTL2 "); ph(o, cap, &p, r45 ? r45[0x404 / 4] : 0); ps(o, cap, &p, "\n");
    muestrea(25);
    for (int i = 0; i < 3; i++) {
        ps(o, cap, &p, "  tuberia "); ps(o, cap, &p, i == 0 ? "A" : i == 1 ? "B" : "C");
        ps(o, cap, &p, ": CONF "); ph(o, cap, &p, r70[(uint32_t)i * 0x400u + 2u]); ps(o, cap, &p, " SRC "); ph(o, cap, &p, r60[(uint32_t)i * 0x400u + 7u]);
        ps(o, cap, &p, " HTOTAL "); ph(o, cap, &p, r60[(uint32_t)i * 0x400u]); ps(o, cap, &p, " VTOTAL "); ph(o, cap, &p, r60[(uint32_t)i * 0x400u + 3u]);
        ps(o, cap, &p, " PLANO1 "); ph(o, cap, &p, r70[(uint32_t)i * 0x400u + 0x180u / 4u]);
        ps(o, cap, &p, " DSL "); ph(o, cap, &p, r70[(uint32_t)i * 0x400u]); ps(o, cap, &p, ", en 25 ms entre "); pd(o, cap, &p, g_dsl_mn[i] == 0xFFFFFFFFu ? 0 : g_dsl_mn[i]);
        ps(o, cap, &p, " y "); pd(o, cap, &p, g_dsl_mx[i]); ps(o, cap, &p, "\n");
    }
    ps(o, cap, &p, "  estado: "); ps(o, cap, &p, g.ok ? "en uso, tuberia " : "sin usar: ");
    if (g.ok) { ps(o, cap, &p, g.tuberia == 0 ? "A" : g.tuberia == 1 ? "B" : "C"); ps(o, cap, &p, ", "); pd(o, cap, &p, g.cuadro_us); ps(o, cap, &p, " us por cuadro, "); pd(o, cap, &p, g.totales); ps(o, cap, &p, " lineas; "); }
    ps(o, cap, &p, g.why ? g.why : ""); ps(o, cap, &p, "\n");
    return p;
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
    /* SOMA_905_ATAR_RETRAZADO: la fase se cuenta desde la fila de arriba de la zona, no desde la linea 0: un cuadro copiado con el barrido
     * en la linea 50 y la imagen empezando en la 120 sale en este mismo barrido, igual que uno copiado en la 1027 sale en el siguiente.
     * Contado desde la 0 (903), esos dos parecian dos retrazados de distancia y el siguiente cero: repetidos y perdidos que no eran */
    u_t1 = t1; u_l1 = (l1 + g.totales - ((uint32_t)c_y0 % g.totales)) % g.totales; u_val = 1;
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

/* ---------------------------------------------------------------- SOMA_905_ATAR_RETRAZADO
 * Esperar a que el barrido pase por una linea (la de arriba de la imagen del juego): el hilo de la partida empieza cada cuadro ahi y
 * asi cada cuadro llega al volcado con casi un cuadro del panel de margen, siempre en la misma fase (uno por retrazado). Se duerme
 * mientras falte mucho y se espera girando el ultimo milisegundo y medio. El cruce se ve porque lo que lleva pasado de la linea
 * (dist) se hace mas pequeno: dio la vuelta. Nunca mas de 1,5 cuadros (si el barrido se para, vencida). */
/* SOMA_1618_SIN_GIRAR: clavarlo solo hace falta si hay que copiar por delante del barrido. Cuando la grafica ensena cada cuadro entero en el
 * retrazado (1614) o lo lleva en su plano (1617), da igual empezar un milisegundo despues: se duerme hasta el final en vez de girar, que
 * eran de 1,5 a 2,5 ms por cuadro, un 12 % de un nucleo mientras se juega */
static int g_holgado;
void barrido_holgado(int si) { g_holgado = si; }
static uint32_t dist_de(uint32_t l, uint32_t L) { return (l + g.totales - L) % g.totales; }
uint32_t barrido_espera_cruce(int32_t linea)
{
    if (!g.ok || !g.totales) return 0;
    if (linea < 0) linea = 0;
    if (g_holgado) linea = (int32_t)g.activas;                       /* el cambio es al empezar el retrazado: desde ahi hay un cuadro entero para emular */
    uint32_t L = (uint32_t)linea % g.totales;
    uint64_t t_us = tsc_freq_mhz ? tsc_freq_mhz : 1000, t0 = tsc(), lim = t0 + (uint64_t)g.cuadro_us * 3u / 2u * t_us;
    uint32_t prev = dsl(), dprev = dist_de(prev % g.totales, L);
    for (;;) {
        uint32_t l = dsl() % g.totales, d = dist_de(l, L);
        if (d < dprev) break;                                   /* paso por la linea */
        dprev = d;
        uint64_t ahora = tsc();
        if (ahora > lim) { g.vencidas++; break; }
        uint64_t falta_ns = (uint64_t)(g.totales - d) * g.linea_ns;
        if (falta_ns > 2500000ull && arch_puede_ceder()) thread_sleep((uint32_t)((falta_ns - 1500000ull) / 1000000ull));
        else if (g_holgado && arch_puede_ceder()) thread_sleep(1);   /* SOMA_1618 */
        else __asm__ volatile ("pause");
    }
    return (uint32_t)((tsc() - t0) / t_us);
}
uint32_t barrido_panel_us(void) { return g.ok ? g.cuadro_us : 0; }

const struct barrido_med_ops barrido_med_ops = { barrido_copia_empieza, barrido_copia_acaba, barrido_cuadro_visto, barrido_medida_cero, barrido_medida_lee,
                                                 barrido_espera_cruce, barrido_panel_us, barrido_holgado };
