/* SOMA_940_KPTI (seguridad): aislamiento de las tablas de paginas del nucleo (contra Meltdown, CVE-2017-5754).
 *
 * Antes: cada proceso tenia una sola PML4 con el nucleo entero mapeado (PML4[0], solo supervisor) junto a su region de usuario
 * (PML4[1]). En las CPU Intel anteriores a 2019 (el ThinkPad T480s, por ejemplo) un proceso puede leer memoria del supervisor que
 * este mapeada con una lectura especulativa y un canal lateral de cache (Meltdown): la proteccion de la pagina llega tarde.
 *
 * Ahora cada espacio de un proceso son DOS PML4 contiguas y alineadas a 8 KiB (vmm.c):
 *   - la del nucleo (la de siempre, la que guarda el kernel como "as"): el nucleo entero + la region del proceso;
 *   - la de usuario (as | 0x1000): la region del proceso (la misma PDPT compartida) y, en PML4[0], una PDPT "sombra" comun a todos
 *     los procesos que solo tiene lo imprescindible para entrar y salir del nucleo: el codigo de entrada (.kpti_texto), la bandera
 *     kpti_on (.kpti_datos), la GDT, la IDT, las TSS, las pilas IST y una pila trampolin por nucleo.
 * En ring 3 la CPU tiene cargada la PML4 de usuario: lo que no esta mapeado no se puede leer ni especulativamente. Al entrar en el
 * nucleo (interrupcion, excepcion, syscall) el codigo de .kpti_texto pone la PML4 del nucleo (bit 12 de CR3 a 0) y, si vino a la
 * pila trampolin, copia el marco a la pila de verdad del hilo (guardada encima del trampolin, en [T]); al volver a ring 3
 * (kpti_iret, sysretq) copia el marco al trampolin y pone la de usuario. Las pilas IST (NMI, #DF, #PF, #MC) estan en las dos
 * vistas: alli el manejador guarda el CR3 con el que llego encima del marco, por si la NMI interrumpe justo en una de esas
 * ventanas en ring 0 con el CR3 de usuario, y lo repone al volver.
 *
 * Sin PCID: cada cambio de CR3 vacia la TLB (el nucleo no usa paginas globales). Es lo que cuesta; soma.kpti=off lo quita.
 * SOMA_1642_AHORRO_A_PRUEBA: con PCID (soma.pcid=on o 'ahorro pcid on', apagado de serie hasta medirlo en el T480s) cada vista lleva su etiqueta y el cambio no vacia nada: la 0, la del
 * nucleo (un CR3 normal: todo el codigo que lo carga sigue valiendo y la vacia); la 1, la de usuario, que se vacia al volver a ring 3 si algo ha cambiado (kpti_vacia, vmm.c).
 * Solo en el nucleo 0, donde se cambian las tablas; los demas siguen vaciando siempre.
 * Se activa sola salvo en CPU que no tienen el fallo (AMD, o Intel con IA32_ARCH_CAPABILITIES.RDCL_NO); soma.kpti=on la fuerza. */
#include <stdint.h>
#include <stddef.h>
#include "kpti.h"
#include "pmm.h"
#include "vmm.h"
#include "bootfb.h"
#include "console.h"

/* La bandera que mira el codigo de entrada con el CR3 de usuario: en su propia pagina (la sombra la mapea de solo lectura) */
__attribute__((section(".kpti_datos"), aligned(4096))) volatile uint8_t kpti_on;

extern char __kpti_texto_start[], __kpti_texto_end[], __kpti_datos_start[], __kpti_datos_end[];

#define K_P     (1ULL << 0)
#define K_W     (1ULL << 1)
#define K_PS    (1ULL << 7)
#define K_NX    (1ULL << 63)
#define K_ADDR  0x000FFFFFFFFFF000ULL

static uint64_t *sombra;                 /* PDPT de PML4[0] en la vista de usuario (identidad: fisica = virtual) */
static int nx_ok;
static const char *motivo = "no iniciada";
static uint32_t paginas, trampolines;

static inline void cpuid_(uint32_t hoja, uint32_t sub, uint32_t r[4])
{
    __asm__ volatile ("cpuid" : "=a"(r[0]), "=b"(r[1]), "=c"(r[2]), "=d"(r[3]) : "0"(hoja), "2"(sub));
}
static inline uint64_t rdmsr_(uint32_t m) { uint32_t lo, hi; __asm__ volatile ("rdmsr" : "=a"(lo), "=d"(hi) : "c"(m)); return ((uint64_t)hi << 32) | lo; }

/* 1 si la CPU dice que no tiene el fallo */
static int cpu_sin_meltdown(void)
{
    uint32_t r[4];
    cpuid_(0, 0, r);
    if (r[1] == 0x68747541u && r[3] == 0x69746E65u && r[2] == 0x444D4163u) return 1;   /* "AuthenticAMD" */
    if (r[0] < 7) return 0;
    cpuid_(7, 0, r);
    if (!(r[3] & (1u << 29))) return 0;                                                /* sin IA32_ARCH_CAPABILITIES */
    return (int)(rdmsr_(0x10A) & 1);                                                   /* RDCL_NO */
}

static uint64_t *tabla_hija(uint64_t *t, unsigned i)
{
    if (!(t[i] & K_P)) {
        uintptr_t f = pmm_alloc_frame();
        if (!f) return 0;
        for (int k = 0; k < 512; k++) ((uint64_t *)f)[k] = 0;
        t[i] = (uint64_t)f | K_P | K_W;
    }
    return (uint64_t *)(uintptr_t)(t[i] & K_ADDR);
}

/* fisica de una direccion del nucleo (sus tablas: paginas de 4 KiB, 2 MiB o 1 GiB) */
static uint64_t fisica(uint64_t v)
{
    const uint64_t *t = (const uint64_t *)(uintptr_t)vmm_kernel_as();
    uint64_t e = t[(v >> 39) & 511];
    if (!(e & K_P)) return 0;
    t = (const uint64_t *)(uintptr_t)(e & K_ADDR);
    e = t[(v >> 30) & 511];
    if (!(e & K_P)) return 0;
    if (e & K_PS) return (e & 0x000FFFFFC0000000ULL) | (v & 0x3FFFFFFFULL);
    t = (const uint64_t *)(uintptr_t)(e & K_ADDR);
    e = t[(v >> 21) & 511];
    if (!(e & K_P)) return 0;
    if (e & K_PS) return (e & 0x000FFFFFFFE00000ULL) | (v & 0x1FFFFFULL);
    t = (const uint64_t *)(uintptr_t)(e & K_ADDR);
    e = t[(v >> 12) & 511];
    if (!(e & K_P)) return 0;
    return (e & K_ADDR) | (v & 0xFFFULL);
}

/* mapea [p, p+n) en la sombra, en la misma direccion virtual que en el nucleo (como = KPTI_EJECUTA, KPTI_LEE o KPTI_ESCRIBE) */
int kpti_mapea(const void *p, size_t n, int como)
{
    if (!sombra || !n) return 0;
    uint64_t a = (uint64_t)(uintptr_t)p & ~0xFFFULL, fin = ((uint64_t)(uintptr_t)p + n + 0xFFF) & ~0xFFFULL;
    for (; a < fin; a += 4096) {
        if (a >> 39) return -1;                                       /* solo PML4[0] */
        uint64_t f = fisica(a);
        if (!f) return -1;
        uint64_t *pd = tabla_hija(sombra, (unsigned)((a >> 30) & 511));
        uint64_t *pt = pd ? tabla_hija(pd, (unsigned)((a >> 21) & 511)) : 0;
        if (!pt) return -1;
        uint64_t fl = K_P;
        if (como == KPTI_ESCRIBE) fl |= K_W;
        if (como != KPTI_EJECUTA && nx_ok) fl |= K_NX;
        unsigned i = (unsigned)((a >> 12) & 511);
        if (!(pt[i] & K_P)) paginas++;
        else if ((pt[i] & K_W) && !(fl & K_W)) fl |= K_W;               /* dos cosas en la misma pagina: gana la escribible */
        pt[i] = (f & K_ADDR) | fl;
    }
    return 0;
}

/* pila trampolin de un nucleo: una pagina; devuelve T (lo que va en TSS.rsp0). En [T] se guarda la pila de verdad. */
uint64_t kpti_trampolin(void)
{
    if (!sombra) return 0;
    uintptr_t f = pmm_alloc_frame();
    if (!f) return 0;
    for (int k = 0; k < 512; k++) ((uint64_t *)f)[k] = 0;
    if (kpti_mapea((const void *)f, 4096, KPTI_ESCRIBE) != 0) return 0;
    trampolines++;
    return (uint64_t)f + 4096 - 16;
}

/* donde la CPU tiene que dejar la pila al entrar desde ring 3: con KPTI, la TSS apunta al trampolin y esto va en [T] */
void kpti_pon_rsp0(void *tss_rsp0, uint64_t pila)
{
    if (kpti_on) {
        uint64_t t;
        __builtin_memcpy(&t, tss_rsp0, 8);
        *(volatile uint64_t *)(uintptr_t)t = pila;
    } else __builtin_memcpy(tss_rsp0, &pila, 8);
}

/* entrada de la tabla final de v en las tablas que cuelgan de pml4 (0 si no esta mapeada) */
static uint64_t entrada(const uint64_t *pml4, uint64_t v)
{
    uint64_t e = pml4[(v >> 39) & 511];
    if (!(e & K_P)) return 0;
    e = ((const uint64_t *)(uintptr_t)(e & K_ADDR))[(v >> 30) & 511];
    if (!(e & K_P) || (e & K_PS)) return e & K_P ? e : 0;
    e = ((const uint64_t *)(uintptr_t)(e & K_ADDR))[(v >> 21) & 511];
    if (!(e & K_P) || (e & K_PS)) return e & K_P ? e : 0;
    e = ((const uint64_t *)(uintptr_t)(e & K_ADDR))[(v >> 12) & 511];
    return e & K_P ? e : 0;
}

/* comprobacion antes de encenderla: un espacio de proceso nuevo (vmm.c) tiene su PML4 de usuario al lado, que comparte la region
 * del proceso, ve el codigo de entrada y NO ve el resto del nucleo (su codigo, sus datos, sus tablas de paginas) */
static const char *comprueba(uint64_t t)
{
    extern char __text_start[], isr_vuelta_iretq[], kpila_arranque_guarda[];
    static uint8_t secreto[64];                                     /* un dato cualquiera del nucleo (.bss) */
    const char *mal = 0;
    uint64_t as = vmm_as_create();
    if (!as) return "sin memoria para el espacio de prueba";
    if (as & 0x1000) { vmm_as_destroy(as); return "PML4 del proceso sin alinear a 8 KiB"; }
    const uint64_t *k = (const uint64_t *)(uintptr_t)as, *u = k + 512;
    uint64_t e;
    if (u[1] != k[1] || !(u[1] & K_P)) mal = "la region del proceso no es la misma en las dos vistas";
    else if (!(e = entrada(u, (uint64_t)(uintptr_t)isr_vuelta_iretq)) || (e & K_W) || (nx_ok && (e & K_NX))) mal = "el codigo de entrada no esta (o no se ejecuta) en la vista de usuario";
    else if (!(e = entrada(u, (uint64_t)(uintptr_t)&kpti_on)) || (e & K_W)) mal = "la bandera kpti_on no esta (o se puede escribir) en la vista de usuario";
    else if (!(e = entrada(u, t)) || !(e & K_W)) mal = "el trampolin no esta en la vista de usuario";
    else if (entrada(u, (uint64_t)(uintptr_t)__text_start + 0x200000)) mal = "el codigo del nucleo se ve desde la vista de usuario";
    else if (entrada(u, (uint64_t)(uintptr_t)secreto)) mal = "los datos del nucleo se ven desde la vista de usuario";
    else if (entrada(u, vmm_kernel_as()) || entrada(u, as)) mal = "las tablas de paginas se ven desde la vista de usuario";
    else if (entrada(u, (uint64_t)(uintptr_t)kpila_arranque_guarda + 8192)) mal = "la pila del nucleo se ve desde la vista de usuario";
    else if (!entrada(k, (uint64_t)(uintptr_t)secreto)) mal = "la vista del nucleo no tiene el nucleo";
    secreto[0]++;
    vmm_as_destroy(as);
    return mal;
}

int kpti_iniciar(void)
{
    extern uint64_t gdt64[];
    uint64_t t = 0;
    if (bootinfo_has_option("soma.kpti=off")) { motivo = "apagada (soma.kpti=off)"; goto fuera; }
    if (!bootinfo_has_option("soma.kpti=on") && cpu_sin_meltdown()) { motivo = "no hace falta (la CPU no tiene Meltdown)"; goto fuera; }
    if (vmm_kernel_as() & 0x1000) { motivo = "la PML4 del nucleo no esta en una frontera de 8 KiB"; goto fuera; }
    nx_ok = (int)((rdmsr_(0xC0000080u) >> 11) & 1);                  /* EFER.NXE */
    uintptr_t f = pmm_alloc_frame();
    if (!f) { motivo = "sin memoria"; goto fuera; }
    for (int k = 0; k < 512; k++) ((uint64_t *)f)[k] = 0;
    sombra = (uint64_t *)f;
    if (kpti_mapea(__kpti_texto_start, (size_t)(__kpti_texto_end - __kpti_texto_start), KPTI_EJECUTA) != 0 ||
        kpti_mapea(__kpti_datos_start, (size_t)(__kpti_datos_end - __kpti_datos_start), KPTI_LEE) != 0 ||
        kpti_mapea(gdt64, 7 * sizeof(uint64_t), KPTI_LEE) != 0 ||
        !(t = idt_kpti())) {
        motivo = "no se pudo construir la vista de usuario"; sombra = 0; goto fuera;
    }
    vmm_kpti_pon((uint64_t)f);
    const char *mal = comprueba(t);
    if (mal) { vmm_kpti_pon(0); sombra = 0; motivo = mal; goto fuera; }
    idt_kpti_rsp0(t);                                                /* la TSS del nucleo 0 apunta a su trampolin */
    kpti_on = 1;                                                     /* desde aqui el codigo de entrada cambia de CR3 */
    motivo = "activa";
    if (bootinfo_has_option("soma.pcid=on")) kprint(kpti_pcid(1) == 1 ? "KPTI: con PCID (a prueba)\n" : "KPTI: este procesador no tiene PCID\n");
    kprint("KPTI: activa (contra Meltdown): los procesos no tienen el nucleo en sus tablas; "); kprint_dec(paginas);
    kprint(" paginas de entrada compartidas (comprobado en un espacio de prueba). soma.kpti=off la quita\n");
    return 1;
fuera:
    kpti_on = 0;
    kprint("KPTI: "); kprint(motivo); kprint("\n");
    return 0;
}

int kpti_activa(void) { return kpti_on; }
volatile uint32_t kpti_vacia = 1;
volatile uint64_t kpti_pcid_tss;                     /* la TSS del nucleo 0 si se usa PCID; 0 si no (lo miran kpti_iret y la vuelta de syscall) */
int kpti_pcid(int on)
{
    extern uint64_t idt_tss0(void); uint32_t r[4]; cpuid_(1, 0, r);
    if (!kpti_on || !((r[2] >> 17) & 1)) return -1;
    unsigned long fl; __asm__ volatile ("pushfq; popq %0; cli" : "=r"(fl) : : "memory");
    uint64_t c; __asm__ volatile ("movq %%cr4, %0" : "=r"(c));
    if (on) { kpti_vacia = 1; __asm__ volatile ("movq %0, %%cr4" : : "r"(c | (1ULL << 17)) : "memory"); kpti_pcid_tss = idt_tss0(); }      /* CR3 es el del nucleo: etiqueta 0, como pide el procesador */
    else { kpti_pcid_tss = 0; __asm__ volatile ("movq %0, %%cr4" : : "r"(c & ~(1ULL << 17)) : "memory"); }
    if (fl & 0x200) __asm__ volatile ("sti" : : : "memory");
    return on ? 1 : 0;
}
const char *kpti_estado(void) { return motivo; }
uint32_t kpti_paginas(void) { return paginas; }
uint32_t kpti_trampolines(void) { return trampolines; }
