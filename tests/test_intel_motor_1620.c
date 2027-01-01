/* SOMA_1620_INTEL_MOTOR: prueba de anfitrion del primer contacto con los motores de la Intel. La grafica simulada INTERPRETA lo que se le manda,
 * como dice el manual y sin mirar el codigo que lo escribe: duerme hasta que se la despierta, el descriptor lleva al contexto por la tabla
 * comun, el contexto carga los registros del anillo y los cuatro directorios, y las ordenes se siguen de la cabeza a la cola. El lienzo se
 * pinta por la tabla propia. Nada se ve en memoria si antes no se ha sacado de la cache. Una direccion mala, una orden mal formada o un
 * paso saltado y el sello no llega. */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#define PC_INTEL_PRUEBA
#include "pc_intel.c"
#undef PAG
#include "pc_intel_motor.c"
static int fallos, total;
#define CK(c, ...) do { total++; if (!(c)) { if (fallos++ < 14) { printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } } while (0)

static uint32_t cpu[PM_PAG][1024], ram[PM_PAG][1024];                  /* lo que ve el procesador y lo que hay en la memoria */
static struct { uint64_t gtt[32768]; uint32_t r[0x140000 / 4]; int nelsp; uint32_t elsp[4]; int dormido, sordo, no_reinicia, ejecutadas, errores, vaciada, reinicios; const char *que; } g;
static uint64_t fis(int i) { return 0x140000000ull + (uint64_t)(i * 37 % 101) * 4096u; }
static uint32_t *en_fis(uint64_t d) { for (int i = 0; i < PM_PAG; i++) if ((d & ~0xFFFull) == fis(i)) return &ram[i][(d & 0xFFFu) / 4u]; return 0; }
static uint32_t *en_gtt(uint32_t v) { const uint64_t e = v / 4096u < 32768u ? g.gtt[v / 4096u] : 0; return (e & 1u) ? en_fis((e & ~0xFFFull) | (v & 0xFFFu)) : 0; }
static void mal(const char *q) { g.errores++; if (!g.que) g.que = q; }
/* la tabla propia: cuatro directorios de 1 GiB */
static uint32_t *en_propia(const uint64_t pdp[4], uint32_t v)
{
    uint32_t *d = en_fis(pdp[v >> 30] + ((v >> 21) & 511u) * 8u); if (!d || !(d[0] & 1u)) return 0;
    uint32_t *t = en_fis(((((uint64_t)d[1] << 32) | d[0]) & ~0xFFFull) + ((v >> 12) & 511u) * 8u); if (!t || !(t[0] & 1u) || !(t[0] & 2u)) return 0;
    return en_fis(((((uint64_t)t[1] << 32) | t[0]) & ~0xFFFull) | (v & 0xFFFu));
}
static void ejecuta(uint32_t base)
{
    const uint32_t lo = g.elsp[3], id = g.elsp[2]; g.ejecutadas++;
    if (g.elsp[0] || g.elsp[1]) { mal("el segundo hueco no esta vacio"); return; }
    if (!(lo & 1u) || ((lo >> 3) & 3u) != 1u || !(lo & 0x100u) || !id) { mal("descriptor"); return; }
    if (!(g.r[(base + 0x29Cu) / 4] & 0x8000u) || (g.r[(base + 0x9Cu) / 4] & 0x100u) || !en_gtt(g.r[(base + 0x80u) / 4])) { mal("el motor no esta listo para contextos"); return; }
    /* el contexto: una orden de cargar registros tras otra */
    uint32_t head = ~0u, tail = ~0u, start = 0, ctl = 0, cc = 0; uint64_t pdp[4] = { 0 }; const uint32_t ctx = lo & 0xFFFFF000u;
    for (uint32_t i = 0; i < 64u;) {
        uint32_t *q = en_gtt(ctx + 4096u + i * 4u); if (!q) { mal("el contexto no esta en la tabla"); return; }
        if (*q == 0) { i++; continue; }
        if ((*q >> 23) != 0x22u) { mal("en el contexto hay algo que no es cargar registros"); return; }
        const uint32_t n = ((*q & 0xFFu) + 1u) / 2u; i++;
        for (uint32_t j = 0; j < n; j++, i += 2u) {
            const uint32_t *w = en_gtt(ctx + 4096u + i * 4u); const uint32_t reg = w[0], v = w[1];
            if (reg < base || reg >= base + 0x1000u) { mal("un registro de otro motor"); return; }
            switch (reg - base) { case 0x244: cc = v; break; case 0x34: head = v; break; case 0x30: tail = v; break; case 0x38: start = v; break; case 0x3C: ctl = v; break;
                default: if (reg - base >= 0x270u && reg - base < 0x290u) { const uint32_t k = (reg - base - 0x270u) / 8u; if ((reg - base) & 4u) pdp[k] = (pdp[k] & 0xFFFFFFFFull) | (uint64_t)v << 32; else pdp[k] = (pdp[k] & ~0xFFFFFFFFull) | v; } }
        }
    }
    if ((cc & 0x90009u) != 0x90009u) { mal("el contexto pide cargar lo que nunca se guardo"); return; }
    if (!(ctl & 1u) || (start & 0xFFFu) || (tail & 7u) || tail >= (ctl & 0x1FF000u) + 4096u) { mal("el anillo"); return; }
    for (int i = 0; i < 4; i++) if (!en_fis(pdp[i])) { mal("un directorio que no es memoria"); return; }
    for (uint32_t h = head; h < tail;) {
        uint32_t c[8] = { 0 }; for (int i = 0; i < 8 && h + 4u * (uint32_t)i < 4096u; i++) { uint32_t *q = en_gtt(start + h + 4u * (uint32_t)i); if (!q) { mal("el anillo no esta en la tabla"); return; } c[i] = *q; }
        g.r[(base + 0x74u) / 4] = start + h; g.r[(base + 0x68u) / 4] = c[0];
        if (c[0] == 0) { h += 4; continue; }
        if (base == 0x22000u && (c[0] >> 22) == (2u << 7 | 0x50u)) {     /* XY_COLOR_BLT */
            if ((c[0] & 0xFFu) != 5u || ((c[0] >> 20) & 3u) != 3u || ((c[1] >> 24) & 3u) != 3u || ((c[1] >> 16) & 0xFFu) != 0xF0u) { mal("la orden de pintar"); return; }
            const uint32_t paso = c[1] & 0xFFFFu, x0 = c[2] & 0xFFFFu, y0 = c[2] >> 16, x1 = c[3] & 0xFFFFu, y1 = c[3] >> 16;
            if (c[5]) { mal("direccion de mas de 32 bits"); return; }
            for (uint32_t y = y0; y < y1; y++) for (uint32_t x = x0; x < x1; x++) { uint32_t *d = en_propia(pdp, c[4] + y * paso + x * 4u); if (!d) { mal("pinta fuera de su tabla"); return; } *d = c[6]; }
            h += 28; continue;
        }
        if (base == 0x22000u && (c[0] >> 23) == 0x26u) { if ((c[0] & 0x3Fu) != 2u || !(c[0] & 0x4000u) || !(c[1] & 4u) || c[2]) { mal("el sello del de copias"); return; } uint32_t *d = en_gtt(c[1] & ~7u); if (!d) { mal("el sello no cae en memoria"); return; } *d = c[3]; h += 16; continue; }
        if (base == 0x02000u && (c[0] >> 16) == 0x7A00u) { if ((c[0] & 0xFFu) != 4u || ((c[1] >> 14) & 3u) != 1u || !(c[1] & (1u << 24)) || !(c[1] & (1u << 20)) || (c[2] & 7u) || c[3]) { mal("el sello del 3D"); return; } uint32_t *d = en_gtt(c[2]); if (!d) { mal("el sello no cae en memoria"); return; } d[0] = c[4]; d[1] = c[5]; h += 24; continue; }
        mal("una orden que este motor no conoce"); return;
    }
}
static uint32_t despierto(uint32_t acuse) { return !g.dormido && (g.r[(acuse == 0x130044u ? 0xA188u : 0xA278u) / 4] & 1u); }
static uint32_t f_lee(void *c, uint32_t off)
{
    (void)c; if (off == 0x130044u || off == 0xD84u) return despierto(off) ? 1u : 0u;
    if ((off & 0xFFFu) == 0xD0u) { const uint32_t v = g.r[off / 4]; return (v & 1u) ? v | 2u : v; }
    return off < 0x140000u ? g.r[off / 4] : 0;
}
static void f_pon(void *c, uint32_t off, uint32_t v)
{
    (void)c; const uint32_t base = off & ~0xFFFu, r = off & 0xFFFu; uint32_t *R = &g.r[off / 4];
    if (off == 0x101008u) { g.vaciada = 1; return; }
    if (off == 0xA188u || off == 0xA278u) { *R = (*R & ~(v >> 16)) | (v & (v >> 16)); return; }
    if (!despierto(0x130044u) || (base == 0x2000u && !despierto(0xD84u))) { mal("escribe en un motor dormido"); return; }
    if (off == 0x941Cu) { g.reinicios++; const uint32_t mb = v == 8u ? 0x22000u : 0x2000u; if (!(g.r[(mb + 0xD0u) / 4] & 1u)) mal("reinicia sin pedirlo"); for (uint32_t i = 0x20; i < 0x400; i += 4) if (i != 0xD0) g.r[(mb + i) / 4] = 0; *R = g.no_reinicia ? v : 0; g.nelsp = 0; return; }
    if (r == 0xD0u || r == 0x9Cu || r == 0x29Cu) { *R = (*R & ~(v >> 16)) | (v & (v >> 16)); return; }
    if (r == 0x230u) { g.elsp[g.nelsp++ & 3] = v; if (!(g.nelsp & 3) && !g.sordo) { if (!g.vaciada) mal("la tabla cambiada y sin avisar"); ejecuta(base); } return; }
    *R = v;
}
static uint32_t f_pci(void *c, uint32_t d, uint32_t o) { (void)c; (void)d; (void)o; return 0; }
static uint64_t f_gtt(void *c, uint32_t i) { (void)c; return i < 32768u ? g.gtt[i] : 1u; }
static void f_gtt_pon(void *c, uint32_t i, uint64_t v) { (void)c; if (i < 32768u) g.gtt[i] = v; g.vaciada = 0; }
static uint64_t us; static void f_espera(void *c, uint32_t n) { (void)c; us += n; }
/* clflush: lo escrito por el procesador baja a la memoria; si no ha escrito, lee de ella */
static uint32_t visto[PM_PAG][1024];
static void sincro(volatile void *p, uint32_t n)
{
    const uint32_t i0 = (uint32_t)((volatile uint32_t *)p - &cpu[0][0]);
    for (uint32_t i = i0; i < i0 + n / 4u; i++) { uint32_t *a = &cpu[0][0] + i, *b = &ram[0][0] + i, *v = &visto[0][0] + i; if (*a != *v) *b = *a; else *a = *b; *v = *a; }
}
static struct pm_mem m; static const struct pi_acceso a = { f_pci, f_lee, f_pon, f_gtt, f_gtt_pon, f_espera, 0 };
static void nueva(void) { memset(&g, 0, sizeof g); memset(cpu, 0xA5, sizeof cpu); memset(ram, 0x5A, sizeof ram); memcpy(visto, cpu, sizeof visto); for (int i = 0; i < PM_PAG; i++) { m.fis[i] = fis(i); m.p[i] = cpu[i]; } m.a_memoria = sincro; }

int main(void)
{
    struct pm_res s;
    nueva(); CK(pm_prepara(&a, &m) == 0, "la tabla"); { int n = 0; for (int i = 0; i < 32768; i++) n += g.gtt[i] != 0; CK(n == PM_PAG, "solo sus %d paginas (%d)", PM_PAG, n); } CK(pm_prepara(&a, &m) == 0, "y otra vez, con las suyas puestas");
    CK(pm_contacto(&a, &m, PM_COPIAS, 0x00336699u, &s) == 0 && s.bien == 4096 && !s.mal && !g.errores, "el de copias pinta y contesta: %d, %d bien, %d mal; %s", s.r, s.bien, s.mal, g.que ? g.que : "-");
    CK(pm_contacto(&a, &m, PM_3D, 0x00123456u, &s) == 0 && !g.errores, "el 3D contesta: %d; %s", s.r, g.que ? g.que : "-");
    CK(pm_contacto(&a, &m, PM_COPIAS, 0x00FF0000u, &s) == 0 && s.bien == 4096 && g.ejecutadas == 3 && g.reinicios == 6, "y otra vez, con otro color; reiniciado antes y despues (%d, %d)", g.ejecutadas, g.reinicios);
    CK(!despierto(0x130044u) && !despierto(0xD84u), "al acabar, a dormir");
    { int q = 0; for (int i = 0; i < PM_PAG; i++) if (i != PM_SELLO && (i < PM_LIENZO) && i != PM_ESTADO) for (int j = 0; j < 1024; j++) q += ram[i][j] != cpu[i][j]; CK(!q, "lo que lee la grafica es lo que escribio el procesador (%d)", q); }
    nueva(); g.gtt[PM_GGTT / 4096 + 5] = 0x77777001u; CK(pm_prepara(&a, &m) == PI_TABLA && g.gtt[PM_GGTT / 4096] == 0, "la tabla ocupada: no se toca");
    nueva(); (void)pm_prepara(&a, &m); g.dormido = 1; CK(pm_contacto(&a, &m, PM_COPIAS, 1u, &s) == PM_SIN_DESPERTAR && !g.ejecutadas && !g.errores && !g.reinicios, "no se despierta: no se le habla");
    nueva(); (void)pm_prepara(&a, &m); g.no_reinicia = 1; CK(pm_contacto(&a, &m, PM_3D, 1u, &s) == PM_SIN_REINICIO && !g.ejecutadas, "no se deja reiniciar: no se le manda nada");
    nueva(); (void)pm_prepara(&a, &m); g.sordo = 1; us = 0; CK(pm_contacto(&a, &m, PM_COPIAS, 1u, &s) == PM_NO_CONTESTA && us < 200000u && g.reinicios == 2, "no contesta: se deja en una decima y se reinicia (%llu us)", (unsigned long long)us);
    for (int r = -23; r <= 0; r++) CK(pm_motivo(r)[0], "motivo %d", r);
    printf("test_intel_motor_1620: %d comprobaciones, %d fallos\n", total, fallos);
    return fallos != 0;
}
