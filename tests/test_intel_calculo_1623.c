/* SOMA_1623_INTEL_CALCULO: los programas de la grafica Intel, probados en el PC sin la grafica.
 *   1. las cuentas: pf_punto (la referencia) da lo mismo que src/apps/emu_filtro.c en los cuatro modos y en muchos tamanos;
 *   2. los programas: cada uno, instruccion a instruccion, en un interprete de los nucleos (eu_simulada.h), contra la referencia;
 *   3. las ordenes: una grafica simulada sigue el contexto, el anillo, la tabla de paginas propia y las ordenes de calculo, comprueba cada campo que
 *      usa, lanza los hilos en el interprete y solo ve lo que se ha bajado a la memoria. El resultado, otra vez contra la referencia. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#define PC_INTEL_PRUEBA
#include "pc_intel.c"
#undef PAG
#include "pc_intel_motor.c"
#undef PON
#undef QUITA
#include "pc_intel_calculo.c"
#include "emu_filtro.h"
#include "eu_simulada.h"
static int fallos, total;
#define CK(c, ...) do { total++; if (!(c)) { if (fallos++ < 14) { printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } } while (0)
static uint32_t sem = 777u; static uint32_t azar(void) { sem = sem * 1664525u + 1013904223u; return sem >> 8; }

/* ---- la memoria: lo que ve el procesador y lo que hay de verdad */
enum { NP = 2600 };
static uint32_t cpu[NP][1024], ram[NP][1024], visto[NP][1024]; static uint8_t escrita[NP];
static uint64_t fis(int i) { return 0x140000000ull + (uint64_t)((i * 1237) % 2609) * 4096u; }
static int inv[2609];
static uint32_t *en_fis(uint64_t d) { const uint64_t n = (d - 0x140000000ull) / 4096u; return d >= 0x140000000ull && n < 2609u && inv[n] >= 0 ? &ram[inv[n]][(d & 0xFFFu) / 4u] : 0; }
static void sincro(volatile void *p, uint32_t n)
{
    const size_t i0 = (size_t)((volatile uint32_t *)p - &cpu[0][0]);
    for (size_t i = i0; i < i0 + n / 4u; i++) { uint32_t *a = &cpu[0][0] + i, *b = &ram[0][0] + i, *v = &visto[0][0] + i; if (*a != *v) *b = *a; else *a = *b; *v = *a; }
}
/* ---- la grafica */
static struct { uint64_t gtt[32768]; uint32_t r[0x140000 / 4]; int nelsp; uint32_t elsp[4]; int vaciada, errores, mezcla; const char *que; uint32_t hilos; uint64_t pdp[4]; } g;
static void mal(const char *q) { g.errores++; if (!g.que) g.que = q; }
static uint32_t *en_gtt(uint32_t v) { const uint64_t e = v / 4096u < 32768u ? g.gtt[v / 4096u] : 0; return (e & 1u) ? en_fis((e & ~0xFFFull) | (v & 0xFFFu)) : 0; }
static uint32_t *en_propia(uint32_t v)
{
    uint32_t *d = en_fis(g.pdp[v >> 30] + ((v >> 21) & 511u) * 8u); if (!d || !(d[0] & 1u)) return 0;
    uint32_t *t = en_fis(((((uint64_t)d[1] << 32) | d[0]) & ~0xFFFull) + ((v >> 12) & 511u) * 8u); if (!t || !(t[0] & 1u) || !(t[0] & 2u)) return 0;
    return en_fis(((((uint64_t)t[1] << 32) | t[0]) & ~0xFFFull) | (v & 0xFFFu));
}
static struct { uint32_t base_sup, base_ins, base_din; int calculo, vfe, curbe, desc, bases; uint32_t d[8]; } T;
static uint32_t *sup_mem(void *c, uint32_t sup, uint32_t byte, int escribe)
{
    (void)c; if (sup >= (T.d[4] & 31u)) { mal("una memoria que no esta en la lista"); return 0; }
    const uint32_t *e = en_propia(T.base_sup + (T.d[4] & 0xFFE0u) + 4u * sup); if (!e) { mal("la lista"); return 0; }
    uint32_t q[16]; for (int i = 0; i < 16; i++) { const uint32_t *p = en_propia(T.base_sup + (*e & ~63u) + 4u * (uint32_t)i); if (!p) { mal("la descripcion"); return 0; } q[i] = *p; }
    if (q[0] >> 29 != 4u || (q[0] >> 18 & 0x1FFu) != 0x1FFu || (q[0] >> 12 & 3u) || (q[1] >> 24 & 0x7Fu) != 4u || q[9]) { mal("la descripcion de una memoria"); return 0; }
    const uint32_t tam = ((q[2] & 0x7Fu) | (q[2] >> 16 & 0x3FFFu) << 7 | (q[3] >> 21 & 0x7FFu) << 21) + 1u;
    if (byte >= tam) return 0;
    uint32_t *p = en_propia(q[8] + byte); if (!p) { mal("fuera de su tabla"); return 0; }
    if (escribe) { const size_t i = (size_t)(p - &ram[0][0]) / 1024u; escrita[i] = 1; }
    return p;
}
static void lanza(const uint32_t *w)
{
    if (!T.calculo || !T.vfe || !T.curbe || !T.desc || !T.bases) { mal("calcular sin preparar"); return; }
    if (w[4] != 1u << 30 || w[1] || w[2] || w[3] || w[5] || w[6] || w[8] || w[9] || w[11] || w[12] != 1u || w[13] != 0xFFFFu || w[14] != 0xFFFFFFFFu) { mal("la orden de calcular"); return; }
    if (T.d[1] || T.d[2] || T.d[3] || T.d[5] != 0x10000u || T.d[6] != 1u) { mal("la descripcion del programa"); return; }
    static uint32_t prog[4096]; uint32_t n = 0; for (; n < 2048u; n++) { const uint32_t *p = en_propia(T.base_ins + (T.d[0] & ~63u) + 4u * n); if (!p) break; prog[n] = *p; }
    struct eu *e = calloc(1, sizeof *e); e->mem = sup_mem;
    for (uint32_t y = 0; y < w[10] && !g.errores; y++) for (uint32_t x = 0; x < w[7]; x++) {
        memset(e->g, 0xCD, sizeof e->g); const uint32_t r0[8] = { 0, x, 0, 0, 0, 0, y, 0 }; memcpy(e->g, r0, 32); e->pasos = 0; g.hilos++;
        if (eu_hilo(e, prog, n * 4u, w[13])) { printf("  el programa: %s en 0x%x\n", e->mal, e->ip); mal("el programa"); break; }
    }
    free(e);
}
static void sigue(uint32_t dir, uint32_t fin, int anillo)
{
    for (uint32_t h = dir, v = 0; anillo ? h < fin : 1; v++) {
        uint32_t c[20] = { 0 }; if (v > 2000u) { mal("las ordenes no acaban"); return; }
        for (int i = 0; i < 20; i++) { uint32_t *q = anillo ? (h + 4u * (uint32_t)i < (dir & ~0xFFFu) + 4096u ? en_gtt(h + 4u * (uint32_t)i) : 0) : en_propia(h + 4u * (uint32_t)i); if (!q) { if (i) break; mal("ordenes fuera de la tabla"); return; } c[i] = *q; }
        const uint32_t op = c[0];
        if (!op) { h += 4; continue; }
        if (op >> 23 == 0x22u) { const uint32_t n = ((op & 0xFFu) + 1u) / 2u; if (!anillo) { mal("registros con permiso fuera del anillo"); return; }
            for (uint32_t i = 0; i < n; i++) { const uint32_t *w = en_gtt(h + 4u + 8u * i); g.r[w[0] / 4] = w[1]; } h += 4u + 8u * n; continue; }
        if (op == 0x7A000004u) {
            const uint32_t f = c[1], post = f >> 14 & 3u;
            if (f & (1u << 20) && !(f & (1u << 12 | 1u << 5 | 3u)) && !post && !(f & 0xC0Cu)) { mal("esperar, sin nada a que esperar"); return; }
            if (!anillo && (f & (1u << 24))) { mal("la tabla comun, desde ordenes sin permiso"); return; }
            if (f & (1u << 18) && !post) { mal("olvidar la tabla sin anotar"); return; }
            if (post) { uint32_t *d = f & (1u << 24) ? en_gtt(c[2]) : en_propia(c[2]); if (!d || (c[2] & 7u) || c[3]) { mal("donde anota"); return; } if (post == 1u) { d[0] = c[4]; d[1] = c[5]; } else if (post == 3u) { static uint32_t hora = 1000; d[0] = hora += 12000u; d[1] = 0; } }
            h += 24; continue;
        }
        if (op >> 23 == 0x31u) { if (!anillo || !(op & 0x100u) || (op & 0xFFu) != 1u || c[2]) { mal("saltar a las ordenes"); return; } sigue(c[1], 0, 0); if (g.errores) return; h += 12; continue; }
        if (anillo) { mal("una orden que no es del anillo"); return; }
        if (op == 0x05000000u) return;
        if (op == 0x780E0000u) { h += 8; continue; }
        if (op == 0x69040302u) { T.calculo = 1; h += 4; continue; }
        if (op == 0x61010011u) {
            if ((c[1] & 1u) && (c[4] & 1u) && (c[6] & 1u) && (c[8] & 1u) && (c[10] & 1u) && !(c[1] >> 12) && !c[2] && !c[5] && !c[7] && !c[9] && !c[11] && c[12] == 0xFFFFF001u && c[13] == 0xFFFFF001u && c[14] == 0xFFFFF001u && c[15] == 0xFFFFF001u) T.bases = 1; else { mal("las direcciones de base"); return; }
            for (int i = 1; i <= 10; i += i == 1 ? 3 : 2) if ((c[i] >> 4 & 0x7Fu) != 4u) { mal("la regla de cache de una base"); return; }
            T.base_sup = c[4] & ~0xFFFu; T.base_din = c[6] & ~0xFFFu; T.base_ins = c[10] & ~0xFFFu; h += 76; continue; }
        if (op == 0x70000007u) { if (c[3] != 0x00A70280u || c[5] != 0x00020002u) { mal("los hilos"); return; } T.vfe = 1; h += 36; continue; }
        if (op == 0x70010002u) { if (c[2] != 64u || (c[3] & 63u) || !en_propia(T.base_din + c[3])) { mal("las constantes"); return; } T.curbe = 1; h += 16; continue; }
        if (op == 0x70020002u) { if (c[2] != 32u || (c[3] & 63u)) { mal("el programa"); return; } for (int i = 0; i < 8; i++) { uint32_t *p = en_propia(T.base_din + c[3] + 4u * (uint32_t)i); if (!p) { mal("el programa"); return; } T.d[i] = *p; } T.desc = 1; h += 16; continue; }
        if (op == 0x7105000Du) { lanza(c); if (g.errores) return; h += 60; continue; }
        if (op == 0x70040000u) { h += 8; continue; }
        printf("  orden 0x%08x\n", op); mal("una orden que no conoce"); return;
    }
}
static void ejecuta(void)
{
    const uint32_t ctx = g.elsp[3] & 0xFFFFF000u; uint32_t head = ~0u, tail = ~0u, start = 0; memset(&T, 0, sizeof T);
    for (uint32_t i = 0; i < 64u;) {
        uint32_t *q = en_gtt(ctx + 4096u + i * 4u); if (!q) { mal("el contexto"); return; }
        if (!*q) { i++; continue; }
        const uint32_t n = ((*q & 0xFFu) + 1u) / 2u; i++;
        for (uint32_t j = 0; j < n; j++, i += 2u) { const uint32_t *w = en_gtt(ctx + 4096u + i * 4u), r = w[0] - 0x2000u, v = w[1]; if (r == 0x34) head = v; else if (r == 0x30) tail = v; else if (r == 0x38) start = v; else if (r >= 0x270u && r < 0x290u) { const uint32_t k = (r - 0x270u) / 8u; if (r & 4u) g.pdp[k] = (g.pdp[k] & 0xFFFFFFFFull) | (uint64_t)v << 32; else g.pdp[k] = (g.pdp[k] & ~0xFFFFFFFFull) | v; } }
    }
    if (head || (tail & 7u) || tail >= 4096u) { mal("el anillo"); return; }
    sigue(start, start + tail, 1);
    if (!g.errores && (g.r[0xC808 / 4] != 9u || g.r[0xB024 / 4] != 0x00100030u || g.r[0x7034 / 4] != 0x60000060u || g.r[0xE4F0 / 4] != 0x81008100u || g.r[0x7300 / 4] != 0x80308030u)) mal("las reglas de cache o los arreglos");
}
static uint32_t f_lee(void *c, uint32_t off)
{
    (void)c; if (off == 0x130044u) return g.r[0xA188u / 4] & 1u;
    if (off == 0xD84u) return g.r[0xA278u / 4] & 1u;
    if (off == 0x941Cu) return 0;
    if (off == 0xA01Cu) return 18u << 23;
    if ((off & 0xFFFu) == 0xD0u) { const uint32_t v = g.r[off / 4]; return (v & 1u) ? v | 2u : v; }
    return off < 0x140000u ? g.r[off / 4] : 0;
}
static void f_pon(void *c, uint32_t off, uint32_t v)
{
    (void)c; const uint32_t r = off & 0xFFFu; uint32_t *R = &g.r[off / 4];
    if (off == 0x101008u) { g.vaciada = 1; return; }
    if (off == 0xA188u || off == 0xA278u || r == 0xD0u || r == 0x9Cu || r == 0x29Cu) { *R = (*R & ~(v >> 16)) | (v & (v >> 16)); return; }
    if (r == 0x230u) { g.elsp[g.nelsp++ & 3] = v; if (!(g.nelsp & 3)) { if (!g.vaciada) mal("la tabla cambiada y sin avisar"); ejecuta(); } return; }
    *R = v;
}
static uint32_t f_pci(void *c, uint32_t d, uint32_t o) { (void)c; (void)d; (void)o; return 0; }
static uint64_t f_gtt(void *c, uint32_t i) { (void)c; return i < 32768u ? g.gtt[i] : 1u; }
static void f_gtt_pon(void *c, uint32_t i, uint64_t v) { (void)c; if (i < 32768u) g.gtt[i] = v; g.vaciada = 0; }
static void f_espera(void *c, uint32_t n) { (void)c; (void)n; }
static const struct pi_acceso a = { f_pci, f_lee, f_pon, f_gtt, f_gtt_pon, f_espera, 0 };
static struct pm_mem m; static struct pc_mem c; static uint64_t F[NP];
static uint32_t *suelta(int i) { return cpu[i]; }

static uint32_t S[512 * 512], D[1280 * 960]; static int32_t tab[PF_TABLA_N * 4]; static struct ef_estado ef;
/* el programa solo, sin las ordenes */
static uint32_t D2[2000 * 1200]; static uint32_t nd;
static uint32_t *suelto(void *x, uint32_t s, uint32_t b, int w) { (void)x; if (s == 0 && !w && b / 4 < PF_TABLA_N * 4u) return (uint32_t *)tab + b / 4; if (s == 1 && !w && b / 4 < 512u * 512u) return S + b / 4; if (s == 2 && w && b / 4 < nd) return D2 + b / 4; return 0; }
int main(void)
{
    for (int i = 0; i < 2609; i++) inv[i] = -1;
    for (int i = 0; i < NP; i++) { F[i] = fis(i); inv[(i * 1237) % 2609] = i; }
    for (int i = 0; i < 512 * 512; i++) S[i] = i & 32 ? azar() & 0xFFFFFFu : (uint32_t)(i % 512) * 0x10101u >> 1;
    /* 1. las cuentas */
    static const int TAM[][4] = { { 320, 224, 1280, 960 }, { 256, 224, 1121, 841 }, { 256, 240, 1024, 960 }, { 160, 144, 640, 576 }, { 160, 144, 161, 145 }, { 8, 8, 40, 30 }, { 320, 240, 333, 700 }, { 512, 448, 1097, 823 }, { 320, 200, 319, 199 } };
    for (unsigned k = 0; k < sizeof TAM / sizeof TAM[0]; k++) for (int modo = 0; modo < EF_N; modo++) {
        const int w = TAM[k][0], h = TAM[k][1], ow = TAM[k][2], oh = TAM[k][3]; int q = 0;
        CK(pf_modo(modo) == (modo == EF_NITIDA || modo == EF_LINEAS || modo == EF_CRT || modo == EF_LCD), "el modo %d", modo);
        if (!pf_modo(modo)) { CK(pf_prepara(tab, modo, w, h, 512, ow, oh, ow) == -1, "ese modo no"); continue; }
        ef.hay_ant = 0; ef.modo = -1; ef_aplica(&ef, modo, S, w, h, 512, D, ow, oh);
        CK(pf_prepara(tab, modo, w, h, 512, ow, oh, ow) == 0, "la tabla");
        for (int y = 0; y < oh; y++) for (int x = 0; x < ow; x++) q += pf_punto(tab, S, x, y) != D[y * ow + x];
        CK(!q, "%s %dx%d a %dx%d: %d puntos distintos de emu_filtro.c", ef_nombre(modo), w, h, ow, oh, q);
        /* 2. el programa, en una de cada 31 filas si es grande */
        uint32_t b; const uint32_t *P = pf_programa(tab, &b); static struct eu e; e.mem = suelto; nd = (uint32_t)(ow * oh); q = 0; memset(D2, 0xEE, nd * 4u); const int salto = oh > 300 ? 31 : 1;
        for (int y = 0; y < oh && !q; y += salto) { for (int x = 0; x < (ow + 15) / 16; x++) { memset(e.g, 0xCD, sizeof e.g); const uint32_t r0[8] = { 0, (uint32_t)x, 0, 0, 0, 0, (uint32_t)y, 0 }; memcpy(e.g, r0, 32); e.pasos = 0; if (eu_hilo(&e, P, b, 0xFFFFu)) { CK(0, "el programa: %s en 0x%x", e.mal, e.ip); q = -1; break; } }
            for (int x = 0; x < ow && q >= 0; x++) q += D2[y * ow + x] != D[y * ow + x]; }
        CK(!q, "%s %dx%d a %dx%d: %d puntos distintos en el programa", ef_nombre(modo), w, h, ow, oh, q);
    }
    CK(pf_prepara(tab, EF_CRT, 320, 224, 320, 4090, 100, 4090) == -1 && pf_prepara(tab, EF_CRT, 320, 224, 320, 1920, 1080, 1900) == -1, "lo que no cabe");
    /* a 1920x1080, mas de lo que hace emu_filtro.c: el programa contra la referencia, unas filas */
    { int q = 0; static struct eu e; uint32_t b; e.mem = suelto; nd = 1984u * 1080u; CK(pf_prepara(tab, EF_CRT, 320, 224, 512, 1920, 1080, 1984) == 0, "1920x1080"); const uint32_t *P = pf_programa(tab, &b);
      for (int y = 0; y < 1080; y += 37) for (int x = 0; x < 120; x++) { memset(e.g, 0xCD, sizeof e.g); const uint32_t r0[8] = { 0, (uint32_t)x, 0, 0, 0, 0, (uint32_t)y, 0 }; memcpy(e.g, r0, 32); e.pasos = 0; if (eu_hilo(&e, P, b, 0xFFFFu)) q++; for (int i = 0; i < 16; i++) q += D2[y * 1984 + x * 16 + i] != pf_punto(tab, S, x * 16 + i, y); }
      CK(!q, "1920x1080: %d mal", q); }

    /* 3. las ordenes */
    memset(cpu, 0xA5, sizeof cpu); memset(ram, 0x5A, sizeof ram); memcpy(visto, cpu, sizeof visto);
    int k = 0; for (int i = 0; i < PM_PAG; i++, k++) { m.fis[i] = F[k]; m.p[i] = suelta(k); } m.a_memoria = sincro; c.m = &m;
    for (int i = 0; i < PC_CTL_N; i++, k++) { c.ctl_fis[i] = F[k]; c.ctl[i] = suelta(k); } for (int i = 0; i < PC_PT_N; i++, k++) { c.pt_fis[i] = F[k]; c.pt[i] = suelta(k); }
    const int kt = k, ko = kt + 16, kd = ko + 256; CK(pm_prepara(&a, &m) == 0, "la tabla comun");
    for (int v = 0; v < 3; v++) {
        const int modo = v == 1 ? EF_LCD : EF_CRT, w = 320, h = 224, ow = v == 2 ? 1111 : 640, oh = 480, paso = (ow + 15) & ~15; const uint32_t np = (uint32_t)(paso * oh * 4 + 4095) / 4096u;
        CK(pf_prepara(tab, modo, w, h, w, ow, oh, paso) == 0, "la tabla del modo");
        for (uint32_t i = 0; i < PF_TABLA_N * 4u; i++) cpu[kt + (int)(i / 1024u)][i % 1024u] = (uint32_t)tab[i];
        for (int i = 0; i < w * h; i++) cpu[ko + i / 1024][i % 1024] = S[i];
        for (int i = 0; i < 16 + 256; i++) sincro(cpu[kt + i], 4096u);
        memset(escrita, 0, sizeof escrita); g.hilos = 0;
        const struct pc_vista z[3] = { { F, (uint32_t)kt, 16 }, { F, (uint32_t)ko, 256 }, { F, (uint32_t)kd, np } }; uint32_t b, us; const uint32_t *P = pf_programa(tab, &b); struct pm_res s;
        const int r = pc_calcula(&a, &c, P, b, z, 3, (uint32_t)(ow + 15) / 16u, (uint32_t)oh, 100000u, 0, &s, &us); int q = 0, f = 0;
        CK(r == 0 && !g.errores, "calcular: %d (%s); %s", r, pc_motivo(r), g.que ? g.que : "-"); CK(us == 1000u && s.mhz == 300u, "la hora y los MHz: %u, %u", us, s.mhz);
        CK(g.hilos == (uint32_t)((ow + 15) / 16 * oh), "los hilos: %u", g.hilos);
        for (uint32_t i = 0; i < np; i++) sincro(cpu[kd + (int)i], 4096u);
        for (int y = 0; y < oh; y++) for (int x = 0; x < ow; x++) { const int i = y * paso + x; q += cpu[kd + i / 1024][i % 1024] != pf_punto(tab, S, x, y); }
        for (int i = 0; i < NP; i++) f += escrita[i] && (i < kd || i >= kd + (int)np);
        CK(!q && !f, "la imagen hecha con ordenes: %d puntos mal, %d paginas de otro escritas", q, f);
    }
    { struct pm_res s; const struct pc_vista z = { F, 0, 5000 }; CK(pc_calcula(&a, &c, PROG_FILTRO_CRT, 16, &z, 1, 1, 1, 1000, 0, &s, 0) == PC_SIN_SITIO, "demasiadas paginas"); CK(pc_calcula(&a, &c, PROG_FILTRO_CRT, 1 << 20, &z, 1, 1, 1, 1000, 0, &s, 0) == PC_SIN_SITIO, "un programa enorme"); }
    CK(pc_puede(0x59178086u) && pc_puede(0x19168086u) && !pc_puede(0x59028086u) && !pc_puede(0x59171002u) && !pc_puede(0x59268086u), "en cuales");
    for (int r = -27; r <= 0; r++) CK(pc_motivo(r)[0], "motivo %d", r);
    printf("test_intel_calculo_1623: %d comprobaciones, %d fallos\n", total, fallos);
    return fallos != 0;
}
