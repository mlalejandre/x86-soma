/* SOMA_1642_AHORRO_A_PRUEBA: mejoras de consumo y de velocidad que dependen del portatil (QEMU no tiene ni C10, ni ASPM, ni una 8265, ni medidor de energia) y que por eso van
 * APAGADAS: cada una se enciende a mano y 'ahorro mide' las compara en el sitio, una a una contra el sistema tal cual, y deja el resultado en ENERGIA.TXT. Nada de esto se guarda: al
 * reiniciar vuelve a estar como siempre.
 *
 *   pcid      el cambio entre programa y nucleo no vacia la cache de traducciones (kpti.c). Es velocidad, no reposo
 *   sueno8/10 los nucleos pueden dormir hasta C8 o C10 (cpupower.c). De serie, C6
 *   enlaces   ASPM L1 en los enlaces PCIe que lo admiten en los dos extremos (pci.c)
 *   nvme      el disco interno, si SOMA no lo usa, a D3hot (pci.c). Se despierta solo si alguien lo busca
 *   wifi      la 8265 avisa con interrupciones en vez de mirarla cada 8 ms (iwl.c)
 *   reparto   desde cuantos puntos se reparte un dibujo entre los nucleos (fb.c). Solo cambia quien lo dibuja, no lo dibujado */
#include <stdint.h>
#include "ahorro.h"
#include "cpupower.h"
#include "kpti.h"
#include "pci.h"
#include "iwl.h"
#include "fb.h"
#include "smp.h"
#include "mem.h"
#include "fs.h"
#include "usbdisk.h"
#include "usermode.h"
#include "acpi_sys.h"
#include "irq_espera.h"
#include "medida_us.h"
int nvme_avisa_estado(void);
extern uint32_t rr_stat[4];

/* ------------------------------------------------------------------ lo que se puede encender */
static int esta_pcid(void) { extern volatile uint64_t kpti_pcid_tss; return kpti_pcid_tss != 0; }
static int pon_sueno8(int on) { return on ? (cpupower_pon_hondo(8) == 8 ? 1 : -1) : (cpupower_pon_hondo(6), 0); }
static int pon_sueno10(int on)
{
    if (!on) { cpupower_pon_hondo(6); return 0; }
    int antes = cpupower_hondo(); if (cpupower_pon_hondo(10) == 10) return 1;
    cpupower_pon_hondo(antes); return -1;
}
static int esta_sueno8(void) { return cpupower_hondo() == 8; }
static int esta_sueno10(void) { return cpupower_hondo() == 10; }
static int g_enlaces;
static int pon_enlaces(int on) { g_enlaces = pci_aspm(on); return !on ? 0 : g_enlaces > 0 ? 1 : -1; }
static int esta_enlaces(void) { return g_enlaces > 0; }
static int pon_nvme(int on)
{
    int bdf = pci_duerme_bdf();
    if (!on) { if (bdf >= 0) (void)pci_duerme((uint8_t)(bdf >> 8), (uint8_t)((bdf >> 3) & 31), (uint8_t)(bdf & 7), 0); return 0; }
    if (bdf >= 0) return 1;
    if (nvme_avisa_estado() >= 0) return -1;                               /* en uso */
    for (int b = 0; b < 256; b++) for (int s = 0; s < 32; s++)
        if (pci_vendor_id((uint8_t)b, (uint8_t)s, 0) != 0xFFFF && pci_config_read32((uint8_t)b, (uint8_t)s, 0, 0x08) >> 8 == 0x010802u) return pci_duerme((uint8_t)b, (uint8_t)s, 0, 1);
    return -1;
}
static int esta_nvme(void) { return pci_duerme_bdf() >= 0; }
static int esta_wifi(void) { return iwl_avisa_estado() > 0; }

static const struct { const char *nombre, *que, *no; int (*pon)(int), (*esta)(void); } V[] = {
    { "pcid",     "cambiar entre programa y nucleo sin vaciar la cache de traducciones", "este procesador no tiene PCID, o KPTI esta apagada", kpti_pcid, esta_pcid },
    { "sueno8",   "los nucleos duermen hasta C8", "este procesador no llega, o no usa MWAIT", pon_sueno8, esta_sueno8 },
    { "sueno10",  "los nucleos duermen hasta C10", "este procesador no llega, o no usa MWAIT", pon_sueno10, esta_sueno10 },
    { "enlaces",  "los enlaces PCIe se duermen sin trafico (ASPM L1)", "ningun enlace lo admite en los dos extremos", pon_enlaces, esta_enlaces },
    { "nvme",     "el disco interno, si no se usa, dormido (D3hot)", "no hay NVMe, se esta usando o no sabe dormirse", pon_nvme, esta_nvme },
    { "wifi",     "la WiFi avisa en vez de mirarla 125 veces por segundo", "no hay tarjeta Intel 8265 en marcha", iwl_avisa, esta_wifi },
};
#define NV ((int)(sizeof V / sizeof V[0]))

/* ------------------------------------------------------------------ el informe */
static char *g_o; static uint32_t g_n; enum { CAP = 16 * 1024 };
static void ps(const char *t) { kprint(t); while (*t && g_n < CAP) g_o[g_n++] = *t++; }
static void pd(uint64_t v) { char b[24]; int i = 23; b[23] = 0; do { b[--i] = (char)('0' + v % 10); v /= 10; } while (v); ps(b + i); }
static void pmil(uint64_t v) { pd(v / 1000); ps(","); char d[4] = { (char)('0' + v / 100 % 10), (char)('0' + v / 10 % 10), (char)('0' + v % 10), 0 }; ps(d); }   /* milesimas */
static void alinea(const char *t, uint32_t w) { ps(t); uint32_t n = 0; while (t[n]) n++; while (n++ < w) ps(" "); }

static volatile int g_midiendo, g_para; static uint32_t g_seg = 20;
/* una ventana de reposo: consumo del paquete, de la bateria (si se descarga) y despertares del nucleo 0 */
static uint32_t ventana(const char *nombre)
{
    struct cpupower_sample m; struct acpi_battery b;
    thread_sleep(2500);                                                     /* que se asiente */
    uint32_t r0 = rr_stat[0]; int ok = cpupower_measure(&m, g_seg * 1000u) == 0; uint32_t rep = rr_stat[0] - r0;
    const struct cpupower_info *ci = cpupower_info();
    ps("  "); alinea(nombre, 12);
    if (ok && ci->rapl) { pmil(m.pkg_mw); ps(" W"); } else ps("(sin medidor)");
    if (ok && ci->rapl_pp0) { ps("   nucleos "); pmil(m.cores_mw); ps(" W"); }
    ps("   reposos/s "); pd(rep / g_seg);
    if (ok && m.pkg_temp > -1000) { ps("   "); pd((uint64_t)(m.pkg_temp > 0 ? m.pkg_temp : 0)); ps(" C"); }
    if (acpi_battery_read(0, &b) == 1 && b.have_state && b.discharging) { ps("   bateria "); pd(b.rate); ps(b.unit_ma ? " mA" : " mW"); }
    ps("\n");
    return ok && ci->rapl ? m.pkg_mw : 0;
}
/* 300000 llamadas al sistema desde un programa: la mejor de cinco veces, en us */
static uint32_t llamadas(void)
{
    uint32_t n = 0, mejor = 0; char *img = vfs_read_alloc("/bin/sysfuzz.elf", &n); if (!img) return 0;
    for (int i = 0; i < 5; i++) {
        int e = 0; uint64_t t = mus_ciclos(); int p = usermode_exec("mide", img, n, 20000, "m", &e); if (p < 0) break;
        if (usermode_wait(p) != 0) { mejor = 0; break; }
        uint32_t us = (uint32_t)mus_us(mus_ciclos() - t); if (!mejor || us < mejor) mejor = us;
    }
    kfree(img); return mejor;
}
/* el mismo velo sobre una superficie aparte, con un nucleo y con todos */
static void reparto(void)
{
    static const uint16_t T[][2] = { { 128, 128 }, { 256, 128 }, { 256, 256 }, { 512, 256 }, { 512, 512 }, { 1024, 512 }, { 1920, 1080 } };
    uint32_t *s = (uint32_t *)kmalloc(1920u * 1080u * 4u); if (!s) { ps("  (sin memoria)\n"); return; }
    memset(s, 0x40, 1920u * 1080u * 4u);
    int64_t antes = fb_reparto(0);
    for (unsigned i = 0; i < sizeof T / sizeof T[0] && !g_para; i++) {
        uint32_t w = T[i][0], h = T[i][1]; ps("  "); pd(w); ps("x"); pd(h); ps(" ("); pd(w * h / 1024); ps(" Ki puntos):");
        for (int todos = 0; todos < 2; todos++) {
            fb_reparto(todos ? 1 : 1LL << 40);
            uint64_t c0 = cpupower_contador(), t0 = mus_ciclos(), us = 0; uint32_t k = 0;
            while (us < 400000) {
                for (int v = 0; v < 8; v++, k++) if (fb_capa_mete(s, 1920, 1080)) { fb_fill_rect_alpha(0, 0, (int32_t)w, (int32_t)h, 0x40203040); fb_capa_saca(); }
                if (!(k & 63)) thread_yield();
                us = mus_us(mus_ciclos() - t0);
            }
            uint64_t uj = cpupower_microjulios(c0, cpupower_contador());
            ps(todos ? "  todos " : "  uno "); pmil(us * 1000 / k); ps(" us");
            if (uj) { ps(" "); pmil(uj * 1000 / k); ps(" uJ"); }
        }
        ps("\n"); thread_sleep(50);
    }
    fb_reparto(antes); kfree(s);
}
static void guarda(void)
{
    const char *why = ""; int usb = usbdisk_bootfile_write("ENERGIA.TXT", g_o, g_n, &why);
    int us = vfs_write("/usuario/ENERGIA.TXT", g_o, g_n); if (us < 0) { vfs_create("/usuario/ENERGIA.TXT", ""); us = vfs_write("/usuario/ENERGIA.TXT", g_o, g_n); }
    int v = vfs_write("/energia.txt", g_o, g_n); if (v < 0) { vfs_create("/energia.txt", ""); v = vfs_write("/energia.txt", g_o, g_n); }
    kprint("[AHORRO] guardado: "); kprint(usb == 0 ? "ENERGIA.TXT del pendrive" : us >= 0 ? "ENERGIA.TXT de la unidad USUARIO" : v >= 0 ? "/energia.txt" : "no se pudo guardar"); kprint("\n");
}
static void mide(void *a)
{
    (void)a;
    int era[NV]; for (int i = 0; i < NV; i++) { era[i] = V[i].esta(); if (era[i]) V[i].pon(0); }
    g_n = 0;
    struct acpi_battery b; int bat = acpi_battery_read(0, &b) == 1 && b.have_state;
    const struct cpupower_info *ci = cpupower_info();
    ps("SOMA - ENERGIA.TXT\n\nConsumo en reposo, "); pd(g_seg); ps(" s cada linea. Perfil "); ps(cpupower_profile_name(ci->profile));
    ps(bat ? b.discharging ? ", con la bateria" : ", con el cargador puesto (la bateria no se puede medir)" : ""); ps(".\n");
    ps("De serie todo esta apagado: 'nada' es SOMA tal cual, al principio y al final; lo que cambie entre las dos es el error de la medida.\n\n");
    uint32_t w0 = ventana("nada");
    for (int i = 0; i < NV && !g_para; i++) {
        if (V[i].pon(1) != 1) { V[i].pon(0); ps("  "); alinea(V[i].nombre, 12); ps("no: "); ps(V[i].no); ps("\n"); continue; }
        (void)ventana(V[i].nombre); V[i].pon(0);
    }
    if (!g_para) {
        for (int i = 0; i < NV; i++) if (V[i].pon != pon_sueno8 && V[i].pon(1) != 1) V[i].pon(0);
        if (!esta_sueno10()) (void)pon_sueno8(1);
        uint32_t wt = ventana("todo"); for (int i = NV; i-- > 0;) V[i].pon(0);
        uint32_t w1 = ventana("nada");
        if (w0 && w1 && wt) {
            uint32_t m = (w0 + w1) / 2, err = w0 > w1 ? w0 - w1 : w1 - w0;
            ps("\nAhorro con todo: "); if (wt < m) pmil(m - wt); else { ps("-"); pmil(wt - m); } ps(" W (error de la medida: "); pmil(err); ps(" W)\n");
        }
    }
    if (!g_para) {
        ps("\nVelocidad: 300000 llamadas al sistema de un programa\n  tal cual    "); uint32_t u = llamadas(); pmil(u); ps(" ms\n  con pcid    ");
        if (kpti_pcid(1) == 1) { u = llamadas(); pmil(u); ps(" ms\n"); } else ps("(no hay)\n");
        kpti_pcid(0);
    }
    if (!g_para) { ps("\nDibujar repartido entre los nucleos o con uno solo (un velo). Hoy se reparte desde "); pd((uint64_t)fb_reparto(0) / 1024); ps(" Ki puntos\n"); reparto(); }
    if (g_para) ps("\n(interrumpida)\n");
    for (int i = 0; i < NV; i++) if (era[i]) V[i].pon(1);
    guarda(); kfree(g_o); g_o = 0;
    kprint("[AHORRO] medida terminada; todo ha vuelto a como estaba\n");
    g_midiendo = 0;
}

/* ------------------------------------------------------------------ la orden */
static int igual(const char **p, const char *w) { const char *s = *p; while (*w && *s == *w) { s++; w++; } if (*w || (*s && *s != ' ')) return 0; while (*s == ' ') s++; *p = s; return 1; }
static uint32_t numero(const char *s) { uint32_t v = 0; while (*s >= '0' && *s <= '9' && v < 100000000u) v = v * 10 + (uint32_t)(*s++ - '0'); return v; }
void ahorro_orden(const char *p)
{
    while (p && *p == ' ') p++;
    if (!p) p = "";
    if (igual(&p, "mide")) {
        if (g_midiendo) { kprint("ahorro: ya se esta midiendo\n"); return; }
        uint32_t s = numero(p); g_seg = s >= 1 && s <= 300 ? s : 20;
        if (!(g_o = (char *)kmalloc(CAP))) { kprint("ahorro: sin memoria\n"); return; }
        g_midiendo = 1; g_para = 0;
        if (!thread_create("ahorro", mide, 0)) { g_midiendo = 0; kfree(g_o); g_o = 0; kprint("ahorro: no se pudo empezar\n"); return; }
        kprint("ahorro: midiendo unos "); kprint_dec(((uint32_t)(NV + 3) * (g_seg + 3u) + 20u) / 60u + 1u);
        kprint(" minutos. Quita el cargador y no toques nada, ni el raton. 'ahorro para' lo deja\n"); return;
    }
    if (igual(&p, "para")) { if (g_midiendo) { g_para = 1; kprint("ahorro: se para al acabar esta linea\n"); } else kprint("ahorro: no se esta midiendo nada\n"); return; }
    if (g_midiendo && *p) { kprint("ahorro: midiendo; espera, o 'ahorro para'\n"); return; }
    if (igual(&p, "reparto")) {
        uint32_t n = numero(p); if (n >= 1024) fb_reparto(n); else if (*p) { kprint("uso: ahorro reparto N  (puntos, de 1024 en adelante; de serie 65536)\n"); return; }
        kprint("ahorro: los dibujos se reparten entre los nucleos desde "); kprint_dec((uint32_t)fb_reparto(0)); kprint(" puntos\n"); return;
    }
    for (int i = 0; i < NV; i++) if (igual(&p, V[i].nombre)) {
        int on = igual(&p, "on"); if (!on && !igual(&p, "off")) break;
        int r = V[i].pon(on); if (r < 0) V[i].pon(0);
        kprint("ahorro: "); kprint(V[i].nombre); kprint(r < 0 ? ": no se puede: " : r ? " encendido, hasta que se reinicie\n" : " apagado\n"); if (r < 0) { kprint(V[i].no); kprint("\n"); }
        return;
    }
    if (*p) { kprint("uso: ahorro | ahorro mide [segundos] | ahorro para | ahorro <cosa> on|off | ahorro reparto N\n"); }
    kprint("A prueba, apagado de serie (docs/PARCHE_1642_AHORRO_A_PRUEBA.md):\n");
    for (int i = 0; i < NV; i++) {
        kprint("  "); kprint(V[i].nombre); uint32_t n = 0; while (V[i].nombre[n]) n++; while (n++ < 10) kprint(" ");
        kprint(V[i].esta() ? "ENCENDIDO  " : "apagado    "); kprint(V[i].que); kprint("\n");
    }
    if (esta_wifi()) { kprint("             la WiFi: "); kprint_dec(iwl_avisos()); kprint(" avisos, "); kprint(irq_espera_texto(iwl_avisa_estado())); kprint("\n"); }
    if (esta_enlaces()) { kprint("             enlaces: "); kprint_dec((uint32_t)g_enlaces); kprint("\n"); }
    kprint("  reparto   desde "); kprint_dec((uint32_t)fb_reparto(0)); kprint(" puntos\n");
    kprint(g_midiendo ? "  midiendo: 'ahorro para' lo deja\n" : "  'ahorro mide' las compara en unos minutos y lo guarda en ENERGIA.TXT\n");
}
