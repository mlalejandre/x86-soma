/* SOMA_1620_INTEL_MOTOR: primer contacto con los motores de la grafica Intel de generacion 9 (orden `pantalla motor`).
 *
 * Hasta aqui SOMA solo le ha dicho a la grafica QUE memoria ensenar. Los motores son otra cosa: procesadores aparte que leen ordenes de la
 * memoria y pintan. El de copias (BCS) rellena y copia rectangulos; el 3D (RCS) ejecuta programas de sombreado. Todo lo de la fase G del
 * plan (filtro CRT, Modelado 3D, WebGL) depende de una pregunta que solo contesta el equipo de verdad: si se le manda una orden como dice
 * el manual, la cumple? Esto la hace, con lo minimo:
 *   1. despertar el motor (descansa casi siempre: lo dijo la sonda) y reiniciarlo, para no depender de como lo dejo el firmware;
 *   2. darle un contexto: una pagina de estado, un anillo de ordenes y una tabla de paginas propia con cuatro paginas de lienzo;
 *   3. mandar unas pocas ordenes: pintar un cuadrado de 64x64 (solo el de copias) y escribir un sello en memoria al acabar;
 *   4. esperar el sello, mirar el lienzo punto a punto, y reiniciarlo otra vez para que no quede nada en marcha.
 * No pinta nada en la pantalla ni toca el panel. Si no contesta, se apunta lo que dicen sus registros, que es lo que hace falta para
 * seguir. La memoria (132 KB) se pide la primera vez y NO se devuelve: si el motor se hubiera quedado a medias, podria escribir en ella.
 * Registros y formatos: manuales publicos de Intel para la generacion 9 (volumenes 2a, 2c, 2d y 7). */
#include "pc_intel_motor.h"

#define PAG 4096u
/* de cada motor, a partir de su base */
#define R_COLA    0x30u
#define R_ACTHD   0x74u
#define R_IPEHR   0x68u
#define R_ESTADO  0x80u                                                /* la pagina de estado */
#define R_HWSTAM  0x98u
#define R_MI      0x9Cu
#define R_EIR     0xB0u
#define R_ESR     0xB8u
#define R_REINI   0xD0u
#define R_ELSP    0x230u
#define R_EXEC    0x234u
#define R_MODO    0x29Cu
#define GDRST     0x941Cu
#define GFX_FLSH  0x101008u
#define PON(b)    ((uint32_t)(b) << 16 | (uint32_t)(b))                /* registros con mascara: el bit y su permiso */
#define QUITA(b)  ((uint32_t)(b) << 16)
/* ordenes */
#define MI_NADA   0u
#define MI_LRI(n) (0x22u << 23 | (2u * (n) - 1u) | 1u << 12)
#define MI_VACIA  (0x26u << 23 | 2u | 1u << 14)                        /* vaciar y escribir un dato (motor de copias) */
#define PINTA     (2u << 29 | 0x50u << 22 | 3u << 20 | 5u)             /* rellenar un rectangulo, cuatro bytes por punto */
#define TUBO      (3u << 29 | 3u << 27 | 2u << 24 | 4u)                /* lo mismo que MI_VACIA en el motor 3D */
#define SELLO     0x50A11620u

static const struct { uint32_t base, despierta, acuse, reinicio; } MOT[PM_N] = {
    { 0x22000u, 0xA188u, 0x130044u, 1u << 3 },                         /* copias: con el dominio comun despierto */
    { 0x02000u, 0xA278u, 0x000D84u, 1u << 1 },
};
static int hasta(const struct pi_acceso *a, uint32_t reg, uint32_t mascara, uint32_t valor, uint32_t us)
{
    for (uint32_t t = 0; (a->lee(a->ctx, reg) & mascara) != valor; t += 10u) { if (t >= us) return -1; a->espera_us(a->ctx, 10u); }
    return 0;
}
static int reinicia(const struct pi_acceso *a, int k)
{
    const uint32_t b = MOT[k].base;
    a->pon(a->ctx, b + R_REINI, PON(1u));                              /* "quiero reiniciarte": contesta cuando puede */
    const int listo = hasta(a, b + R_REINI, 2u, 2u, 2000u);
    a->pon(a->ctx, GDRST, MOT[k].reinicio);
    const int hecho = hasta(a, GDRST, MOT[k].reinicio, 0, 5000u);
    a->pon(a->ctx, b + R_REINI, QUITA(1u));
    return listo == 0 && hecho == 0 ? 0 : -1;
}
int pm_prepara(const struct pi_acceso *a, const struct pm_mem *m)
{
    for (uint32_t i = 0; i < PM_PAG; i++) { const uint64_t v = a->gtt(a->ctx, PM_GGTT / PAG + i); if ((v & 1u) && v != (m->fis[i] | 1u)) return PI_TABLA; }
    for (uint32_t i = 0; i < PM_PAG; i++) a->gtt_pon(a->ctx, PM_GGTT / PAG + i, m->fis[i] | 1u);
    a->pon(a->ctx, GFX_FLSH, 1u); (void)a->lee(a->ctx, GFX_FLSH);
    return 0;
}
uint32_t pm_ggtt(int pag) { return PM_GGTT + (uint32_t)pag * PAG; }
#define ggtt pm_ggtt
/* la tabla propia, vacia, y una tabla de 2 MiB en ella (SOMA_1623) */
void pm_directorio_limpia(const struct pm_mem *m) { for (uint32_t j = 0; j < PAG / 4u; j++) m->p[PM_PD][j] = m->p[PM_PD_VACIO][j] = 0; }
void pm_directorio(const struct pm_mem *m, uint32_t va, uint64_t tabla_fis) { const uint64_t v = tabla_fis | 3u; m->p[PM_PD][2u * (va >> 21)] = (uint32_t)v; m->p[PM_PD][2u * (va >> 21) + 1u] = (uint32_t)(v >> 32); }
/* el contexto: lo que el motor carga al empezar y guarda al acabar. La pagina 0 es suya; en la 1 van sus registros, como pares (registro,
 * valor) detras de una orden de cargarlos. Solo se rellenan los del anillo y los de la tabla de paginas; lo demas, a cero, es "nada" */
static void contexto(const struct pm_mem *m, int k, uint32_t cola)
{
    const uint32_t b = MOT[k].base;
    for (int i = 0; i < PM_CTX_N; i++) for (uint32_t j = 0; j < PAG / 4u; j++) m->p[PM_CTX + i][j] = 0;
    volatile uint32_t *r = m->p[PM_CTX + 1];
    const uint32_t A[14][2] = { { 0x244u, PON(1u << 3) | PON(1u) | QUITA(6u) },   /* sin volver solo a otro contexto; y no hay nada guardado que cargar */
        { 0x034u, 0 }, { 0x030u, cola }, { 0x038u, ggtt(PM_ANILLO) }, { 0x03Cu, 1u }, { 0x168u, 0 }, { 0x140u, 0 }, { 0x110u, 0 }, { 0x11Cu, 0 }, { 0x114u, 0 }, { 0x118u, 0 }, { 0x1C0u, 0 }, { 0x1C4u, 0 }, { 0x1C8u, 0 } };
    r[1] = MI_LRI(14u);
    for (uint32_t i = 0; i < 14u; i++) { r[2u + 2u * i] = b + A[i][0]; r[3u + 2u * i] = A[i][1]; }
    r[33] = MI_LRI(9u); r[34] = b + 0x3A8u; r[35] = 0;
    for (uint32_t i = 0; i < 4u; i++) {                                /* los cuatro directorios, del 3 al 0: el 0 es el nuestro; los demas, vacios */
        const uint64_t d = m->fis[i == 3u ? PM_PD : PM_PD_VACIO]; const uint32_t n = 3u - i;
        r[36u + 4u * i] = b + 0x274u + 8u * n; r[37u + 4u * i] = (uint32_t)(d >> 32); r[38u + 4u * i] = b + 0x270u + 8u * n; r[39u + 4u * i] = (uint32_t)d;
    }
}
static void tabla(const struct pm_mem *m)
{
    for (uint32_t j = 0; j < PAG / 4u; j++) m->p[PM_PT][j] = 0;
    pm_directorio_limpia(m); pm_directorio(m, PM_VA, m->fis[PM_PT]);
    for (uint32_t i = 0; i < PM_LIENZO_N; i++) { const uint64_t v = m->fis[PM_LIENZO + i] | 3u; const uint32_t e = ((PM_VA >> 12) & 511u) + i; m->p[PM_PT][2u * e] = (uint32_t)v; m->p[PM_PT][2u * e + 1u] = (uint32_t)(v >> 32); }
}
static uint32_t ordenes(const struct pm_mem *m, int k, uint32_t color)  /* bytes escritos en el anillo */
{
    volatile uint32_t *q = m->p[PM_ANILLO]; uint32_t n = 0;
    for (uint32_t j = 0; j < PAG / 4u; j++) q[j] = MI_NADA;
    q[n++] = MI_NADA; q[n++] = MI_NADA;
    if (k == PM_COPIAS) {
        q[n++] = PINTA; q[n++] = 3u << 24 | 0xF0u << 16 | PM_LADO * 4u; q[n++] = 0; q[n++] = PM_LADO << 16 | PM_LADO; q[n++] = PM_VA; q[n++] = 0; q[n++] = color;
        q[n++] = MI_VACIA; q[n++] = ggtt(PM_SELLO) | 1u << 2; q[n++] = 0; q[n++] = SELLO ^ color;
    } else { q[n++] = TUBO; q[n++] = 1u << 24 | 1u << 20 | 1u << 14; q[n++] = ggtt(PM_SELLO); q[n++] = 0; q[n++] = SELLO ^ color; q[n++] = 0; }
    if (n & 1u) q[n++] = MI_NADA;                                      /* la cola va de ocho en ocho bytes */
    return n * 4u;
}
/* SOMA_1623_INTEL_CALCULO: lo que hay entre las ordenes ya escritas en el anillo (cola: cuantos bytes) y su sello: despertar, reiniciar, cargar el
 * contexto, esperar y dormir otra vez. Es lo que se vio funcionar en el T480s el 1 de enero de 2027. cede: para no tener al procesador dando
 * vueltas si tarda (0: esperas cortas). El resultado, en s->r */
int pm_ejecuta(const struct pi_acceso *a, const struct pm_mem *m, int k, uint32_t cola, uint32_t sello, uint32_t tope_us, void (*cede)(void), struct pm_res *s)
{
    const uint32_t b = MOT[k].base;
    for (uint32_t j = 0; j < PAG / 4u; j++) m->p[PM_SELLO][j] = m->p[PM_ESTADO][j] = 0;
    contexto(m, k, cola);
    for (uint32_t i = 0; i < PM_LIENZO; i++) m->a_memoria(m->p[i], PAG);

    a->pon(a->ctx, MOT[PM_COPIAS].despierta, PON(1u)); if (k == PM_3D) a->pon(a->ctx, MOT[k].despierta, PON(1u));
    if (hasta(a, MOT[PM_COPIAS].acuse, 1u, 1u, 50000u) != 0 || hasta(a, MOT[k].acuse, 1u, 1u, 50000u) != 0) s->r = PM_SIN_DESPERTAR;
    else if (reinicia(a, k) != 0) s->r = PM_SIN_REINICIO;
    else {
        a->pon(a->ctx, b + R_HWSTAM, 0xFFFFFFFFu);
        a->pon(a->ctx, b + R_MODO, PON(1u << 15));                     /* por contextos */
        a->pon(a->ctx, b + R_MI, QUITA(1u << 8));                      /* y en marcha */
        a->pon(a->ctx, b + R_ESTADO, ggtt(PM_ESTADO)); (void)a->lee(a->ctx, b + R_ESTADO);
        /* dos huecos, de cuatro escrituras: el segundo vacio, y el nuestro; con la ultima empieza */
        a->pon(a->ctx, b + R_ELSP, 0); a->pon(a->ctx, b + R_ELSP, 0); a->pon(a->ctx, b + R_ELSP, 1u);
        a->pon(a->ctx, b + R_ELSP, ggtt(PM_CTX) | 1u << 8 | 1u << 5 | 1u << 3 | 1u);   /* valido, con tabla de 32 bits, coherente y con permiso para la tabla comun */
        volatile uint32_t *t = m->p[PM_SELLO];
        for (uint32_t v = 0;; v++) {
            m->a_memoria(t, 64u); if (t[0] == sello) break;
            if (s->us >= tope_us) { s->r = PM_NO_CONTESTA; break; }
            if (cede && v >= 30u) { cede(); s->us += 1000u; } else { a->espera_us(a->ctx, 10u); s->us += 10u; }
        }
        s->mhz = ((a->lee(a->ctx, 0xA01Cu) >> 23) * 50u + 1u) / 3u;    /* a cuanto iba la grafica */
    }
    s->acthd = a->lee(a->ctx, b + R_ACTHD); s->ipehr = a->lee(a->ctx, b + R_IPEHR); s->eir = a->lee(a->ctx, b + R_EIR); s->esr = a->lee(a->ctx, b + R_ESR);
    s->rctl = a->lee(a->ctx, b + R_REINI); s->estado = a->lee(a->ctx, b + R_EXEC);
    if (s->r != PM_SIN_DESPERTAR) (void)reinicia(a, k);                /* que no quede nada en marcha, haya ido bien o mal */
    if (k == PM_3D) a->pon(a->ctx, MOT[k].despierta, QUITA(1u));
    a->pon(a->ctx, MOT[PM_COPIAS].despierta, QUITA(1u));              /* y a dormir */
    return s->r;
}
int pm_contacto(const struct pi_acceso *a, const struct pm_mem *m, int k, uint32_t color, struct pm_res *s)
{
    *s = (struct pm_res){ 0 };
    for (uint32_t i = 0; i < PM_LIENZO_N; i++) for (uint32_t j = 0; j < PAG / 4u; j++) m->p[PM_LIENZO + i][j] = 0x0BADC0DEu;
    tabla(m); for (uint32_t i = 0; i < PM_LIENZO_N; i++) m->a_memoria(m->p[PM_LIENZO + i], PAG);
    if (pm_ejecuta(a, m, k, ordenes(m, k, color), SELLO ^ color, 100000u, 0, s) == 0 && k == PM_COPIAS) {
        for (uint32_t i = 0; i < PM_LIENZO_N; i++) m->a_memoria(m->p[PM_LIENZO + i], PAG);
        for (uint32_t i = 0; i < PM_LADO * PM_LADO; i++) { if (m->p[PM_LIENZO + i / 1024u][i % 1024u] == color) s->bien++; else s->mal++; }
        if (s->mal) s->r = PM_PINTA_MAL;
    }
    return s->r;
}
const char *pm_motivo(int r)
{
    switch (r) {
    case 0: return "contesta";
    case PM_SIN_DESPERTAR: return "no se despierta";
    case PM_SIN_REINICIO: return "no se deja reiniciar";
    case PM_NO_CONTESTA: return "no cumple la orden";
    case PM_PINTA_MAL: return "cumple la orden, pero no pinta lo que se le pide";
    default: return pi_motivo(r);
    }
}

#ifndef PC_INTEL_PRUEBA
#include "bootfb.h"
#include "pmm.h"
#include "soma_str.h"
static void k_a_memoria(volatile void *p, uint32_t n)
{
    for (uint32_t i = 0; i < n; i += 64u) __asm__ volatile ("clflush (%0)" :: "r"((volatile uint8_t *)p + i) : "memory");
    __asm__ volatile ("mfence" ::: "memory");
}
/* la memoria de los motores, pedida una vez y puesta en la tabla comun (SOMA_1623: la usan tambien los programas) */
struct pm_mem *pc_intel_motor_mem(int *por)
{
    static struct pm_mem m; static int hay;
    const struct pi_acceso *a = pc_intel_acceso();
    if (!a) { *por = PI_NO_INTEL; return 0; }
    if (!hay) {
        for (int i = 0; i < PM_PAG; i++) { const uintptr_t f = pmm_alloc_frame(); if (!f) { *por = PI_SITIO; return 0; } m.fis[i] = f; m.p[i] = (volatile uint32_t *)f; }
        m.a_memoria = k_a_memoria; hay = 1;
    }
    *por = pm_prepara(a, &m);
    return *por ? 0 : &m;
}
uint32_t pc_intel_motor_prueba(char *o, uint32_t cap)
{
    static const char *const N[PM_N] = { "motor de copias", "motor 3D" };
    const struct pi_acceso *a = pc_intel_acceso(); uint32_t p = 0; int t;
    if (!cap) return 0;
    o[0] = 0;
    if (!a) { soma_str_put(o, cap, &p, "pantalla motor: esta grafica no es una Intel de generacion 9\n"); return p; }
    struct pm_mem *const mm = pc_intel_motor_mem(&t);
    if (!mm) { soma_str_put(o, cap, &p, "pantalla motor: "); soma_str_put(o, cap, &p, pm_motivo(t)); soma_str_put(o, cap, &p, "\n"); return p; }
    const struct pm_mem m = *mm;
    for (int k = 0; k < PM_N; k++) {
        struct pm_res s; (void)pm_contacto(a, &m, k, 0x00336699u + (uint32_t)k, &s);
        soma_str_put(o, cap, &p, N[k]); soma_str_put(o, cap, &p, ": "); soma_str_put(o, cap, &p, pm_motivo(s.r));
        if (!s.r) { soma_str_put(o, cap, &p, " en menos de "); soma_str_put_dec(o, cap, &p, s.us + 10u); soma_str_put(o, cap, &p, " us"); }
        if (k == PM_COPIAS && (s.bien || s.mal)) { soma_str_put(o, cap, &p, "; "); soma_str_put_dec(o, cap, &p, (uint32_t)s.bien); soma_str_put(o, cap, &p, " puntos bien pintados y "); soma_str_put_dec(o, cap, &p, (uint32_t)s.mal); soma_str_put(o, cap, &p, " mal"); }
        const uint32_t v[6] = { s.acthd, s.ipehr, s.eir, s.esr, s.rctl, s.estado }; static const char *const V[6] = { "\n    ACTHD ", " IPEHR ", " EIR ", " ESR ", " RESET_CTL ", " EXECLIST_STATUS " };
        for (int i = 0; i < 6; i++) { char h[11] = "0x"; for (int j = 0; j < 8; j++) h[2 + j] = "0123456789abcdef"[(v[i] >> (28 - 4 * j)) & 15u]; h[10] = 0; soma_str_put(o, cap, &p, V[i]); soma_str_put(o, cap, &p, h); }
        soma_str_put(o, cap, &p, "\n");
    }
    return p;
}
#endif
