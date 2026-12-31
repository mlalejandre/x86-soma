/* SOMA_1614_INTEL_CAMBIO: el controlador de pantalla de las graficas Intel de generacion 9, solo lo necesario para el cambio de bufer.
 *
 * El firmware deja el panel encendido ensenando una memoria (la "superficie" del plano 1). Esa memoria esta al principio de la que la
 * grafica tiene reservada (32 MiB en el T480s), y a 1920x1080 caben tres pantallas. Aqui se preparan las otras dos y se le dice al plano
 * cual ensenar escribiendo UN registro, PLANE_SURF. La grafica hace el cambio en el retrazado siguiente, entre un cuadro y otro: nunca
 * se ve uno a medias. PLANE_SURFLIVE dice cual esta ensenando de verdad, y con eso fb.c sabe en cual puede escribir (pantalla_ctl.h).
 *
 * No se toca nada mas: ni modos, ni relojes, ni el panel, ni el motor 3D, ni las interrupciones. Y se desconfia de todo:
 *   - solo se sigue si la grafica esta como se vio en el informe del T480s: una tuberia encendida, un plano, imagen lineal de 32 bits a
 *     pantalla completa, y sin compresion (FBC) ni autorrefresco del panel (PSR), que guardan copias de la imagen;
 *   - las tres pantallas tienen que caber en la memoria reservada sin llegar a la zona del final, que usa la propia grafica;
 *   - en la tabla de direcciones, lo que ya apunta donde debe se deja; lo vacio se pone; si algo apunta a OTRO sitio, no se sigue;
 *   - antes de usarlo, con la misma imagen en las tres, se piden una a una y se comprueba que el panel las ensena. Si no, se vuelve.
 * En un panico, bootfb.c vuelve a la primera memoria antes de escribir (bootfb_vuelve).
 * Registros: manuales publicos de Intel para la generacion 9 (volumen 2c y "Display"), los mismos nombres. Interruptor: soma.cambio=off */
#include "pc_intel.h"

#define PLANE_CTL       0x70180u
#define PLANE_STRIDE    0x70188u
#define PLANE_POS       0x7018Cu
#define PLANE_SIZE      0x70190u
#define PLANE_SURF      0x7019Cu
#define PLANE_OFFSET    0x701A4u
#define PLANE_SURFLIVE  0x701ACu
#define FBC_CTL         0x43208u
#define PSR_CTL         0x6F800u
#define PSR2_CTL        0x6F900u
#define GFX_FLSH_CNTL   0x101008u
#define STOLEN_RESERVED 0x1082C0u
#define PAG 4096u
#define MIB 1048576u

static int pi_gen9(uint32_t id)                                        /* las mismas familias que conoce la sonda (gpu_sonda.c) */
{
    const uint32_t f = (id >> 16) & 0xFF00u;
    return (id & 0xFFFFu) == 0x8086u && (f == 0x1900u || f == 0x5900u || f == 0x3E00u || f == 0x9B00u || f == 0x8700u);
}

int pi_prepara(const struct pi_acceso *a, struct pi_estado *e, uint32_t ancho, uint32_t alto, uint32_t paso, uint64_t fb_fis)
{
    e->ok = 0; e->gtt_faltan = e->gtt_puestas = e->gtt_ya = 0;
    if (!pi_gen9(a->pci(a->ctx, 2, 0x00)) || (a->pci(a->ctx, 2, 0x08) >> 24) != 0x03u || !(a->pci(a->ctx, 2, 0x04) & 2u)) return PI_NO_INTEL;
    if (!ancho || !alto || ancho > 4096u || alto > 4096u || paso != ancho * 4u) return PI_PLANO;

    /* una sola tuberia ensenando, y en ella solo el plano 1 */
    int tub = -1, planos = 0;
    for (int p = 0; p < 3; p++) for (uint32_t n = 0; n < 3; n++)
        if (a->lee(a->ctx, PLANE_CTL + (uint32_t)p * 0x1000u + n * 0x100u) >> 31) { planos++; if (n == 0) tub = p; }
    if (planos != 1 || tub < 0) return PI_TUBERIAS;
    const uint32_t t = (uint32_t)tub * 0x1000u, ctl = a->lee(a->ctx, PLANE_CTL + t), sup = a->lee(a->ctx, PLANE_SURF + t);
    if (((ctl >> 24) & 0xFu) != 4u || ((ctl >> 10) & 7u) != 0u || (ctl & 3u) || (ctl & ((3u << 21) | (1u << 15) | (1u << 9)))) return PI_PLANO;   /* 8:8:8:8, lineal, sin giro; sin color transparente, sin comprimir y con cambios en el retrazado */
    if ((a->lee(a->ctx, PLANE_STRIDE + t) & 0x3FFu) * 64u != paso || a->lee(a->ctx, PLANE_SIZE + t) != (((alto - 1u) << 16) | (ancho - 1u))
        || a->lee(a->ctx, PLANE_POS + t) || a->lee(a->ctx, PLANE_OFFSET + t) || (sup & 0xFFFu)) return PI_PLANO;
    if ((a->lee(a->ctx, FBC_CTL) >> 31) || (a->lee(a->ctx, PSR_CTL) >> 31) || (a->lee(a->ctx, PSR2_CTL) >> 31)) return PI_AHORRO;

    /* la memoria: la del firmware es la que escribe SOMA, y esta en la reservada */
    uint64_t bar2 = a->pci(a->ctx, 2, 0x18) & ~0xFull;
    if (((a->pci(a->ctx, 2, 0x18) >> 1) & 3u) == 2u) bar2 |= (uint64_t)a->pci(a->ctx, 2, 0x1C) << 32;
    if (fb_fis < bar2 || fb_fis - bar2 != sup) return PI_MEMORIA;
    const uint32_t gms = (a->pci(a->ctx, 2, 0x50) >> 8) & 0xFFu, base = a->pci(a->ctx, 2, 0x5C) & 0xFFF00000u;
    const uint32_t mb = gms < 0xF0u ? gms * 32u : (gms - 0xEFu) * 4u;
    const uint64_t e0 = a->gtt(a->ctx, sup / PAG), fis0 = e0 & 0x00007FFFFFFFF000ull;
    if (!mb || mb > 2048u || !base || !(e0 & 1u) || fis0 < base || fis0 >= (uint64_t)base + (uint64_t)mb * MIB) return PI_MEMORIA;

    e->bytes = paso * alto; e->hueco = (e->bytes + MIB - 1u) & ~(MIB - 1u);    /* cada una empieza en un MiB (la grafica pide 256 KiB) */
    uint64_t tope = (uint64_t)base + (uint64_t)(mb > 8u ? mb - 8u : 0u) * MIB;   /* el final de la reservada es de la grafica: como mucho 8 MiB */
    const uint32_t rs = a->lee(a->ctx, STOLEN_RESERVED);
    if ((rs & 1u) && (rs & 0xFFF00000u) >= base && (rs & 0xFFF00000u) < tope) tope = rs & 0xFFF00000u;
    if ((sup & (256u * 1024u - 1u)) || fis0 + 2ull * e->hueco + e->bytes > tope) return PI_SITIO;

    /* la tabla: primero se mira todo y, solo si nada estorba, se pone lo que falte */
    const uint32_t i0 = sup / PAG, i1 = i0 + (2u * e->hueco + e->bytes + PAG - 1u) / PAG;
    const uint64_t marcas = e0 & 0xFFFull;
    for (uint32_t i = i0; i < i1; i++) {
        const uint64_t v = a->gtt(a->ctx, i), toca = (fis0 + (uint64_t)(i - i0) * PAG) | marcas;
        if (v == toca) e->gtt_ya++;
        else if (v & 1u) return PI_TABLA;
        else e->gtt_faltan++;
    }
    if (e->gtt_faltan && !a->gtt_pon) return 0;                        /* solo se miraba: se podra */
    if (e->gtt_faltan) {
        for (uint32_t i = i0; i < i1; i++) if (!(a->gtt(a->ctx, i) & 1u)) { a->gtt_pon(a->ctx, i, (fis0 + (uint64_t)(i - i0) * PAG) | marcas); e->gtt_puestas++; }
        a->pon(a->ctx, GFX_FLSH_CNTL, 1u); (void)a->lee(a->ctx, GFX_FLSH_CNTL);
        for (uint32_t i = i0; i < i1; i++) if (a->gtt(a->ctx, i) != ((fis0 + (uint64_t)(i - i0) * PAG) | marcas)) return PI_TABLA;
    }
    e->tuberia = tub; for (uint32_t k = 0; k < 3; k++) e->sup[k] = sup + k * e->hueco;
    e->ok = 1;
    return 0;
}
void pi_ensena(const struct pi_acceso *a, struct pi_estado *e, int cual)
{
    if (!e->ok || cual < 0 || cual > 2) return;
    a->pon(a->ctx, PLANE_SURF + (uint32_t)e->tuberia * 0x1000u, e->sup[cual]);
    e->pedidos++;
}
int pi_visible(const struct pi_acceso *a, const struct pi_estado *e)
{
    if (!e->ok) return -1;
    const uint32_t v = a->lee(a->ctx, PLANE_SURFLIVE + (uint32_t)e->tuberia * 0x1000u) & ~0xFFFu;
    for (int k = 0; k < 3; k++) if (v == e->sup[k]) return k;
    return -1;
}
int pi_prueba(const struct pi_acceso *a, struct pi_estado *e)
{
    static const int orden[4] = { 1, 2, 1, 0 };
    int r = 0; e->tardo_us = 0;
    if (!e->ok) return PI_NO_OBEDECE;
    if (pi_visible(a, e) != 0) r = PI_NO_OBEDECE;                      /* si ni la de ahora se reconoce, no hay de que fiarse */
    for (int i = 0; i < 4 && !r; i++) {
        uint32_t us = 0;
        pi_ensena(a, e, orden[i]);
        while (pi_visible(a, e) != orden[i] && us < 60000u) { a->espera_us(a->ctx, 100u); us += 100u; }   /* un panel de 60 Hz: 17 ms como mucho */
        if (us >= 60000u) r = orden[i] ? PI_NO_OBEDECE : PI_NO_VUELVE;
        if (us > e->tardo_us) e->tardo_us = us;
    }
    if (r) pi_ensena(a, e, 0);
    return r;
}
const char *pi_motivo(int r)
{
    switch (r) {
    case 0: return "todo como se espera";
    case PI_NO_INTEL: return "no es una Intel de generacion 9";
    case PI_TUBERIAS: return "hay mas de una pantalla o de un plano encendidos";
    case PI_PLANO: return "la imagen del firmware no es lineal de 32 bits a pantalla completa";
    case PI_AHORRO: return "la compresion o el autorrefresco del panel estan encendidos";
    case PI_MEMORIA: return "la imagen no esta en la memoria reservada de la grafica";
    case PI_SITIO: return "tres pantallas no caben en la memoria reservada";
    case PI_TABLA: return "la tabla de direcciones de la grafica tiene otra cosa en ese sitio";
    case PI_PROYECTA: return "no se han podido proyectar las otras dos memorias";
    case PI_NO_OBEDECE: return "el panel no ha ensenado la memoria pedida: se ha vuelto a la primera";
    case PI_NO_VUELVE: return "el panel no confirma que ha vuelto a la primera memoria";
    default: return "motivo sin nombre";
    }
}

#ifndef PC_INTEL_PRUEBA
#include "pci.h"
#include "fb.h"
#include "vmm.h"
#include "bootfb.h"
#include "acpi_sys.h"
#include "pantalla_ctl.h"
#include "console.h"
#include "sysinfo.h"
#include "soma_str.h"
#include "thread.h"
#include "clipboard.h"
extern int bootinfo_disabled(const char *name);

/* BAR0 por paginas: la del plano, las sueltas y la tabla (hasta 64 MiB de grafica: 32 paginas) */
#define PAGS 48
#define PTE_PWT_PI (1ull << 3)                                         /* con el PAT de bootfb.c: combinacion de escritura */
static struct { uint32_t pag; volatile uint8_t *p; } g_pag[PAGS];
static int g_npag, g_r = PI_NO_INTEL, g_proyectadas;
static uint64_t g_bar;
static struct pi_estado g_e;
static volatile uint8_t *reg_p(uint32_t off)
{
    const uint32_t pag = off >> 12;
    for (int i = 0; i < g_npag; i++) if (g_pag[i].pag == pag) return g_pag[i].p + (off & 0xFFFu);
    if (g_npag >= PAGS || !g_bar || off >= 0x1000000u) return 0;
    volatile uint8_t *p = (volatile uint8_t *)acpi_sys_map_mmio(g_bar + ((uint64_t)pag << 12), 4096);
    if (!p) return 0;
    g_pag[g_npag].pag = pag; g_pag[g_npag].p = p; g_npag++;
    return p + (off & 0xFFFu);
}
static uint32_t k_pci(void *c, uint32_t dev, uint32_t off) { (void)c; return pci_config_read32(0, (uint8_t)dev, 0, (uint8_t)off); }
static uint32_t k_lee(void *c, uint32_t off) { (void)c; volatile uint8_t *p = reg_p(off); return p ? *(volatile uint32_t *)p : 0xFFFFFFFFu; }
static void k_pon(void *c, uint32_t off, uint32_t v) { (void)c; volatile uint8_t *p = reg_p(off); __asm__ volatile ("sfence" ::: "memory"); if (p) *(volatile uint32_t *)p = v; }   /* lo copiado, antes en la memoria */
static uint64_t k_gtt(void *c, uint32_t i) { (void)c; volatile uint8_t *p = i < 0x100000u ? reg_p(0x800000u + i * 8u) : 0; return p ? *(volatile uint64_t *)p : 1ull; }   /* 1: "apunta a otro sitio" */
static void k_gtt_pon(void *c, uint32_t i, uint64_t v) { (void)c; volatile uint8_t *p = i < 0x100000u ? reg_p(0x800000u + i * 8u) : 0; if (p) *(volatile uint64_t *)p = v; }
static void k_espera(void *c, uint32_t us)
{
    (void)c;
    const uint64_t t0 = __builtin_ia32_rdtsc(), n = (uint64_t)us * (tsc_freq_mhz ? tsc_freq_mhz : 2000u);
    while (__builtin_ia32_rdtsc() - t0 < n) __asm__ volatile ("pause");
}
static const struct pi_acceso k = { k_pci, k_lee, k_pon, k_gtt, k_gtt_pon, k_espera, 0 }, k_solo_mira = { k_pci, k_lee, k_pon, k_gtt, 0, k_espera, 0 };

/* las otras dos, a continuacion de la del firmware en la misma ventana y con la misma cache (combinacion de escritura). Se proyectan en el
 * arranque, antes de que haya procesos, y se quedan */
static int proyecta(void)
{
    const struct bootfb_info *f = bootfb_get();
    if (g_proyectadas) return 0;
    if ((f->addr & 0xFFFull) || 3ull * g_e.hueco > 0x4000000ull) return PI_PROYECTA;
    for (uint32_t m = 1; m < 3; m++) for (uint32_t o = 0; o < g_e.bytes; o += PAG)
        if (vmm_map_page(FB_VIRT_ADDR + m * g_e.hueco + o, f->addr + m * g_e.hueco + o, VMM_FLAG_PRESENT | VMM_FLAG_WRITABLE | VMM_FLAG_NX | PTE_PWT_PI) != 0) return PI_PROYECTA;
    g_proyectadas = 1;
    return 0;
}
static int mira(const struct pi_acceso *a, uint32_t ancho, uint32_t alto)
{
    const struct bootfb_info *f = bootfb_get();
    if (!f || !f->valid || f->bpp != 32 || f->width != ancho || f->height != alto) return PI_PLANO;
    int r = pi_prepara(a, &g_e, ancho, alto, f->pitch, f->addr);
    if (r == 0) r = proyecta();
    if (r) g_e.ok = 0;
    return r;
}
static int ctl_prepara(uint32_t ancho, uint32_t alto, volatile uint32_t **a, volatile uint32_t **b)
{
    if ((g_r = mira(&k, ancho, alto)) != 0) return g_r;
    *a = (volatile uint32_t *)(uintptr_t)FB_VIRT_ADDR; *b = (volatile uint32_t *)(uintptr_t)(FB_VIRT_ADDR + g_e.hueco);
    return 0;
}
static volatile uint32_t *ctl_tercera(void) { return g_e.ok ? (volatile uint32_t *)(uintptr_t)(FB_VIRT_ADDR + 2ull * g_e.hueco) : 0; }
static void ctl_ensena(int cual) { pi_ensena(&k, &g_e, cual); }
static int ctl_visible(void) { return pi_visible(&k, &g_e); }
static int ctl_prueba(void) { return g_r = pi_prueba(&k, &g_e); }
static void ctl_deja(void) { pi_ensena(&k, &g_e, 0); }
static const struct pantalla_cambio ctl = { "Intel de generacion 9, tres memorias, en el retrazado", ctl_prepara, ctl_ensena, 0, ctl_deja, ctl_tercera, ctl_visible, ctl_prueba };

int pc_intel_activa(void)
{
    const uint32_t lo = pci_config_read32(0, 2, 0, 0x10);
    if (!bootfb_use_firmware() || !pi_gen9(pci_config_read32(0, 2, 0, 0x00)) || (lo & 1u)) return g_r = PI_NO_INTEL;
    g_bar = lo & ~0xFull; if (((lo >> 1) & 3u) == 2u) g_bar |= (uint64_t)pci_config_read32(0, 2, 0, 0x14) << 32;
    const struct bootfb_info *f = bootfb_get();
    if ((g_r = mira(&k_solo_mira, f->width, f->height)) != 0) return g_r;   /* en el arranque no se escribe nada en la grafica */
    bootfb_vuelve = ctl_deja;
    if (bootinfo_disabled("cambio")) return 1;
    fb_cambio_apagado();                                              /* hasta que se vea bien en el portatil, se enciende a mano */
    fb_cambio_pon(&ctl);
    return 0;
}
int pc_intel_motivo(void) { return g_r; }
/* la prueba: fb.c la acaba sola a los 20 segundos (fb_cambio_prueba); este hilo avisa y, si el escritorio no volcara mas, vuelve el mismo */
static volatile int g_probando;
static void prueba_hilo(void *arg)
{
    (void)arg;
    clip_toast_ms("Cambio de b\303\272fer a prueba, 20 segundos: arrastra una ventana deprisa", 5000);
    thread_sleep(23000);
    if (fb_cambio_probando()) { fb_cambio_corta(); kprint("Pantalla: la prueba del cambio de bufer no se ha cerrado sola: vuelta forzada a la primera memoria\n"); }
    else if (!fb_cambio_orden(-1)) clip_toast_ms(g_r < 0 && g_r != PI_NO_INTEL ? "No se ha podido: pantalla controlador dice por qu\303\251" : "Prueba acabada: la pantalla va como antes. Si se ve\303\255a bien: pantalla cambio on", 12000);
    g_probando = 0;
}
void pc_cambio_prueba_async(void)
{
    if (g_probando) return;
    g_probando = 1; fb_cambio_prueba(20000);
    if (!thread_create("cambio", prueba_hilo, 0)) g_probando = 0;
}
uint32_t pc_intel_texto(char *o, uint32_t cap)
{
    uint32_t p = 0;
    if (!cap) return 0;
    o[0] = 0;
    if (g_r == PI_NO_INTEL) return 0;
    soma_str_put(o, cap, &p, "  grafica Intel: "); soma_str_put(o, cap, &p, pi_motivo(g_r));
    if (g_r == 0) {
        soma_str_put(o, cap, &p, "; tabla: "); soma_str_put_dec(o, cap, &p, g_e.gtt_ya); soma_str_put(o, cap, &p, " entradas ya estaban y "); soma_str_put_dec(o, cap, &p, g_e.gtt_puestas);
        soma_str_put(o, cap, &p, " puestas");
        if (g_e.gtt_faltan > g_e.gtt_puestas) { soma_str_put(o, cap, &p, " (faltan "); soma_str_put_dec(o, cap, &p, g_e.gtt_faltan); soma_str_put(o, cap, &p, ": se ponen al encenderlo)"); }
        soma_str_put(o, cap, &p, "; "); soma_str_put_dec(o, cap, &p, g_e.pedidos); soma_str_put(o, cap, &p, " cambios pedidos");
        if (g_e.tardo_us) { soma_str_put(o, cap, &p, "; en la prueba, el mas lento tardo "); soma_str_put_dec(o, cap, &p, g_e.tardo_us / 1000u); soma_str_put(o, cap, &p, " ms"); }
    }
    soma_str_put(o, cap, &p, "\n");
    return p;
}
#endif
