/* SOMA_1623_INTEL_CALCULO: programas propios en los nucleos de la grafica Intel de generacion 9.
 *
 * El 1620 pregunto si los motores cumplen una orden; en el T480s la cumplen los dos. Esto es lo siguiente: que el motor 3D ejecute un PROGRAMA,
 * por el camino de calculo, que es el mas corto: sin triangulos ni camaras. Se le dice cuantas veces ejecutarlo (en filas y columnas), donde esta y
 * que memorias ve; el motor lo reparte entre sus 24 nucleos, siete hilos en cada uno y 16 puntos por hilo.
 *
 * Los programas (pc_intel_programas.h) se escriben en GLSL (src/arch/x86_64/eu) y se traducen UNA vez, al hacer SOMA y en el PC, con
 * tools/eu_compila.py; SOMA lleva dentro solo el resultado. Aqui se les da lo que necesitan:
 *   - una tabla de paginas propia: el programa solo alcanza las memorias que se le pasan. Una direccion mala no llega a nada de SOMA;
 *   - las ordenes: poner el motor en modo de calculo, las direcciones de base, los hilos, el programa, y "empieza";
 *   - al acabar, sacar de las caches de la grafica lo escrito, y el sello.
 * La memoria se lee y se escribe sin pasar por la cache del procesador (entrada 2 de las reglas de cache de la grafica, que se pone aqui): el panel
 * lee de la memoria. Por eso lo que escribe el procesador hay que bajarlo antes, y lo que lee, volver a cargarlo.
 *
 * Nada se da por bueno: pc_intel_calculo_prueba hace dos imagenes con la grafica y las compara, punto a punto, con las del procesador.
 * Ordenes y formatos: manuales publicos de Intel para la generacion 9 (volumenes 2a, 2c, 2d, 5 y 7). */
#include "pc_intel_calculo.h"
#include "pc_intel_programas.h"

#ifndef PAG
#define PAG 4096u
#endif
#define VA_CTL    0x00200000u                                          /* donde ve la grafica cada cosa: lo suyo... */
#define VA_ZONA   0x01000000u                                          /* ...y las memorias del programa, de 16 en 16 MiB */
#define O_MANDOS  0x000u                                               /* en las paginas de control: las ordenes */
#define O_LISTA   0x1000u                                              /* la lista de memorias, sus descripciones de 64 en 64 bytes */
#define O_CONST   0x1400u
#define O_DESC    0x1480u
#define O_HORA    0x1500u                                              /* aqui anota la grafica cuando empieza y cuando acaba */
#define O_PROG    0x2000u
#define PROG_MAX  (2u * PAG - 256u)
#define REGLA     (2u << 1)                                            /* la entrada 2 de las reglas de cache, como la piden las ordenes */
#define MASC(b)   ((uint32_t)(b) << 16 | (uint32_t)(b))
#define LRI(n)    (0x22u << 23 | (2u * (n) - 1u))
#define TUBO_     0x7A000004u                                          /* PIPE_CONTROL: vaciar, esperar, anotar */
#define T_ESPERA  (1u << 20)
#define T_SACA    (1u << 20 | 1u << 12 | 1u << 5 | 1u)                 /* esperar y sacar a la memoria lo de las caches: color, datos y profundidad */
#define T_OLVIDA  (1u << 20 | 1u << 11 | 1u << 10 | 1u << 3 | 1u << 2) /* esperar y olvidar lo leido: programas, imagenes, constantes y descripciones */
#define T_COMUN   (1u << 24)                                           /* lo que se anota va por la tabla comun */

int pc_puede(uint32_t id)
{
    const uint32_t d = id >> 16;
    return (id & 0xFFFFu) == 0x8086u && ((d >> 4) == 0x191u || (d >> 4) == 0x591u || d == 0x3EA0u || d == 0x3E92u || d == 0x3E9Bu || d == 0x9B41u);
}
const char *pc_motivo(int r)
{
    switch (r) {
    case 0: return "igual que el procesador, punto a punto";
    case PC_SIN_SITIO: return "no cabe";
    case PC_OCUPADO: return "ocupada con otra cosa";
    case PC_DISTINTO: return "ejecuta el programa, pero no sale lo mismo";
    case PC_NUCLEOS: return "esta grafica no tiene los 24 nucleos para los que esta hecho";
    default: return pm_motivo(r);
    }
}
struct esc { volatile uint32_t *q; uint32_t n; };
static void e1(struct esc *e, uint32_t v) { e->q[e->n++] = v; }
static void tubo(struct esc *e, uint32_t que, uint32_t dir, uint32_t dato) { e1(e, TUBO_); e1(e, que); e1(e, dir); e1(e, 0); e1(e, dato); e1(e, 0); }
int pc_calcula(const struct pi_acceso *a, const struct pc_mem *c, const uint32_t *prog, uint32_t bytes, const struct pc_vista *z, int nz, uint32_t gx, uint32_t gy, uint32_t tope_us, void (*cede)(void), struct pm_res *s, uint32_t *us_gpu)
{
    const struct pm_mem *m = c->m; int np = 0; static uint32_t vez; const uint32_t sello = 0xCA1C0000u | (++vez & 0xFFFFu);
    *s = (struct pm_res){ 0 }; if (us_gpu) *us_gpu = 0;
    if (!prog || !bytes || (bytes & 15u) || bytes > PROG_MAX || nz < 1 || nz > PC_ZONAS || !gx || !gy || gx > 4096u || gy > 4096u) return s->r = PC_SIN_SITIO;
    /* su tabla de paginas: lo de control y cada memoria; lo demas, nada */
    pm_directorio_limpia(m);
    for (int i = -1; i < nz; i++) {
        const uint32_t n = i < 0 ? PC_CTL_N : z[i].paginas, va = i < 0 ? VA_CTL : VA_ZONA * (uint32_t)(i + 1);
        if (!n || n > VA_ZONA / PAG || np + (int)((n + 511u) / 512u) > PC_PT_N) return s->r = PC_SIN_SITIO;
        for (uint32_t k = 0; k < n; k += 512u, np++) {
            pm_directorio(m, va + k * PAG, c->pt_fis[np]);
            for (uint32_t j = 0; j < 512u; j++) { const uint64_t v = k + j < n ? (i < 0 ? c->ctl_fis[k + j] : z[i].fis[z[i].desde + k + j]) | 3u : 0; c->pt[np][2u * j] = (uint32_t)v; c->pt[np][2u * j + 1u] = (uint32_t)(v >> 32); }
            m->a_memoria(c->pt[np], PAG);
        }
    }
    /* las memorias del programa: bloques de bytes sin formato */
    volatile uint32_t *l = c->ctl[O_LISTA / PAG];
    for (uint32_t j = 0; j < PAG / 4u; j++) l[j] = 0;
    for (int i = 0; i < nz; i++) {
        const uint32_t d = 0x40u * (uint32_t)(i + 1), b = z[i].paginas * PAG - 1u; volatile uint32_t *q = l + d / 4u;
        l[i] = O_LISTA + d;
        q[0] = 4u << 29 | 0x1FFu << 18 | 1u << 16 | 1u << 14; q[1] = REGLA << 24;
        q[2] = ((b >> 7) & 0x3FFFu) << 16 | (b & 0x7Fu); q[3] = (b >> 21) << 21; q[7] = 1u << 16;
        q[8] = VA_ZONA * (uint32_t)(i + 1);
    }
    { volatile uint32_t *q = l + (O_DESC - O_LISTA) / 4u; q[0] = VA_CTL + O_PROG; q[4] = O_LISTA | (uint32_t)nz; q[5] = 1u << 16; q[6] = 1u; }
    for (uint32_t j = 0; j < 2u * PAG / 4u; j++) c->ctl[O_PROG / PAG + j / 1024u][j % 1024u] = j < bytes / 4u ? prog[j] : 0;
    /* las ordenes */
    struct esc e = { c->ctl[0], 0 };
    for (uint32_t j = 0; j < PAG / 4u; j++) e.q[j] = 0;
    e1(&e, 0x780E0000u); e1(&e, 0);                                    /* Intel lo pide antes de dejar el modo de dibujo */
    tubo(&e, T_SACA, 0, 0); tubo(&e, T_OLVIDA, 0, 0);
    e1(&e, 0x69040302u);                                               /* el motor, en modo de calculo */
    tubo(&e, T_SACA, 0, 0);
    e1(&e, 0x61010011u);                                               /* las direcciones de base: todo desde cero, menos la lista de memorias */
    e1(&e, REGLA << 4 | 1u); e1(&e, 0); e1(&e, REGLA << 16);
    e1(&e, VA_CTL | REGLA << 4 | 1u); e1(&e, 0);
    for (int i = 0; i < 3; i++) { e1(&e, REGLA << 4 | 1u); e1(&e, 0); }
    for (int i = 0; i < 4; i++) e1(&e, 0xFFFFF001u);
    e1(&e, REGLA << 4); e1(&e, 0); e1(&e, 0);
    tubo(&e, T_OLVIDA, 0, 0); tubo(&e, T_ESPERA | 1u << 5, 0, 0);
    e1(&e, 0x70000007u); e1(&e, 0); e1(&e, 0); e1(&e, 167u << 16 | 2u << 8 | 1u << 7); e1(&e, 0); e1(&e, 2u << 16 | 2u); e1(&e, 0); e1(&e, 0); e1(&e, 0);   /* los hilos */
    e1(&e, 0x70010002u); e1(&e, 0); e1(&e, 64u); e1(&e, VA_CTL + O_CONST);      /* constantes: no se usan, pero se cargan */
    e1(&e, 0x70020002u); e1(&e, 0); e1(&e, 32u); e1(&e, VA_CTL + O_DESC);       /* el programa y su lista */
    tubo(&e, T_ESPERA | 3u << 14, VA_CTL + O_HORA, 0);                          /* la hora, antes */
    e1(&e, 0x7105000Du); e1(&e, 0); e1(&e, 0); e1(&e, 0); e1(&e, 1u << 30);     /* y a trabajar: de 16 en 16 puntos */
    e1(&e, 0); e1(&e, 0); e1(&e, gx); e1(&e, 0); e1(&e, 0); e1(&e, gy); e1(&e, 0); e1(&e, 1u); e1(&e, 0xFFFFu); e1(&e, 0xFFFFFFFFu);
    e1(&e, 0x70040000u); e1(&e, 0);
    tubo(&e, T_SACA, 0, 0);
    tubo(&e, T_ESPERA | 3u << 14, VA_CTL + O_HORA + 8u, 0);                     /* y despues */
    e1(&e, 0x05000000u);
    for (int i = 0; i < PC_CTL_N; i++) m->a_memoria(c->ctl[i], PAG);
    /* en el anillo, lo que solo puede ir ahi: reglas de cache, arreglos del silicio que pide Intel y el reparto de la cache de nivel 3 */
    struct esc r = { m->p[PM_ANILLO], 0 };
    for (uint32_t j = 0; j < PAG / 4u; j++) r.q[j] = 0;
    r.n = 2;
    tubo(&r, 0, 0, 0);
    tubo(&r, T_OLVIDA | 1u << 18 | 1u << 14 | T_COMUN, pm_ggtt(PM_SELLO) + 32u, 0);   /* y olvidar la tabla de paginas de la vez anterior */
    e1(&r, LRI(5u));
    e1(&r, 0xC808u); e1(&r, 0x9u); e1(&r, 0xB024u); e1(&r, 0x00100030u);        /* entrada 2: con la cache de nivel 3 y sin la del procesador */
    e1(&r, 0xE4F0u); e1(&r, MASC(1u << 15 | 1u << 8)); e1(&r, 0x7300u); e1(&r, MASC(1u << 15 | 1u << 5 | 1u << 4)); e1(&r, 0xE180u); e1(&r, MASC(1u << 13));
    tubo(&r, T_SACA, 0, 0); e1(&r, LRI(1u)); e1(&r, 0x7034u); e1(&r, 0x60000060u);
    e1(&r, 0x31u << 23 | 1u << 8 | 1u); e1(&r, VA_CTL + O_MANDOS); e1(&r, 0);   /* las ordenes de arriba, por la tabla propia */
    tubo(&r, T_SACA | 1u << 14 | T_COMUN, pm_ggtt(PM_SELLO), sello);
    if (r.n & 1u) e1(&r, 0);
    if (pm_ejecuta(a, m, PM_3D, r.n * 4u, sello, tope_us, cede, s) == 0 && us_gpu) { volatile uint32_t *t = l + (O_HORA - O_LISTA) / 4u; m->a_memoria(t, 64u); *us_gpu = (t[2] - t[0]) / 12u; }   /* su reloj va a 12 MHz */
    return s->r;
}

/* ---------------------------------------------------------------- los modos de imagen de Consolas
 * La tabla que leen los programas: 16 numeros de cabecera, cuatro por columna, cuatro por fila y el perfil de la linea de barrido. Son las mismas
 * cuentas que src/apps/emu_filtro.c, y tests/test_intel_calculo_1623.c las compara con las suyas en todos los modos y en muchos tamanos */
enum { P_NITIDA = 0, P_LINEAS = 2, P_CRT = 3, P_LCD = 4 };             /* EF_* de emu_filtro.h */
static const uint8_t PF_PERFIL[32] = { 120, 140, 160, 178, 195, 210, 222, 232, 240, 246, 251, 254, 255, 255, 255, 255,
                                       255, 255, 255, 255, 254, 251, 246, 240, 232, 222, 210, 195, 178, 160, 140, 120 };
static int acota(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
int pf_modo(int modo) { return modo == P_NITIDA || modo == P_LINEAS || modo == P_CRT || modo == P_LCD; }
int pf_prepara(int32_t *t, int modo, int w, int h, int st, int ow, int oh, int paso)
{
    if (!t || !pf_modo(modo) || w < 1 || h < 1 || st < w || w > 1024 || h > 1024 || ow < 8 || oh < 8 || paso < ow || (uint32_t)(4 + ow + oh + 8) > PF_TABLA_N) return -1;
    const int32_t cab[16] = { w, h, st, ow, oh, paso, 0, 0, ow, ow + oh, modo, 0, 0, 0, 0, 0 };
    for (int i = 0; i < 16; i++) t[i] = cab[i];
    int ant = 0;
    for (int eje = 0; eje < 2; eje++) {
        const int n = eje ? oh : ow, org = eje ? h : w; int32_t *q = t + 16 + (eje ? 4 * ow : 0);
        for (int i = 0; i < n; i++, q += 4) {
            const int32_t c = (int32_t)(((int64_t)(2 * i + 1) * org * 65536) / (2 * n)) - 32768, p = (int32_t)(((int64_t)(2 * i + 1 - n) * 32768) / n);
            const int32_t p2 = (int32_t)(((int64_t)p * p) >> 15), p4 = (int32_t)(((int64_t)p2 * p2) >> 15), cerca = acota((c + 32768) >> 16, 0, org - 1);
            q[0] = p; q[1] = 32768 + ((p2 * 1311) >> 15); q[2] = 4096 - ((p4 * 1100) >> 15);
            int brillo = 256;
            if (modo == P_LINEAS && eje) { const int f = ((c + 32768) >> 8) & 255; brillo = f < 150 ? 256 : f < 190 ? 190 : 110; }
            q[3] = eje ? cerca : i % 3 | cerca << 2;
            if (modo == P_LCD && i && cerca != ant && n >= 2 * org) q[-1] = (q[-1] & 0xFFFF) | 170 << 16;   /* la rejilla: el ultimo punto antes de cambiar de origen */
            q[3] |= brillo << 16; ant = cerca;
        }
        if (modo == P_LCD && eje && n >= 2 * org) q[-1] = (q[-1] & 0xFFFF) | 170 << 16;   /* y la ultima fila (la de despues cuenta como otra) */
    }
    for (int i = 0; i < 32; i++) t[16 + 4 * (ow + oh) + i] = PF_PERFIL[i];
    return 0;
}
const uint32_t *pf_programa(const int32_t *t, uint32_t *bytes)
{
    if (t[10] == P_CRT) { *bytes = sizeof PROG_FILTRO_CRT; return PROG_FILTRO_CRT; }
    *bytes = sizeof PROG_FILTRO_REJA; return PROG_FILTRO_REJA;
}
uint32_t pf_punto(const int32_t *t, const uint32_t *s, int x, int y)
{
    const int32_t *c = t + 16 + 4 * (t[7] + x), *f = t + 16 + 4 * (t[8] + y); const int w = t[0], h = t[1], st = t[2];
    if (t[10] != P_CRT) {
        const uint32_t p = s[(f[3] & 0xFFFF) * st + (c[3] >> 2 & 0x3FFF)], m = (uint32_t)((c[3] >> 16) < (f[3] >> 16) ? c[3] >> 16 : f[3] >> 16);
        return ((((p & 0xFF00FFu) * m) >> 8) & 0xFF00FFu) | ((((p & 0x00FF00u) * m) >> 8) & 0x00FF00u);
    }
    const int32_t ux = (c[0] * f[1]) >> 15, uy = (f[0] * c[1]) >> 15;
    if (ux <= -32768 || ux >= 32768 || uy <= -32768 || uy >= 32768) return 0;
    const int32_t sx = (ux + 32768) * w - 32768, sy = (uy + 32768) * h; int x0 = sx >> 16; uint32_t fx = (uint32_t)(sx >> 8) & 255u;
    if (sx < 0) { x0 = 0; fx = 0; }
    const int x1 = x0 + 1 < w ? x0 + 1 : w - 1; if (x0 >= w) x0 = w - 1;
    const uint32_t *o = s + acota(sy >> 16, 0, h - 1) * st; const uint32_t A = o[x0], B = o[x1], g = 256u - fx;
    const uint32_t p = ((((A & 0xFF00FFu) * g + (B & 0xFF00FFu) * fx) >> 8) & 0xFF00FFu) | ((((A & 0x00FF00u) * g + (B & 0x00FF00u) * fx) >> 8) & 0x00FF00u);
    const uint32_t m = ((uint32_t)t[16 + 4 * t[9] + ((sy >> 11) & 31)] * (((uint32_t)f[2] * (uint32_t)c[2]) >> 12)) >> 12, alto = (m * 358u) >> 8, bajo = (m * 270u) >> 8; const int k = c[3] & 3;
    const uint32_t R = ((p >> 16 & 255u) * (k == 0 ? alto : bajo)) >> 8, G = ((p >> 8 & 255u) * (k == 1 ? alto : bajo)) >> 8, Z = ((p & 255u) * (k == 2 ? alto : bajo)) >> 8;
    return (R > 255u ? 255u : R) << 16 | (G > 255u ? 255u : G) << 8 | (Z > 255u ? 255u : Z);
}

/* ---------------------------------------------------------------- SOMA_1625_VIDEO_GRAFICA: los colores del video (BT.601, rango de video), como
 * vp_yuv_a_xrgb en src/user/vplay/vp_vdec.c */
static int tope255(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
uint32_t pv_punto(const uint8_t *f, int w, int h, int x, int y)
{
    const int cw = (w + 1) / 2, n = w * h, c = (y >> 1) * cw + (x >> 1), a = 298 * ((int)f[y * w + x] - 16) + 128, u = (int)f[n + c] - 128, v = (int)f[n + cw * ((h + 1) / 2) + c] - 128;
    return (uint32_t)tope255((a + 409 * v) >> 8) << 16 | (uint32_t)tope255((a - 100 * u - 208 * v) >> 8) << 8 | (uint32_t)tope255((a + 516 * u) >> 8);
}
void pv_prepara(int32_t *t, int w, int h, int paso) { const int cw = (w + 1) / 2; for (int i = 0; i < 16; i++) t[i] = 0; t[0] = w; t[1] = h; t[2] = paso; t[3] = w * h; t[4] = w * h + cw * ((h + 1) / 2); t[5] = cw; }
const uint32_t *pv_programa(uint32_t *bytes) { *bytes = sizeof PROG_VIDEO_YUV; return PROG_VIDEO_YUV; }

#ifndef PC_INTEL_PRUEBA
#include "pmm.h"
#include "mem.h"
#include "thread.h"
#include "soma_str.h"
#include "pci.h"
extern uint64_t tsc_ticks_per_ms;
#define TAB_PAG  (PF_TABLA_N * 16u / PAG)
#define ORI_PAG  300u                                                  /* la imagen del juego: hasta 640x480 */
static struct pc_mem g_c; static uint64_t g_tab[TAB_PAG], g_ori[ORI_PAG]; static int32_t *g_t; static uint32_t *g_ant; static int g_ant_w, g_ant_h, g_lista;
static uint64_t pf_reloj(void) { uint32_t a, d; __asm__ volatile ("rdtsc" : "=a"(a), "=d"(d)); return (uint64_t)d << 32 | a; }
static uint32_t pf_us(uint64_t t0) { return tsc_ticks_per_ms ? (uint32_t)((pf_reloj() - t0) * 1000u / tsc_ticks_per_ms) : 0; }
static void duerme(void) { thread_sleep(1); }
static int pagina(uint64_t *f) { const uintptr_t x = pmm_alloc_frame(); if (!x) return -1; *f = x; for (uint32_t i = 0; i < PAG / 4u; i++) ((volatile uint32_t *)x)[i] = 0; g_c.m->a_memoria((volatile void *)x, PAG); return 0; }
/* lo del procesador, a la memoria sin pasar por la cache (las paginas de destino nunca estan en ella) */
static void a_paginas(const uint64_t *f, const uint32_t *s, uint32_t palabras)
{
    for (uint32_t i = 0; i < palabras; i++) __asm__ volatile ("movnti %1, %0" : "=m"(((volatile uint32_t *)(uintptr_t)f[i / 1024u])[i % 1024u]) : "r"(s[i]));
}
static int lista(void)                                                 /* la memoria de los programas, una vez: no se devuelve (los motores podrian escribir en ella) */
{
    int r; if (g_lista) return g_lista < 0 ? g_lista : 0;
    if (!pc_puede(pci_config_read32(0, 2, 0, 0x00))) return g_lista = PC_NUCLEOS;
    if (!(g_c.m = pc_intel_motor_mem(&r))) return r;
    g_t = (int32_t *)kmalloc(PF_TABLA_N * 16u); if (!g_t) return PI_SITIO;
    for (int i = 0; i < PC_CTL_N; i++) { if (pagina(&g_c.ctl_fis[i])) return g_lista = PI_SITIO; g_c.ctl[i] = (volatile uint32_t *)(uintptr_t)g_c.ctl_fis[i]; }
    for (int i = 0; i < PC_PT_N; i++) { if (pagina(&g_c.pt_fis[i])) return g_lista = PI_SITIO; g_c.pt[i] = (volatile uint32_t *)(uintptr_t)g_c.pt_fis[i]; }
    for (uint32_t i = 0; i < TAB_PAG; i++) if (pagina(&g_tab[i])) return g_lista = PI_SITIO;
    for (uint32_t i = 0; i < ORI_PAG; i++) if (pagina(&g_ori[i])) return g_lista = PI_SITIO;
    g_lista = 1; return 0;
}
static volatile int g_ocupado;                                         /* un programa cada vez: la partida y pantalla motor pueden coincidir */
static int filtra_(int modo, const uint32_t *px, int w, int h, int st, int ow, int oh, int paso, const uint64_t *dst, uint32_t desde, uint32_t paginas, struct pm_res *s, uint32_t *us_gpu)
{
    static int puesta[7]; const int pide[7] = { modo + 1, w, h, ow, oh, paso, 1 }; int r = lista(), igual = 1;
    *s = (struct pm_res){ 0 }; *us_gpu = 0;
    if (r) return r;
    if (w < 1 || h < 1 || (uint32_t)(w * h) > ORI_PAG * 1024u || (uint64_t)paso * (uint32_t)oh * 4u > (uint64_t)paginas * PAG) return PC_SIN_SITIO;
    for (int i = 0; i < 7; i++) igual &= puesta[i] == pide[i];
    if (!igual) {
        puesta[6] = 0;
        if (pf_prepara(g_t, modo, w, h, w, ow, oh, paso) != 0) return PC_SIN_SITIO;
        a_paginas(g_tab, (const uint32_t *)g_t, 16u + 4u * (uint32_t)(ow + oh + 8));
        for (int i = 0; i < 7; i++) puesta[i] = pide[i];
    }
    if (modo == P_LCD) {                                               /* la estela: cada punto, 3/4 de ahora y 1/4 del de antes. Son pocos: la hace el procesador */
        if (!g_ant && !(g_ant = (uint32_t *)kmalloc(ORI_PAG * PAG))) return PI_SITIO;
        const int hay = g_ant_w == w && g_ant_h == h; g_ant_w = w; g_ant_h = h;
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
            const uint32_t c = px[y * st + x], i = (uint32_t)(y * w + x), A = g_ant[i];
            const uint32_t v = hay ? ((((c & 0xFF00FFu) * 192u + (A & 0xFF00FFu) * 64u) >> 8) & 0xFF00FFu) | ((((c & 0x00FF00u) * 192u + (A & 0x00FF00u) * 64u) >> 8) & 0x00FF00u) : c;
            g_ant[i] = c; __asm__ volatile ("movnti %1, %0" : "=m"(((volatile uint32_t *)(uintptr_t)g_ori[i / 1024u])[i % 1024u]) : "r"(v));
        }
    } else for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { const uint32_t i = (uint32_t)(y * w + x); __asm__ volatile ("movnti %1, %0" : "=m"(((volatile uint32_t *)(uintptr_t)g_ori[i / 1024u])[i % 1024u]) : "r"(px[y * st + x])); }
    __asm__ volatile ("sfence" ::: "memory");
    uint32_t b; const uint32_t *prog = pf_programa(g_t, &b);
    const struct pc_vista z[3] = { { g_tab, 0, TAB_PAG }, { g_ori, 0, ORI_PAG }, { dst, desde, paginas } };
    return pc_calcula(pc_intel_acceso(), &g_c, prog, b, z, 3, ((uint32_t)ow + 15u) / 16u, (uint32_t)oh, 60000u, duerme, s, us_gpu);
}
static int filtra(int modo, const uint32_t *px, int w, int h, int st, int ow, int oh, int paso, const uint64_t *dst, uint32_t desde, uint32_t paginas, struct pm_res *s, uint32_t *us_gpu)
{
    *s = (struct pm_res){ 0 }; *us_gpu = 0;
    if (__atomic_exchange_n(&g_ocupado, 1, __ATOMIC_ACQUIRE)) return PC_OCUPADO;
    const int r = filtra_(modo, px, w, h, st, ow, oh, paso, dst, desde, paginas, s, us_gpu);
    __atomic_store_n(&g_ocupado, 0, __ATOMIC_RELEASE);
    return r;
}
int pc_intel_filtra(int modo, const uint32_t *px, int w, int h, int st, int ow, int oh, int paso, const uint64_t *dst, uint32_t desde, uint32_t paginas, uint32_t *us, uint32_t *us_gpu)
{
    struct pm_res s; uint32_t g; const uint64_t t0 = pf_reloj(); const int r = filtra(modo, px, w, h, st, ow, oh, paso, dst, desde, paginas, &s, &g);
    if (us) *us = pf_us(t0);
    if (us_gpu) *us_gpu = g;
    return r;
}
static int g_bien;
int pc_intel_calculo_bien(void) { return g_bien; }
/* ---- SOMA_1625_VIDEO_GRAFICA */
#define VID_PAG ((1920u * 1088u * 3u / 2u + PAG - 1u) / PAG)
static uint64_t *g_vid, g_vt; static int g_vlista;
static int video_(const uint8_t *yuv, int w, int h, int paso, const uint64_t *dst, uint32_t desde, uint32_t paginas, struct pm_res *s, uint32_t *us_gpu)
{
    int r = lista(); const uint32_t n = (uint32_t)(w * h + 2 * ((w + 1) / 2) * ((h + 1) / 2));
    if (r) return r;
    if (w < 16 || h < 16 || n > VID_PAG * PAG || paso < w || (uint64_t)paso * (uint32_t)h * 4u > (uint64_t)paginas * PAG) return PC_SIN_SITIO;
    if (!g_vlista) {                                                   /* 3 MB: hasta el primer video no se piden, y no se devuelven */
        g_vlista = -1; g_vid = (uint64_t *)kmalloc(VID_PAG * 8u); if (!g_vid || pagina(&g_vt)) return PI_SITIO;
        for (uint32_t i = 0; i < VID_PAG; i++) if (pagina(&g_vid[i])) return PI_SITIO;
        g_vlista = 1;
    }
    if (g_vlista < 0) return PI_SITIO;
    int32_t t[16]; pv_prepara(t, w, h, paso); a_paginas(&g_vt, (const uint32_t *)t, 16u);
    for (uint32_t i = 0; i < n; i += PAG) {                            /* de ocho en ocho bytes, sin pasar por la cache */
        volatile uint64_t *d = (volatile uint64_t *)(uintptr_t)g_vid[i / PAG]; const uint32_t c = n - i < PAG ? n - i : PAG; uint32_t j = 0; uint64_t v;
        for (; j + 8u <= c; j += 8u) { __builtin_memcpy(&v, yuv + i + j, 8); __asm__ volatile ("movnti %1, %0" : "=m"(d[j / 8u]) : "r"(v)); }
        if (j < c) { v = 0; __builtin_memcpy(&v, yuv + i + j, c - j); __asm__ volatile ("movnti %1, %0" : "=m"(d[j / 8u]) : "r"(v)); }
    }
    __asm__ volatile ("sfence" ::: "memory");
    uint32_t b; const uint32_t *prog = pv_programa(&b); const struct pc_vista z[3] = { { &g_vt, 0, 1 }, { g_vid, 0, VID_PAG }, { dst, desde, paginas } };
    return pc_calcula(pc_intel_acceso(), &g_c, prog, b, z, 3, ((uint32_t)w + 15u) / 16u, (uint32_t)h, 60000u, duerme, s, us_gpu);
}
static int video(const uint8_t *yuv, int w, int h, int paso, const uint64_t *dst, uint32_t desde, uint32_t paginas, struct pm_res *s, uint32_t *us_gpu)
{
    *s = (struct pm_res){ 0 }; *us_gpu = 0;
    if (__atomic_exchange_n(&g_ocupado, 1, __ATOMIC_ACQUIRE)) return PC_OCUPADO;
    const int r = video_(yuv, w, h, paso, dst, desde, paginas, s, us_gpu);
    __atomic_store_n(&g_ocupado, 0, __ATOMIC_RELEASE);
    return r;
}
int pc_intel_video(const uint8_t *yuv, int w, int h, int paso, const uint64_t *dst, uint32_t desde, uint32_t paginas, uint32_t *us, uint32_t *us_gpu)
{
    struct pm_res s; uint32_t g; const uint64_t t0 = pf_reloj(); const int r = video(yuv, w, h, paso, dst, desde, paginas, &s, &g);
    if (us) *us = pf_us(t0);
    if (us_gpu) *us_gpu = g;
    return r;
}
uint32_t pc_intel_calculo_prueba(char *o, uint32_t cap)
{
    g_bien = 0;
    static const struct { const char *n; int modo, w, h, ow, oh; } P[4] = { { "calculo, modo LCD 640x480", P_LCD, 320, 224, 640, 480 }, { "calculo, modo CRT 1440x1080", P_CRT, 320, 224, 1440, 1080 }, { "calculo, modo CRT 1920x1080", P_CRT, 256, 240, 1920, 1080 }, { "calculo, colores de un video 1920x1080", -1, 1920, 1080, 1920, 1080 } };
    uint32_t p = 0; const uint32_t np = 1920u * 1080u * 4u / PAG + 1u; int r = lista();
    if (!cap) return 0;
    o[0] = 0;
    if (r) { soma_str_put(o, cap, &p, "calculo: "); soma_str_put(o, cap, &p, pc_motivo(r)); soma_str_put(o, cap, &p, "\n"); return p; }
    uint64_t *d = (uint64_t *)kmalloc(np * 8u); uint32_t *s = (uint32_t *)kmalloc(1920u * 1080u * 3u / 2u), n = 0, malo = 0;
    if (!d || !s) { if (d) kfree(d); if (s) kfree(s); soma_str_put(o, cap, &p, "calculo: sin memoria\n"); return p; }
    while (n < np && pagina(&d[n]) == 0) n++;
    for (uint32_t i = 0, v = 1; i < 1920u * 1080u * 3u / 8u; i++) { v = v * 1664525u + 1013904223u; s[i] = i & 64u ? (v >> 8) & 0xFFFFFFu : (i % 320u) * 0x10101u >> 1; }
    for (int k = 0; k < 4 && n == np; k++) {
        struct pm_res q; uint32_t g, mal = 0, px = 0, py = 0; const int ow = P[k].ow, oh = P[k].oh;
        for (uint32_t i = 0; i < np; i++) { for (uint32_t j = 0; j < 1024u; j++) ((volatile uint32_t *)(uintptr_t)d[i])[j] = 0x0BADC0DEu; g_c.m->a_memoria((volatile void *)(uintptr_t)d[i], PAG); }
        g_ant_w = 0;
        const uint64_t t0 = pf_reloj(); r = P[k].modo < 0 ? video((const uint8_t *)s, ow, oh, ow, d, 0, np, &q, &g) : filtra(P[k].modo, s, P[k].w, P[k].h, P[k].w, ow, oh, ow, d, 0, np, &q, &g); const uint32_t us = pf_us(t0); uint32_t ucpu = 0;
        if (!r) {
            for (uint32_t i = 0; i < np; i++) g_c.m->a_memoria((volatile void *)(uintptr_t)d[i], PAG);
            const uint64_t t1 = pf_reloj();
            for (int y = 0; y < oh; y++) for (int x = 0; x < ow; x++) { const uint32_t i = (uint32_t)(y * ow + x); if (((volatile uint32_t *)(uintptr_t)d[i / 1024u])[i % 1024u] != (P[k].modo < 0 ? pv_punto((const uint8_t *)s, ow, oh, x, y) : pf_punto(g_t, s, x, y))) { if (!mal++) { px = (uint32_t)x; py = (uint32_t)y; } } }
            ucpu = pf_us(t1); if (mal) r = PC_DISTINTO;
        }
        malo |= r != 0;
        soma_str_put(o, cap, &p, P[k].n); soma_str_put(o, cap, &p, ": "); soma_str_put(o, cap, &p, pc_motivo(r));
        if (!r) { soma_str_put(o, cap, &p, "; la grafica ha tardado "); soma_str_put_dec(o, cap, &p, g); soma_str_put(o, cap, &p, " us (todo, "); soma_str_put_dec(o, cap, &p, us); soma_str_put(o, cap, &p, ") a "); soma_str_put_dec(o, cap, &p, q.mhz);
                  soma_str_put(o, cap, &p, " MHz; un nucleo del procesador, "); soma_str_put_dec(o, cap, &p, ucpu); soma_str_put(o, cap, &p, " us"); }
        if (mal) { soma_str_put(o, cap, &p, ": "); soma_str_put_dec(o, cap, &p, mal); soma_str_put(o, cap, &p, " puntos distintos, el primero en "); soma_str_put_dec(o, cap, &p, px); soma_str_put(o, cap, &p, ","); soma_str_put_dec(o, cap, &p, py); }
        if (r) { const uint32_t v[6] = { q.acthd, q.ipehr, q.eir, q.esr, q.rctl, q.estado }; static const char *const V[6] = { "\n    ACTHD ", " IPEHR ", " EIR ", " ESR ", " RESET_CTL ", " EXECLIST_STATUS " };
                 for (int i = 0; i < 6; i++) { char h[11] = "0x"; for (int j = 0; j < 8; j++) h[2 + j] = "0123456789abcdef"[(v[i] >> (28 - 4 * j)) & 15u]; h[10] = 0; soma_str_put(o, cap, &p, V[i]); soma_str_put(o, cap, &p, h); } }
        soma_str_put(o, cap, &p, "\n");
        if (r && r != PC_DISTINTO) break;
    }
    if (n < np) soma_str_put(o, cap, &p, "calculo: sin memoria\n");
    g_bien = !malo && n == np;
    if (!malo) for (uint32_t i = 0; i < n; i++) pmm_free_frame((uintptr_t)d[i]);   /* si algo ha ido mal, no: la grafica podria escribir aun en ellas */
    kfree(d); kfree(s);
    return p;
}
#endif
