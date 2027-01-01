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
/* ---------------------------------------------------------------- SOMA_1616_INTEL_PUNTERO
 * La grafica tiene un plano aparte para el puntero: una imagen pequena que mezcla encima de la pantalla al mandarla al panel. Moverlo es
 * escribir su posicion, y no toca la memoria de la pantalla ni espera a nadie.
 *
 * El firmware lo deja apagado y SIN sitio en el bufer por el que pasan los datos al panel (892 bloques de 512 bytes en una tuberia sola).
 * Pero en el T480s solo le dio al plano 1 la primera mitad: al puntero se le dan los 32 ultimos, que no son de nadie. Si algun plano
 * encendido los estuviera usando, no se sigue. La marca de agua (cuando pedir mas datos) es la minima del nivel 0, con holgura; los
 * demas niveles, los de ahorro, siguen apagados, como los tiene el plano 1.
 * Orden de escritura: la posicion y las demas surten efecto al escribir CUR_BASE, en el retrazado. Si se mueve cien veces por cuadro, se
 * ve la ultima. */
#define CUR_CTL         0x70080u
#define CUR_BASE        0x70084u
#define CUR_POS         0x70088u
#define CUR_FBC_CTL     0x700A0u
#define CUR_SURFLIVE    0x700ACu
#define CUR_WM0         0x70140u
#define CUR_BUF_CFG     0x7017Cu
#define PLANE_BUF_CFG   0x7027Cu
#define DE_PIPE_IMR     0x44404u
#define DE_PIPE_IIR     0x44408u
#define DBUF_CTL        0x45008u
#define DBUF_BLOQUES    892u
#define CUR_MODO_64     0x27u                                          /* 64x64, 32 bits con alfa premultiplicado */

/* 1 si los bloques [de, a) no son de ningun plano encendido de la tuberia */
static int pi_bloques_libres(const struct pi_acceso *a, uint32_t t, uint32_t de, uint32_t hasta, int mira_puntero)
{
    for (uint32_t n = 0; n < 3; n++) {
        if (!(a->lee(a->ctx, PLANE_CTL + t + n * 0x100u) >> 31)) continue;
        const uint32_t c = a->lee(a->ctx, PLANE_BUF_CFG + t + n * 0x100u), ini = c & 0x3FFu, fin = (c >> 16) & 0x3FFu;
        if (fin < ini || (fin >= de && ini < hasta)) return 0;
    }
    if (mira_puntero && (a->lee(a->ctx, CUR_CTL + t) & 0x27u)) { const uint32_t c = a->lee(a->ctx, CUR_BUF_CFG + t); if (((c >> 16) & 0x3FFu) >= de && (c & 0x3FFu) < hasta) return 0; }
    return 1;
}
void pi_hambre_vigila(const struct pi_acceso *a, const struct pi_estado *e)
{
    const uint32_t d = (uint32_t)e->tuberia * 0x10u, m = a->lee(a->ctx, DE_PIPE_IMR + d);
    if (m >> 31) a->pon(a->ctx, DE_PIPE_IMR + d, m & 0x7FFFFFFFu);    /* que se apunte; sin IER ni la maestra, no interrumpe a nadie */
    a->pon(a->ctx, DE_PIPE_IIR + d, 0x80000000u);
}
int pi_hambre(const struct pi_acceso *a, const struct pi_estado *e)
{
    const uint32_t d = (uint32_t)e->tuberia * 0x10u;
    if (!(a->lee(a->ctx, DE_PIPE_IIR + d) >> 31)) return 0;
    a->pon(a->ctx, DE_PIPE_IIR + d, 0x80000000u);
    return 1;
}
int pi_pun_prepara(const struct pi_acceso *a, const struct pi_estado *e, struct pi_puntero *p)
{
    p->ok = p->puesto = p->cual = 0; p->movs = 0;
    if (!e->ok) return PI_MEMORIA;
    const uint32_t t = (uint32_t)e->tuberia * 0x1000u, hueco = e->hueco - e->bytes, sitio = e->hueco - 2u * PI_PUN_BYTES;
    if (hueco < 2u * PI_PUN_BYTES + 32768u) return PI_SITIO;           /* y que no quede pegado al final de la pantalla */
    if (!(a->lee(a->ctx, DBUF_CTL) >> 31) || (a->lee(a->ctx, CUR_CTL + t) & 0x27u)) return PI_REPARTO;
    if (!pi_bloques_libres(a, t, DBUF_BLOQUES - PI_PUN_BLOQ, DBUF_BLOQUES, 0)) return PI_REPARTO;
    p->sup[0] = e->sup[0] + sitio; p->sup[1] = p->sup[0] + PI_PUN_BYTES;
    p->buf_antes = a->lee(a->ctx, CUR_BUF_CFG + t); p->wm_antes = a->lee(a->ctx, CUR_WM0 + t);
    p->ok = 1;
    return 0;
}
int pi_pun_imagen(volatile uint32_t *d, const uint32_t *argb, int32_t ancho, int32_t alto)
{
    if (!d || !argb || ancho <= 0 || alto <= 0 || ancho > (int32_t)PI_PUN_LADO || alto > (int32_t)PI_PUN_LADO) return -1;
    for (int32_t y = 0; y < (int32_t)PI_PUN_LADO; y++) for (int32_t x = 0; x < (int32_t)PI_PUN_LADO; x++) {
        uint32_t v = x < ancho && y < alto ? argb[y * ancho + x] : 0, al = v >> 24;
        if (al != 255u) { const uint32_t r = (((v >> 16) & 0xFFu) * al + 127u) / 255u, g = (((v >> 8) & 0xFFu) * al + 127u) / 255u, b = ((v & 0xFFu) * al + 127u) / 255u; v = al << 24 | r << 16 | g << 8 | b; }
        d[y * (int32_t)PI_PUN_LADO + x] = v;
    }
    return 0;
}
static uint32_t pi_pos(int32_t x, int32_t y) { return (y < 0 ? 0x80000000u | (uint32_t)-y << 16 : (uint32_t)y << 16) | (x < 0 ? 0x8000u | (uint32_t)-x : (uint32_t)x); }   /* signo y valor */
void pi_pun_ensena(const struct pi_acceso *a, const struct pi_estado *e, struct pi_puntero *p, int cual, int32_t x, int32_t y)
{
    if (!p->ok || !e->ok) return;
    const uint32_t t = (uint32_t)e->tuberia * 0x1000u;
    if (cual == 0 || cual == 1) p->cual = cual;
    if (!p->puesto) {
        a->pon(a->ctx, CUR_BUF_CFG + t, (DBUF_BLOQUES - 1u) << 16 | (DBUF_BLOQUES - PI_PUN_BLOQ));
        a->pon(a->ctx, CUR_WM0 + t, 0x80000000u | 1u << 14 | 8u);      /* una fila de 64 puntos es medio bloque: 8 son 16 filas de margen */
        a->pon(a->ctx, CUR_FBC_CTL + t, 0);
    }
    a->pon(a->ctx, CUR_CTL + t, CUR_MODO_64);
    a->pon(a->ctx, CUR_POS + t, pi_pos(x, y));
    a->pon(a->ctx, CUR_BASE + t, p->sup[p->cual]);
    p->puesto = 1;
}
int pi_pun_mueve(const struct pi_acceso *a, const struct pi_estado *e, struct pi_puntero *p, int32_t x, int32_t y)
{
    if (!p->ok || !p->puesto || x <= -(int32_t)PI_PUN_LADO || y <= -(int32_t)PI_PUN_LADO || x > 8191 || y > 8191) return -1;
    const uint32_t t = (uint32_t)e->tuberia * 0x1000u;
    a->pon(a->ctx, CUR_POS + t, pi_pos(x, y));
    a->pon(a->ctx, CUR_BASE + t, p->sup[p->cual]);
    p->movs++;
    return 0;
}
void pi_pun_quita(const struct pi_acceso *a, const struct pi_estado *e, struct pi_puntero *p)
{
    if (!p->ok || !p->puesto) return;
    const uint32_t t = (uint32_t)e->tuberia * 0x1000u;
    a->pon(a->ctx, CUR_CTL + t, 0);
    a->pon(a->ctx, CUR_POS + t, 0);
    a->pon(a->ctx, CUR_BASE + t, 0);                                  /* su reparto se queda puesto: apagado no gasta, y quitarselo antes del retrazado dejaria al panel sin datos */
    p->puesto = 0;
}
int pi_pun_prueba(const struct pi_acceso *a, const struct pi_estado *e, struct pi_puntero *p)
{
    if (!p->ok) return PI_REPARTO;
    const uint32_t t = (uint32_t)e->tuberia * 0x1000u; int r = 0;
    pi_hambre_vigila(a, e); a->espera_us(a->ctx, 20000u);
    if (pi_hambre(a, e)) r = PI_HAMBRE;                                /* ya le pasaba antes de empezar: no es de fiar */
    if (!r) {
        uint32_t us = 0;
        pi_pun_ensena(a, e, p, 0, 200, 200);
        while ((a->lee(a->ctx, CUR_SURFLIVE + t) & ~0xFFFu) != p->sup[0] && us < 60000u) { a->espera_us(a->ctx, 100u); us += 100u; }
        if (us >= 60000u) r = PI_NO_OBEDECE;
        for (int i = 0; i < 6 && !r; i++) { (void)pi_pun_mueve(a, e, p, 100 + i * 300, 50 + i * 190); a->espera_us(a->ctx, 20000u); if (pi_hambre(a, e)) r = PI_HAMBRE; }
    }
    pi_pun_quita(a, e, p);
    if (r) { a->espera_us(a->ctx, 20000u); p->ok = 0; }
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
    case PI_REPARTO: return "no hay sitio libre en el bufer de la pantalla, o ya lo usa alguien";
    case PI_HAMBRE: return "el panel se ha quedado sin datos en la prueba";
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
/* SOMA_1616_INTEL_PUNTERO */
static struct pi_puntero g_p; static int g_pr = PI_REPARTO, g_phecho;
static volatile uint32_t *pun_mem(int k) { return (volatile uint32_t *)(uintptr_t)(FB_VIRT_ADDR + g_p.sup[k] - g_e.sup[0]); }
static int pun_lista(void)                                             /* la primera vez: mirar, proyectar y probar */
{
    if (g_phecho) return g_p.ok ? 0 : -1;
    g_phecho = 1;
    const struct bootfb_info *f = bootfb_get();
    if (!g_e.ok && (g_pr = mira(&k, f->width, f->height)) != 0) return -1;
    if ((g_pr = pi_pun_prepara(&k, &g_e, &g_p)) != 0) return -1;
    const uint32_t de = g_p.sup[0] - g_e.sup[0];
    for (uint32_t o = 0; o < 2u * PI_PUN_BYTES; o += PAG)
        if (vmm_map_page(FB_VIRT_ADDR + de + o, f->addr + de + o, VMM_FLAG_PRESENT | VMM_FLAG_WRITABLE | VMM_FLAG_NX | PTE_PWT_PI) != 0) { g_p.ok = 0; g_pr = PI_PROYECTA; return -1; }
    for (uint32_t i = 0; i < 2u * PI_PUN_BYTES / 4u; i++) pun_mem(0)[i] = 0;   /* transparente para la prueba */
    return (g_pr = pi_pun_prueba(&k, &g_e, &g_p)) == 0 ? 0 : -1;
}
static int pun_forma(const uint32_t *argb, int32_t ancho, int32_t alto, int32_t punta_x, int32_t punta_y)
{
    (void)punta_x; (void)punta_y;                                      /* fb.c ya da la esquina */
    if (pun_lista() != 0) return -1;
    const int otra = g_p.puesto ? 1 - g_p.cual : g_p.cual;             /* en la que no se ve: la forma cambia de golpe */
    if (pi_pun_imagen(pun_mem(otra), argb, ancho, alto) != 0) return -1;
    g_p.cual = otra;
    return 0;
}
static int pun_mueve(int32_t x, int32_t y, int visible)
{
    static int puesta = -1;
    if (!g_p.ok) return -1;
    if (!visible) { pi_pun_quita(&k, &g_e, &g_p); puesta = -1; return 0; }
    if (!g_p.puesto || puesta != g_p.cual) { puesta = g_p.cual; pi_pun_ensena(&k, &g_e, &g_p, g_p.cual, x, y); g_p.movs++; return 0; }
    return pi_pun_mueve(&k, &g_e, &g_p, x, y);
}
static const struct pantalla_puntero pctl = { "Intel de generacion 9", pun_forma, pun_mueve };
/* en un panico: la memoria del firmware y sin puntero */
static void vuelve(void) { pi_ensena(&k, &g_e, 0); pi_pun_quita(&k, &g_e, &g_p); }
static const struct pantalla_cambio ctl = { "Intel de generacion 9, tres memorias, en el retrazado", ctl_prepara, ctl_ensena, 0, ctl_deja, ctl_tercera, ctl_visible, ctl_prueba };

int pc_intel_activa(void)
{
    const uint32_t lo = pci_config_read32(0, 2, 0, 0x10);
    if (!bootfb_use_firmware() || !pi_gen9(pci_config_read32(0, 2, 0, 0x00)) || (lo & 1u)) return g_r = PI_NO_INTEL;
    g_bar = lo & ~0xFull; if (((lo >> 1) & 3u) == 2u) g_bar |= (uint64_t)pci_config_read32(0, 2, 0, 0x14) << 32;
    const struct bootfb_info *f = bootfb_get();
    if ((g_r = mira(&k_solo_mira, f->width, f->height)) != 0) return g_r;   /* en el arranque no se escribe nada en la grafica */
    bootfb_vuelve = vuelve;
    if (!bootinfo_disabled("puntero")) { fb_puntero_apagado(); fb_puntero_pon(&pctl); }   /* SOMA_1616_INTEL_PUNTERO: ofrecido y apagado: pantalla puntero on */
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
    if (g_phecho) {                                                    /* SOMA_1616_INTEL_PUNTERO */
        soma_str_put(o, cap, &p, "  puntero de la Intel: "); soma_str_put(o, cap, &p, g_pr ? pi_motivo(g_pr) : g_p.puesto ? "encendido" : "probado, apagado");
        if (!g_pr) { soma_str_put(o, cap, &p, ", "); soma_str_put_dec(o, cap, &p, g_p.movs); soma_str_put(o, cap, &p, " movimientos; el panel se ha quedado sin datos: "); soma_str_put(o, cap, &p, pi_hambre(&k, &g_e) ? "SI, alguna vez" : "no"); }
        soma_str_put(o, cap, &p, "\n");
    }
    return p;
}
#endif
