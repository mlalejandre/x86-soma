/* SOMA_159_T480S: nucleos secundarios en x86_64 (antes, PARCHE 082, solo un nucleo). Misma interfaz y mismo modelo que
 * src/arch/aarch64/smp.c (ver src/core/smp.h): el nucleo 0 sigue llevando todo el sistema; los demas solo calculan los
 * trozos que les manda smp_parallel y, sin trabajo, duermen con hlt.
 *
 * Arranque (como Linux, arch/x86/kernel/smpboot.c + realmode/rm/trampoline_64.S):
 *  1. Un trampolin de 16 KiB en memoria baja (< 1 MiB, RAM libre segun el firmware): 1 pagina de codigo + tablas de paginas
 *     propias (identidad del primer GiB con paginas de 2 MiB, todo ejecutable). Modo real -> protegido -> largo.
 *  2. Ya en 64 bits salta al nucleo (smp_ap_entry64), carga el CR3 de verdad, su pila y entra en smp_ap_main.
 *  3. smp_ap_main: GDT y TSS propios (cada nucleo necesita su pila IST1 para #DF/#PF), la IDT comun, CR0/CR4/EFER/PAT/XCR0
 *     iguales que el nucleo 0 (asi el framebuffer sigue siendo write-combining en todos), y el LAPIC con todo enmascarado.
 *  4. Se despierta con INIT - SIPI - SIPI, de uno en uno y con tiempo limite. Si uno no responde, no se sigue con mas.
 *
 * Trabajo: cada secundario tiene una ranura (fn, arg, numero de secuencia). El nucleo 0 la rellena, publica la secuencia y,
 * si el secundario estaba dormido, le manda una IPI al vector 0xF0 (el manejador solo hace EOI). El secundario vacia su TLB
 * antes de cada trabajo (el nucleo 0 pudo cambiar las tablas de paginas: el montón quita y pone paginas), ejecuta y publica
 * la misma secuencia como hecha. Con interrupciones cerradas salvo en el instante de "sti; hlt" (sin perdida de avisos). */
#include "vmm.h"   /* SOMA_606_KASLR */
#include <stdint.h>
#include "smp.h"
#include "apic.h"
#include "hwinfo.h"
#include "console.h"
#include "idt.h"
#include "mem.h"
#include "pmm.h"
#include "bootfb.h"
#include "sysinfo.h"
#include "cpupower.h"
#include "smp_reparto.h"   /* SOMA_862_NUCLEOS */
#include "thread.h"        /* SOMA_871_NUCLEO_PROPIO: thread_wake */
#include "usermode.h"      /* SOMA_871_NUCLEO_PROPIO: SYS_UPTIME_MS y SYS_YIELD */
#include "kpti.h"          /* SOMA_940_KPTI */

#define SMP_MAX     16
#define SMP_STACK   (32 * 1024)
#define SMP_IST     (16 * 1024)
#define SMP_IST_NMI (16 * 1024)     /* SOMA_389_NUCLEO: IST2 (NMI) e IST3 (#MC) de cada nucleo; la IDT es comun y las pide */
#define WAKE_VECTOR 0xF0
#define KICK_VECTOR 0xF1           /* SOMA_244_HILOS: parar un hilo de usuario */
#define TLB_VECTOR  0xF2           /* SOMA_878_TLB_PROCESO: olvidar las traducciones del proceso que ejecuta */
#define AVISO_VECTOR 67            /* SOMA_870_NAVEGADOR_NUCLEOS: al nucleo 0, un hilo de calculo ha pedido una pagina (idt.c) */
#define SPIN_BEFORE_HLT 400            /* pausas antes de dormir: dos volcados seguidos no pagan el despertar */

/* ---------------------------------------------------------------- trampolin (se copia a memoria baja; nunca corre aqui) */
__asm__(
    ".pushsection .rodata.smp_tramp, \"a\"\n"
    ".balign 16\n"
    ".global smp_tramp_start, smp_tramp_end, smp_tr_jmp32, smp_tr_cr3, smp_tr_jmp64, smp_tr_entry, smp_tr_gdt, smp_tr_gdtbase, smp_tr_pm32, smp_tr_lm64\n"
    ".code16\n"
    "smp_tramp_start:\n"
    "    cli\n"
    "    cld\n"
    "    movw %cs, %ax\n"
    "    movw %ax, %ds\n"
    "    lgdtl smp_tr_gdtdesc - smp_tramp_start\n"
    "    movl %cr0, %eax\n"
    "    orl $1, %eax\n"
    "    movl %eax, %cr0\n"
    "    .byte 0x66, 0xEA\n"                       /* ljmpl $0x08, $(T + pm32) */
    "smp_tr_jmp32: .long 0\n"
    "    .word 0x08\n"
    ".code32\n"
    "smp_tr_pm32:\n"
    "    movl %cr0, %eax\n"
    "    andl $0x9FFFFFFF, %eax\n"                /* tras INIT la cache esta apagada (CD/NW): encenderla */
    "    movl %eax, %cr0\n"
    "    movw $0x10, %ax\n"
    "    movw %ax, %ds\n"
    "    movw %ax, %es\n"
    "    movw %ax, %ss\n"
    "    movl %cr4, %eax\n"
    "    orl $0x20, %eax\n"                        /* PAE */
    "    movl %eax, %cr4\n"
    "    .byte 0xB8\n"                             /* movl $(T + 0x1000), %eax */
    "smp_tr_cr3: .long 0\n"
    "    movl %eax, %cr3\n"
    "    movl $0xC0000080, %ecx\n"
    "    rdmsr\n"
    "    orl $0x900, %eax\n"                       /* LME + NXE */
    "    wrmsr\n"
    "    movl %cr0, %eax\n"
    "    orl $0x80000001, %eax\n"                  /* PG + PE */
    "    movl %eax, %cr0\n"
    "    .byte 0xEA\n"                             /* ljmp $0x18, $(T + lm64) */
    "smp_tr_jmp64: .long 0\n"
    "    .word 0x18\n"
    ".code64\n"
    "smp_tr_lm64:\n"
    "    .byte 0x48, 0xB8\n"                       /* movabsq $smp_ap_entry64, %rax */
    "smp_tr_entry: .quad 0\n"
    "    jmpq *%rax\n"
    ".balign 8\n"
    "smp_tr_gdt:\n"
    "    .quad 0\n"
    "    .quad 0x00CF9A000000FFFF\n"               /* 0x08 codigo 32 */
    "    .quad 0x00CF92000000FFFF\n"               /* 0x10 datos 32 */
    "    .quad 0x00AF9A000000FFFF\n"               /* 0x18 codigo 64 */
    "smp_tr_gdtdesc:\n"
    "    .word 31\n"
    "smp_tr_gdtbase: .long 0\n"
    "smp_tramp_end:\n"
    ".popsection\n"

    /* Entrada en 64 bits (ya dentro del nucleo): CR3 de verdad, pila propia, a C. */
    ".pushsection .text\n"
    ".code64\n"
    ".global smp_ap_entry64\n"
    "smp_ap_entry64:\n"
    "    movq smp_ap_cr3(%rip), %rax\n"
    "    movq %rax, %cr3\n"
    "    movq smp_ap_stack(%rip), %rsp\n"
    "    andq $-16, %rsp\n"
    "    xorq %rbp, %rbp\n"
    "    movq smp_ap_idx(%rip), %rdi\n"
    "    call smp_ap_main\n"
    "1:  cli\n"
    "    hlt\n"
    "    jmp 1b\n"

    /* IPI de despertar: solo EOI (el trabajo lo mira el bucle de smp_ap_main al volver de hlt). */
    ".global smp_wake_stub\n"
    "smp_wake_stub:\n"
    "    pushq %rax\n"
    "    pushq %rcx\n"
    "    pushq %rdx\n"
    "    cmpb $0, smp_eoi_x2(%rip)\n"
    "    jne 2f\n"
    "    movq smp_eoi_mmio(%rip), %rax\n"
    "    movl $0, (%rax)\n"
    "    jmp 3f\n"
    "2:  movl $0x80B, %ecx\n"
    "    xorl %eax, %eax\n"
    "    xorl %edx, %edx\n"
    "    wrmsr\n"
    "3:  popq %rdx\n"
    "    popq %rcx\n"
    "    popq %rax\n"
    "    jmp kpti_iret\n"                         /* SOMA_940_KPTI */

    /* SOMA_244_HILOS: aviso para que un nucleo deje el hilo de usuario que ejecuta (proceso que muere). Si interrumpio a
     * ring 3, smp_user_kicked vuelve al bucle del nucleo (no regresa aqui); si no, solo EOI. */
    ".global smp_kick_stub\n"
    "smp_kick_stub:\n"
    "    testb $3, 8(%rsp)\n"
    "    jz 4f\n"
    "    andq $-16, %rsp\n"
    "    call smp_user_kicked\n"
    "    ud2\n"
    "4:  pushq %rax\n"
    "    pushq %rcx\n"
    "    pushq %rdx\n"
    "    cmpb $0, smp_eoi_x2(%rip)\n"
    "    jne 5f\n"
    "    movq smp_eoi_mmio(%rip), %rax\n"
    "    movl $0, (%rax)\n"
    "    jmp 6f\n"
    "5:  movl $0x80B, %ecx\n"
    "    xorl %eax, %eax\n"
    "    xorl %edx, %edx\n"
    "    wrmsr\n"
    "6:  popq %rdx\n"
    "    popq %rcx\n"
    "    popq %rax\n"
    "    jmp kpti_iret\n"                         /* SOMA_940_KPTI */

    /* SOMA_878_TLB_PROCESO: el nucleo 0 ha quitado paginas del proceso que corre aqui: vaciar la TLB (smp_tlb_ipi) y EOI. Puede
     * llegar en ring 3 o en ring 0 (en la espera de una llamada, con sti; mwait): guarda todos los registros que C puede tocar. */
    ".global smp_tlb_stub\n"
    "smp_tlb_stub:\n"
    "    pushq %rax\n    pushq %rcx\n    pushq %rdx\n    pushq %rsi\n    pushq %rdi\n"
    "    pushq %r8\n    pushq %r9\n    pushq %r10\n    pushq %r11\n    pushq %rbp\n"
    "    movq %rsp, %rbp\n"
    "    andq $-16, %rsp\n"
    "    cld\n"
    "    call smp_tlb_ipi\n"
    "    movq %rbp, %rsp\n"
    "    popq %rbp\n    popq %r11\n    popq %r10\n    popq %r9\n    popq %r8\n"
    "    popq %rdi\n    popq %rsi\n    popq %rdx\n    popq %rcx\n    popq %rax\n"
    "    jmp kpti_iret\n"                         /* SOMA_940_KPTI */

    /* SOMA_244_HILOS: int64_t smp_user_enter(struct ujob *j): guarda el contexto del nucleo y salta a ring 3 con el CR3 del
     * proceso (j->cr3), en j->rip con la pila j->rsp y rdi = j->arg. Vuelve por smp_user_resume(j, estado). */
    ".global smp_user_enter, smp_user_resume\n"
    "smp_user_enter:\n"
    "    pushq %rbx\n pushq %rbp\n pushq %r12\n pushq %r13\n pushq %r14\n pushq %r15\n"
    "    movq %rsp, 0(%rdi)\n"                     /* j->saved_rsp */
    "    movq 8(%rdi), %rax\n"
    "    movq %rax, %cr3\n"                        /* j->cr3 */
    "    pushq $0x1B\n"                            /* SS de usuario */
    "    pushq 24(%rdi)\n"                         /* j->rsp */
    "    pushq $0x202\n"                           /* RFLAGS: IF (para el aviso de parada) */
    "    pushq $0x23\n"                            /* CS de usuario */
    "    pushq 16(%rdi)\n"                         /* j->rip */
    "    movq 32(%rdi), %rdi\n"                    /* argumento */
    "    xorl %eax, %eax\n xorl %ebx, %ebx\n xorl %ecx, %ecx\n xorl %edx, %edx\n xorl %esi, %esi\n xorl %ebp, %ebp\n"
    "    xorl %r8d, %r8d\n xorl %r9d, %r9d\n xorl %r10d, %r10d\n xorl %r11d, %r11d\n"
    "    xorl %r12d, %r12d\n xorl %r13d, %r13d\n xorl %r14d, %r14d\n xorl %r15d, %r15d\n"
    "    jmp kpti_iret\n"                         /* SOMA_940_KPTI */
    "smp_user_resume:\n"                           /* (rdi = j, rsi = estado) */
    "    movq 0(%rdi), %rsp\n"
    "    movq %rsi, %rax\n"
    "    popq %r15\n popq %r14\n popq %r13\n popq %r12\n popq %rbp\n popq %rbx\n"
    "    ret\n"
    ".popsection\n"
);

extern const uint8_t smp_tramp_start[], smp_tramp_end[], smp_tr_jmp32[], smp_tr_cr3[], smp_tr_jmp64[], smp_tr_entry[];
extern const uint8_t smp_tr_gdt[], smp_tr_gdtbase[], smp_tr_pm32[], smp_tr_lm64[];
extern void smp_ap_entry64(void), smp_wake_stub(void), smp_kick_stub(void), smp_tlb_stub(void);   /* SOMA_878 */
extern void kpti_smp_wake(void), kpti_smp_kick(void), kpti_smp_tlb(void);                         /* SOMA_940_KPTI: boot.s */
extern uint64_t gdt64[];
void smp_ap_main(uint64_t idx);

/* leidos por el ensamblador de arriba */
volatile uint64_t smp_ap_cr3, smp_ap_stack, smp_ap_idx;
volatile uint8_t smp_eoi_x2;
volatile uint64_t smp_eoi_mmio;

struct tss64 {
    uint32_t r0; uint64_t rsp0, rsp1, rsp2; uint64_t r1; uint64_t ist[7]; uint64_t r2; uint16_t r3, iomap;
} __attribute__((packed));
struct apcpu { uint64_t gdt[7]; struct tss64 tss; } __attribute__((aligned(16)));

struct slot {
    volatile smp_fn fn; void *volatile arg; volatile int idx, n;
    volatile uint32_t seq, done;
    volatile int online, sleeping; uint32_t apic_id;
    volatile uint64_t jobs, busy, wakes;
    struct apcpu *pc;
} __attribute__((aligned(64)));
static struct slot g_slot[SMP_MAX];
static int g_ncpu = 1, g_inited, g_enabled = 1, g_found = 1, g_want;
static volatile int g_busy;
static const char *g_method = "un solo nucleo (x86_64)";
static const char *g_why = "";
static uint64_t g_cr0, g_cr4, g_efer, g_pat, g_xcr0;
static uint32_t g_tramp;
static uint32_t g_boot_ms[SMP_MAX];
static uint32_t g_smt_shift;       /* SOMA_361_HILOS_IA: bits bajos del ID de LAPIC que separan los hilos de un nucleo fisico (0 = sin SMT) */
static void smt_detecta(void);
static int g_orden[SMP_MAX], g_norden;   /* SOMA_862_NUCLEOS: los secundarios en el orden de reparto (smp_reparto.h) */
static uint32_t g_fis[SMP_MAX];          /* SOMA_862_NUCLEOS: nucleo fisico de cada uno */

static inline uint64_t rdtsc_(void) { uint32_t lo, hi; __asm__ volatile ("rdtsc" : "=a"(lo), "=d"(hi)); return (uint64_t)hi << 32 | lo; }
static inline uint64_t rdmsr_(uint32_t m) { uint32_t lo, hi; __asm__ volatile ("rdmsr" : "=a"(lo), "=d"(hi) : "c"(m)); return (uint64_t)hi << 32 | lo; }
static inline void wrmsr_(uint32_t m, uint64_t v) { __asm__ volatile ("wrmsr" : : "c"(m), "a"((uint32_t)v), "d"((uint32_t)(v >> 32))); }
static uint64_t us_ticks(uint64_t us) { uint64_t t = tsc_ticks_per_ms ? tsc_ticks_per_ms : 2000000; return t * us / 1000; }
static void delay_us(uint64_t us) { uint64_t e = rdtsc_() + us_ticks(us); while (rdtsc_() < e) __asm__ volatile ("pause"); }

static void tlb_flush_all(void)
{
    uint64_t c4; __asm__ volatile ("mov %%cr4, %0" : "=r"(c4));
    if (c4 & (1ULL << 7)) {                                    /* PGE: quitarlo y ponerlo vacia tambien las globales */
        __asm__ volatile ("mov %0, %%cr4" : : "r"(c4 & ~(1ULL << 7)) : "memory");
        __asm__ volatile ("mov %0, %%cr4" : : "r"(c4) : "memory");
    } else {
        uint64_t c3; __asm__ volatile ("mov %%cr3, %0" : "=r"(c3)); __asm__ volatile ("mov %0, %%cr3" : : "r"(c3) : "memory");
    }
}

/* ---------------------------------------------------------------- el secundario */
void smp_ap_main(uint64_t idx)
{
    struct slot *s = &g_slot[idx];
    struct apcpu *pc = s->pc;
    struct { uint16_t lim; uint64_t base; } __attribute__((packed)) gd = { (uint16_t)(sizeof pc->gdt - 1), (uint64_t)(uintptr_t)pc->gdt };
    __asm__ volatile ("lgdt %0" : : "m"(gd) : "memory");
    __asm__ volatile ("pushq $0x08\n leaq 1f(%%rip), %%rax\n pushq %%rax\n lretq\n 1:" ::: "rax", "memory");
    __asm__ volatile ("movw $0x10, %%ax\n movw %%ax, %%ds\n movw %%ax, %%es\n movw %%ax, %%ss\n xorw %%ax, %%ax\n movw %%ax, %%fs\n movw %%ax, %%gs" ::: "rax", "memory");
    __asm__ volatile ("ltr %0" : : "r"((uint16_t)0x28));
    idt_load();
    __asm__ volatile ("mov %0, %%cr0" : : "r"(g_cr0) : "memory");
    __asm__ volatile ("mov %0, %%cr4" : : "r"(g_cr4) : "memory");
    if (g_cr4 & (1ULL << 18)) __asm__ volatile ("xsetbv" : : "c"(0), "a"((uint32_t)g_xcr0), "d"((uint32_t)(g_xcr0 >> 32)));
    wrmsr_(0xC0000080, g_efer);
    wrmsr_(0x277, g_pat);
    __asm__ volatile ("fninit");
    apic_ap_setup();
    s->apic_id = apic_this_id();
    __atomic_store_n(&s->online, 1, __ATOMIC_RELEASE);
    uint32_t last = 0;
    uint64_t tlb_visto = ~0ULL;              /* SOMA_862_NUCLEOS: version de las tablas de paginas que ve esta TLB */
    uint32_t energia_vista = 0;              /* SOMA_862_NUCLEOS: version del perfil de energia aplicada aqui */
    for (;;) {
        uint32_t q = __atomic_load_n(&s->seq, __ATOMIC_ACQUIRE);
        if (q == last) {
            for (int i = 0; i < SPIN_BEFORE_HLT && q == last; i++) { __asm__ volatile ("pause"); q = __atomic_load_n(&s->seq, __ATOMIC_ACQUIRE); }
            if (q == last) {
                __atomic_store_n(&s->sleeping, 1, __ATOMIC_SEQ_CST);      /* Dekker con smp_parallel_n: o ve la secuencia o manda IPI */
                __asm__ volatile ("mfence" ::: "memory");
                if (__atomic_load_n(&s->seq, __ATOMIC_ACQUIRE) == last) { cpu_idle_ap(&s->seq, last); s->wakes++; }   /* SOMA_166: MWAIT (C6) o HLT */
                __atomic_store_n(&s->sleeping, 0, __ATOMIC_RELEASE);
                continue;
            }
        }
        /* SOMA_862_NUCLEOS: antes se vaciaba la TLB entera en cada trabajo. El nucleo 0 sube vmm_tlb_gen cada vez que cambia una
         * entrada del nucleo (vmm.c, memprot.c) antes de publicar la secuencia que acabamos de leer: si no ha cambiado, la TLB
         * sigue siendo buena (un fotograma reparte varias veces y cada vaciado obligaba a rellenarla entera). */
        { uint64_t g = __atomic_load_n(&vmm_tlb_gen, __ATOMIC_ACQUIRE); if (g != tlb_visto) { tlb_flush_all(); tlb_visto = g; } }
        cpupower_ap_al_dia(&energia_vista);   /* SOMA_862_NUCLEOS: el perfil cambiado mientras este nucleo calculaba */
        uint64_t t0 = timer_ticks;
        s->fn(s->idx, s->n, s->arg);
        __asm__ volatile ("sfence" ::: "memory");                       /* escrituras write-combining (pantalla) antes de "hecho" */
        s->busy += timer_ticks - t0; s->jobs++;
        last = q;
        __atomic_store_n(&s->done, q, __ATOMIC_RELEASE);
    }
}

/* ---------------------------------------------------------------- el nucleo 0 */
static int find_tramp(void)
{
    for (uint32_t t = 0x8000; t + 0x4000 <= 0x9F000; t += 0x1000)
        if (pmm_range_is_ram(t, 0x4000)) { g_tramp = t; return 0; }
    return -1;
}

static void build_tramp(void)
{
    uint8_t *T = (uint8_t *)(uintptr_t)g_tramp;
    uint32_t len = (uint32_t)(smp_tramp_end - smp_tramp_start);
    for (uint32_t i = 0; i < 0x4000; i++) T[i] = 0;
    for (uint32_t i = 0; i < len; i++) T[i] = smp_tramp_start[i];
#define OFF(l) ((uint32_t)((l) - smp_tramp_start))
    *(uint32_t *)(T + OFF(smp_tr_jmp32)) = g_tramp + OFF(smp_tr_pm32);
    *(uint32_t *)(T + OFF(smp_tr_cr3))   = g_tramp + 0x1000;
    *(uint32_t *)(T + OFF(smp_tr_jmp64)) = g_tramp + OFF(smp_tr_lm64);
    *(uint64_t *)(T + OFF(smp_tr_entry)) = (uint64_t)(uintptr_t)smp_ap_entry64;
    *(uint32_t *)(T + OFF(smp_tr_gdtbase)) = g_tramp + OFF(smp_tr_gdt);
#undef OFF
    uint64_t *pml4 = (uint64_t *)(T + 0x1000), *pdpt = (uint64_t *)(T + 0x2000), *pd = (uint64_t *)(T + 0x3000);
    pml4[0] = (uint64_t)(g_tramp + 0x2000) | 3;
    pdpt[0] = (uint64_t)(g_tramp + 0x3000) | 3;
    for (uint64_t i = 0; i < 512; i++) pd[i] = (i << 21) | 0x83;    /* P | RW | PS: 2 MiB, ejecutable */
    __asm__ volatile ("wbinvd" ::: "memory");                       /* el secundario arranca sin cache coherente aun: a RAM */
}

static int parse_smp_option(void)
{
    const char *c = bootinfo_cmdline();
    for (; c && *c; c++) {
        const char *k = "soma.smp=", *p = c; int i = 0;
        while (k[i] && p[i] == k[i]) i++;
        if (k[i]) continue;
        p += i;
        if (*p < '0' || *p > '9') return -1;
        int v = 0; while (*p >= '0' && *p <= '9') { v = v * 10 + (*p - '0'); p++; }
        return v;
    }
    return -1;
}

static int boot_one(int idx, uint32_t apic_id)
{
    struct slot *s = &g_slot[idx];
    /* SOMA_606_KASLR: la pila principal de cada nucleo con una pagina de guarda debajo (no presente: un desbordamiento falla) */
    uint8_t *stk_raw = (uint8_t *)kmalloc(SMP_STACK + 8192), *stk = 0, *ist = (uint8_t *)kmalloc(SMP_IST);
    if (stk_raw) {
        uintptr_t g = ((uintptr_t)stk_raw + 4095) & ~(uintptr_t)4095;
        stk = (uint8_t *)(g + 4096);
        if (vmm_protect_page((uint64_t)g, 0) != 0) stk = stk_raw;
    }
    uint8_t *ist_nmi = (uint8_t *)kmalloc(SMP_IST_NMI), *ist_mc = (uint8_t *)kmalloc(SMP_IST_NMI);   /* SOMA_389_NUCLEO */
    struct apcpu *pc = (struct apcpu *)kmalloc(sizeof *pc + 16);
    if (!stk || !ist || !ist_nmi || !ist_mc || !pc) { g_why = "sin memoria para las pilas"; return -1; }
    pc = (struct apcpu *)(((uintptr_t)pc + 15) & ~(uintptr_t)15);
    for (unsigned i = 0; i < sizeof *pc; i++) ((uint8_t *)pc)[i] = 0;
    for (int i = 0; i < 5; i++) pc->gdt[i] = gdt64[i];
    /* SOMA_940_KPTI: 16 bytes libres encima de cada marco IST (ahi se guarda el CR3 de entrada, como en idt.c) */
    pc->tss.ist[0] = ((uint64_t)(uintptr_t)(ist + SMP_IST) & ~15ULL) - 16;
    pc->tss.ist[1] = ((uint64_t)(uintptr_t)(ist_nmi + SMP_IST_NMI) & ~15ULL) - 16;   /* SOMA_389_NUCLEO: sin ellas, una NMI aqui saltaria a la pila 0 */
    pc->tss.ist[2] = ((uint64_t)(uintptr_t)(ist_mc + SMP_IST_NMI) & ~15ULL) - 16;
    if (kpti_activa()) {                                     /* SOMA_940_KPTI: lo que este nucleo toca con el CR3 de un proceso */
        uint64_t t = kpti_trampolin();
        if (!t || kpti_mapea(pc, sizeof *pc, KPTI_LEE) != 0 || kpti_mapea(ist, SMP_IST, KPTI_ESCRIBE) != 0 ||
            kpti_mapea(ist_nmi, SMP_IST_NMI, KPTI_ESCRIBE) != 0 || kpti_mapea(ist_mc, SMP_IST_NMI, KPTI_ESCRIBE) != 0) {
            g_why = "KPTI: sin la vista de usuario de este nucleo"; return -1;
        }
        pc->tss.rsp0 = t;                                    /* los hilos de usuario ponen su pila en [t] (smp_user_job) */
    }
    pc->tss.iomap = (uint16_t)sizeof pc->tss;
    uint64_t base = (uint64_t)(uintptr_t)&pc->tss, limit = sizeof pc->tss - 1;
    pc->gdt[5] = (limit & 0xFFFFULL) | ((base & 0xFFFFFFULL) << 16) | (0x89ULL << 40) | (((limit >> 16) & 0x0FULL) << 48) | (((base >> 24) & 0xFFULL) << 56);
    pc->gdt[6] = (base >> 32) & 0xFFFFFFFFULL;
    s->pc = pc; s->apic_id = apic_id;
    __asm__ volatile ("mov %%cr3, %0" : "=r"(smp_ap_cr3));
    smp_ap_stack = (uint64_t)(uintptr_t)(stk + SMP_STACK);
    smp_ap_idx = (uint64_t)idx;
    __asm__ volatile ("wbinvd" ::: "memory");
    uint64_t t0 = rdtsc_();
    if (apic_send_ipi(apic_id, 0x4500) != 0) { g_why = "la IPI INIT no se entrego"; return -1; }     /* INIT, nivel activo */
    delay_us(10000);
    for (int k = 0; k < 2 && !__atomic_load_n(&s->online, __ATOMIC_ACQUIRE); k++) {
        if (apic_send_ipi(apic_id, 0x4600 | (g_tramp >> 12)) != 0) { g_why = "la IPI SIPI no se entrego"; return -1; }
        delay_us(k ? 1000 : 300);
    }
    uint64_t lim = rdtsc_() + us_ticks(500000);
    while (!__atomic_load_n(&s->online, __ATOMIC_ACQUIRE) && rdtsc_() < lim) __asm__ volatile ("pause");
    if (!s->online) { g_why = "un nucleo no respondio a INIT-SIPI-SIPI"; return -1; }
    g_boot_ms[idx] = (uint32_t)((rdtsc_() - t0) / (tsc_ticks_per_ms ? tsc_ticks_per_ms : 1));
    return 0;
}

void smp_init(void)
{
    if (g_inited) return;
    g_inited = 1;
    int want = -1;
    g_slot[0].online = 1;
    g_method = "un solo nucleo (x86_64)";
    if (bootinfo_disabled("smp")) { g_why = "desactivado (soma.smp=off o modo seguro)"; goto out; }
    const struct hw_acpi *a = apic_system_acpi();
    if (!a) { g_why = "hace falta el modo APIC (parche 158)"; goto out; }
    g_slot[0].apic_id = apic_this_id();
    want = parse_smp_option();
    g_want = want;
    if (want == 0 || want == 1) { g_why = "limitado a 1 por soma.smp"; goto out; }
    g_found = 0;
    for (int i = 0; i < a->nlapic; i++) if (a->lapic[i].enabled) g_found++;
    if (g_found < 1) g_found = 1;
    if (g_found == 1) { g_why = "el firmware solo declara un procesador"; goto out; }
    if (find_tramp() != 0) { g_why = "no hay 16 KiB libres bajo 1 MiB para el trampolin"; goto out; }
    if ((uint32_t)(smp_tramp_end - smp_tramp_start) > 0x1000) { g_why = "trampolin demasiado grande"; goto out; }
    __asm__ volatile ("mov %%cr0, %0" : "=r"(g_cr0));
    __asm__ volatile ("mov %%cr4, %0" : "=r"(g_cr4));
    g_efer = rdmsr_(0xC0000080); g_pat = rdmsr_(0x277);
    if (g_cr4 & (1ULL << 18)) { uint32_t lo, hi; __asm__ volatile ("xgetbv" : "=a"(lo), "=d"(hi) : "c"(0)); g_xcr0 = (uint64_t)hi << 32 | lo; }
    smp_eoi_x2 = (uint8_t)apic_lapic_x2();
    smp_eoi_mmio = (uint64_t)apic_lapic_mmio() + 0xB0;
    /* SOMA_940_KPTI: por las entradas de boot.s (.kpti_texto), que ponen el CR3 del nucleo y saltan a cada stub */
    idt_set_vector(WAKE_VECTOR, kpti_smp_wake);
    idt_set_vector(KICK_VECTOR, kpti_smp_kick);              /* SOMA_244_HILOS */
    idt_set_vector(TLB_VECTOR, kpti_smp_tlb);                /* SOMA_878_TLB_PROCESO */
    build_tramp();
    int n = 1;
    for (int i = 0; i < a->nlapic && n < SMP_MAX; i++) {
        if (!a->lapic[i].enabled || a->lapic[i].apic_id == g_slot[0].apic_id) continue;
        if (want > 1 && n >= want) break;
        if (a->lapic[i].apic_id > 0xFF && !apic_lapic_x2()) continue;          /* sin x2APIC no se puede nombrar */
        if (boot_one(n, a->lapic[i].apic_id) != 0) break;                       /* si uno falla no se sigue: ver arriba */
        n++;
    }
    g_ncpu = n;
    smt_detecta();                                                              /* SOMA_361_HILOS_IA */
    for (int c = 0; c < g_ncpu; c++) g_fis[c] = g_slot[c].apic_id >> g_smt_shift;   /* SOMA_862_NUCLEOS */
    g_norden = smpr_orden(g_fis, g_ncpu, g_orden);
    if (n > 1) { g_method = apic_lapic_x2() ? "INIT-SIPI por x2APIC" : "INIT-SIPI por xAPIC"; if (!*g_why) g_why = "activo"; }
out:
    kprint("SMP: "); kprint_dec((uint32_t)g_ncpu); kprint(g_ncpu == 1 ? " nucleo en marcha" : " nucleos en marcha");
    kprint(" de "); kprint_dec((uint32_t)g_found); kprint(" ("); kprint(g_ncpu > 1 ? g_method : g_why);
    if (g_ncpu > 1) { kprint("; trampolin en 0x"); kprint_hex32(g_tramp); }
    kprint("; el 0 lleva el sistema, el resto calcula en paralelo: 'cpus')\n");
    if (g_ncpu > 1 && g_ncpu < g_found && want < 0) { kprint("SMP: aviso: "); kprint(g_why); kprint("\n"); }
}

/* SOMA_361_HILOS_IA: CPUID 0xB, nivel 0 = SMT: cuantos bits del ID de LAPIC son el hilo dentro del nucleo fisico */
static void smt_detecta(void)
{
    uint32_t a = 0, b, c, d;
    __asm__ volatile ("cpuid" : "+a"(a), "=b"(b), "=c"(c), "=d"(d));
    if (a < 0xB) return;
    a = 0xB; c = 0;
    __asm__ volatile ("cpuid" : "+a"(a), "=b"(b), "+c"(c), "=d"(d));
    if (b != 0 && ((c >> 8) & 0xFF) == 1) g_smt_shift = a & 0x1F;
}
static uint32_t fisico(int c) { return g_slot[c].apic_id >> g_smt_shift; }

/* SOMA_449_CONSOLAS: nucleos reservados para trabajos largos (smp_kjob_*). SOMA_886_GRABAR_60: varios a la vez (bit c = nucleo c;
 * antes uno solo): la grabadora codifica en dos mientras se juega */
static volatile uint32_t g_kmask;
static inline int kres(int c) { return c > 0 && c < 32 && ((__atomic_load_n(&g_kmask, __ATOMIC_ACQUIRE) >> c) & 1u); }
static int ujob_estado(int c);     /* SOMA_862_NUCLEOS: libres() mira g_ujob, definido mas abajo */
/* SOMA_862_NUCLEOS: secundarios que se pueden usar ahora en un reparto (smp_reparto.h): en marcha, sin hilo de usuario, que no
 * sean el reservado y sin un hermano de hyperthreading ocupado. Lo leen todos con el reparto tomado o desde el nucleo 0. */
static int libres(int max, int *sal)
{
    uint8_t est[SMP_MAX];
    for (int c = 0; c < g_ncpu; c++)
        est[c] = !g_slot[c].online ? SMPR_FUERA
               : (c > 0 && (ujob_estado(c) != 0 || kres(c))) ? SMPR_OCUPADO : SMPR_LIBRE;
    return smpr_elige(g_orden, g_norden, g_fis, est, g_ncpu, max, sal);
}
int smp_cpus(void) { if (!g_enabled || g_ncpu < 2) return 1; int sal[SMP_MAX]; return 1 + libres(SMP_MAX - 1, sal); }   /* SOMA_862_NUCLEOS */
/* SOMA_862_NUCLEOS: el procesador logico que ejecuta esto (0 = el del sistema; -1 si no se sabe) */
int smp_nucleo_actual(void)
{
    if (g_ncpu < 2) return 0;                /* un solo nucleo (o sin APIC: el 0 puede no tener su ID apuntado) */
    uint32_t id = apic_this_id();
    for (int c = 0; c < g_ncpu; c++) if (g_slot[c].apic_id == id) return c;
    return -1;
}
int smp_enabled(void) { return g_enabled; }
void smp_set_enabled(int on) { g_enabled = on ? 1 : 0; }
const char *smp_method(void) { return g_method; }
const char *smp_why(void) { return g_why; }
int smp_found(void) { return g_found; }

/* ================================================================ SOMA_244_HILOS: hilos de usuario en los nucleos secundarios
 * Un proceso (el reconocimiento de voz) puede ejecutar trabajos de CALCULO en los nucleos libres: cada hilo corre en ring 3 en un
 * nucleo secundario, con el CR3 del proceso y con interrupciones (solo para el aviso de parada; el LAPIC no da otras). El hilo NO
 * puede hacer llamadas al sistema (la instruccion syscall no esta activa en los secundarios: da #UD). Los fallos de pagina en sus
 * regiones bajo demanda los sirve el nucleo 0 desde el 867 (SOMA_867_HILOS_MEMORIA, mas abajo); antes el proceso tenia que tocar
 * su memoria de antemano, y tocarla sigue siendo lo mas rapido en los bucles calientes. Termina ejecutando ud2 en j->exit_rip; cualquier otra excepcion lo
 * termina con error. smp_parallel no usa los nucleos con hilos de usuario ni sus hermanos de hyperthreading (SOMA_862_NUCLEOS:
 * antes, con un solo hilo de usuario, todo el reparto se hacia en el nucleo 0). */
struct ujob {
    uint64_t saved_rsp, cr3, rip, rsp, arg, exit_rip;     /* 0..40: los usa el ensamblador */
    volatile int64_t status;
    volatile int state;                                  /* 0 libre, 1 reservado/en marcha, 2 terminado */
    volatile int in_user;
    uint32_t owner;
    uint64_t fault_rip, fault_cr2; int fault_vec;
    uint8_t *trap_stack;
    uint64_t fs;                                         /* SOMA_329_IA_LOCAL: base de FS del proceso */
    /* SOMA_867_HILOS_MEMORIA: fallo de pagina pedido al nucleo 0. pf_estado: 0 nada, 1 pedido (pf_addr, pf_err), 2 servido (se
     * reintenta la instruccion), 3 denegado (el hilo termina con el fallo, como antes). parar: el proceso termina mientras espera. */
    volatile int pf_estado, parar;
    uint64_t pf_addr, pf_err;
    /* SOMA_871_NUCLEO_PROPIO: el hilo principal de un proceso corre aqui y sus llamadas al sistema las ejecuta el nucleo 0.
     * sc_estado: 0 nada, 1 llamada pedida (sc_nr, sc_a), 2 contestada (sc_res). */
    int np, np_hilos;                                    /* SOMA_872: np_hilos = el proceso puede lanzar hilos de calculo */
    uint32_t np_local;                                   /* SOMA_883_NP_LOCAL: llamadas (< 32) que su filtro permite y se hacen aqui */
    volatile uint32_t sc_estado;
    uint64_t sc_nr, sc_a[3]; int64_t sc_res;
    volatile int *aviso;                                 /* el del hilo del nucleo 0 que hace de intermediario */
};
_Static_assert(__builtin_offsetof(struct ujob, exit_rip) == 40, "struct ujob: desplazamientos del ensamblador");
#define UJOB_TRAP 16384
static struct ujob g_ujob[SMP_MAX];
static uint32_t np_local_sig;                            /* SOMA_883_NP_LOCAL: de smp_np_start a user_start_ex (solo el nucleo 0) */
static int ujob_estado(int c) { return __atomic_load_n(&g_ujob[c].state, __ATOMIC_ACQUIRE); }   /* SOMA_862_NUCLEOS */
static volatile int g_user_cores;
extern int64_t smp_user_enter(struct ujob *j);
extern void smp_user_resume(struct ujob *j, int64_t status) __attribute__((noreturn));
uint64_t vmm_kernel_as(void);
int usermode_avx2_ok(void);

/* SOMA_875_SIMD_LIMPIO: imagen del estado inicial: FCW 0x037F (como tras FNINIT), MXCSR 0x1F80, registros a cero y la cabecera
 * XSAVE a cero (XSTATE_BV = 0: xrstor deja cada componente en su estado inicial, ymm altos incluidos) */
static const uint8_t smp_simd_inicial[1024] __attribute__((aligned(64))) = { [0] = 0x7F, [1] = 0x03, [24] = 0x80, [25] = 0x1F };
static void smp_user_job(int idx, int n, void *arg)
{
    (void)n;
    struct ujob *j = (struct ujob *)arg;
    kpti_pon_rsp0(&g_slot[idx].pc->tss.rsp0, (uint64_t)(uintptr_t)(j->trap_stack + UJOB_TRAP));   /* SOMA_940_KPTI */
    /* SOMA_875_SIMD_LIMPIO: el estado SIMD inicial ENTERO (x87, MMX, xmm0-15, MXCSR y, con AVX, la mitad alta de los ymm), desde
     * una imagen limpia: el hilo anterior de este nucleo puede ser de otro proceso. Antes: fninit, ldmxcsr y vzeroall solo con AVX2,
     * y sin AVX2 los xmm quedaban tal cual (sbx test lo vio: 16 de 16 con lo que dejo el otro hilo). */
    if (g_cr4 & (1ULL << 18)) __asm__ volatile ("xrstor64 %0" : : "m"(*(const uint8_t (*)[1024])smp_simd_inicial), "a"((uint32_t)g_xcr0), "d"((uint32_t)(g_xcr0 >> 32)) : "memory");
    else __asm__ volatile ("fxrstor64 %0" : : "m"(*(const uint8_t (*)[512])smp_simd_inicial) : "memory");
    wrmsr_(0xC0000100u, j->fs);                          /* SOMA_329_IA_LOCAL: la base de FS del proceso (0 si no tiene) */
    j->in_user = 1;
    int64_t st = smp_user_enter(j);
    j->in_user = 0;
    __asm__ volatile ("mov %0, %%cr3" : : "r"(vmm_kernel_as()) : "memory");
    j->status = st;
    __atomic_store_n(&j->state, 2, __ATOMIC_RELEASE);
}
static struct ujob *this_ujob(void)
{
    uint32_t id = apic_this_id();
    for (int c = 1; c < g_ncpu; c++) if (g_slot[c].apic_id == id && g_ujob[c].state == 1 && g_ujob[c].in_user) return &g_ujob[c];
    return 0;
}
/* ================================================================ SOMA_867_HILOS_MEMORIA: fallos de pagina de los hilos de calculo
 * Antes, un hilo que tocaba una pagina bajo demanda aun sin marco (PARCHE 138) moria: el secundario no puede servirla (el PMM y las
 * tablas de paginas de los procesos son del nucleo 0). Ahora la pide: deja la direccion en su ujob y espera (con IF=0, en el
 * manejador de la excepcion) a que el nucleo 0 la sirva con lo mismo que usa para el hilo principal (usermode.c, en cada llamada
 * al sistema del proceso y en el tic del reloj que lo interrumpe en ring 3) o la deniegue (fuera de sus regiones, sin memoria: el
 * hilo termina con el fallo, como antes). Servida, vuelve a ejecutar la instruccion. Un fallo con la pagina presente (permisos) ni
 * se pide. Las tablas solo las cambia el nucleo 0 y solo para anadir entradas, y la TLB no guarda las ausentes: el invlpg de aqui
 * es por prudencia. */
/* ================================================================ SOMA_878_TLB_PROCESO: quitar paginas de un proceso con hilos fuera
 * Hasta ahora las tablas de un proceso solo crecian mientras sus hilos corrian en los secundarios (867), y la TLB no guarda las
 * entradas ausentes. Quitar una pagina (sandbox.c, svc_trim; y lo que venga: servicios aislados con nucleo propio) dejaba la
 * traduccion vieja en la TLB del secundario: el hilo podia seguir leyendo y escribiendo un marco ya devuelto al PMM, que quiza era
 * ya de otro proceso. Ahora vmm_as_unmap llama a smp_tlb_proceso: cada secundario que ejecuta un hilo de ese espacio recibe un IPI
 * (TLB_VECTOR), recarga CR3 y contesta; el nucleo 0 espera las respuestas antes de devolver el marco. Con IF=0 el secundario solo
 * espera en un sitio (el fallo de pagina pedido al 0, mas abajo), y alli mira tambien si hay vaciado pendiente. */
static volatile uint32_t g_tlb_pide[SMP_MAX], g_tlb_hecho[SMP_MAX];
static volatile uint32_t g_tlb_vaciados;                 /* para `cpus` y las pruebas */
static void tlb_atiende(int c)
{
    uint32_t p = __atomic_load_n(&g_tlb_pide[c], __ATOMIC_ACQUIRE);
    if (p == __atomic_load_n(&g_tlb_hecho[c], __ATOMIC_ACQUIRE)) return;
    uint64_t c3; __asm__ volatile ("mov %%cr3, %0\n mov %0, %%cr3" : "=r"(c3) : : "memory");   /* las paginas del proceso no son globales */
    __atomic_store_n(&g_tlb_hecho[c], p, __ATOMIC_RELEASE);
}
void smp_tlb_ipi(void)
{
    uint32_t id = apic_this_id();
    for (int c = 1; c < g_ncpu; c++) if (g_slot[c].apic_id == id) { tlb_atiende(c); break; }
    if (smp_eoi_x2) wrmsr_(0x80B, 0); else *(volatile uint32_t *)(uintptr_t)smp_eoi_mmio = 0;
}
/* En el nucleo 0, despues de cambiar las tablas del espacio `as`: espera a que ningun secundario conserve traducciones viejas. Solo
 * el nucleo 0 pone hilos en marcha (state 0 -> 1) y no lo hace mientras esta aqui; el secundario pasa a 2 despues de cargar el CR3
 * del nucleo, que ya vacia la TLB: un hilo que termina tampoco hace falta esperarlo. */
void smp_tlb_proceso(uint64_t as)
{
    if (!as || __atomic_load_n(&g_user_cores, __ATOMIC_SEQ_CST) == 0) return;
    __atomic_thread_fence(__ATOMIC_SEQ_CST);                 /* la entrada borrada, antes que el aviso */
    for (int c = 1; c < g_ncpu; c++) {
        struct ujob *j = &g_ujob[c];
        if (ujob_estado(c) != 1 || j->cr3 != as) continue;
        uint32_t p = __atomic_add_fetch(&g_tlb_pide[c], 1, __ATOMIC_SEQ_CST);
        apic_send_ipi(g_slot[c].apic_id, TLB_VECTOR);
        uint64_t end = rdtsc_() + us_ticks(100000);
        while (__atomic_load_n(&g_tlb_hecho[c], __ATOMIC_ACQUIRE) != p && ujob_estado(c) == 1) {
            if (rdtsc_() > end) { kprint("SMP: un nucleo no vacio su TLB a tiempo\n"); break; }
            __asm__ volatile ("pause");
        }
        __atomic_add_fetch(&g_tlb_vaciados, 1, __ATOMIC_RELAXED);
    }
}
uint32_t smp_tlb_vaciados(void) { return g_tlb_vaciados; }

static volatile int g_pf_pend;                           /* pedidos sin servir (para que mirar sea casi gratis) */
static volatile uint32_t g_pf_servidos;                  /* contador para `cpus` */
/* SOMA_1108_RAFAGAS: lo que esperan al nucleo 0 los programas con nucleo propio (el navegador): por paginas nuevas y por cada llamada, y a que velocidad va
 * ese nucleo. Lo escribe `navegador diagnostico`; se pone a cero al leerlo. Aproximado (lo suma cada nucleo a lo suyo, sin cerrojo) */
static struct { uint32_t n, max; uint64_t t; } g_np_t[41];      /* 0..39: por numero de llamada; 40: paginas */
static uint64_t g_np_ap, g_np_mp, g_np_ap0, g_np_mp0; static int g_np_frec = -1;
static void np_apunta(int q, uint64_t t0) { uint64_t d = rdtsc_() - t0; g_np_t[q].n++; g_np_t[q].t += d; d = d / us_ticks(1000); if (d > g_np_t[q].max) g_np_t[q].max = (uint32_t)d; }
static void np_frec(void)
{
    if (g_np_frec < 0) g_np_frec = cpupower_info()->aperf;
    if (g_np_frec) { g_np_ap = rdmsr_(0xE8); g_np_mp = rdmsr_(0xE7); }
}
static uint32_t np_num(char *o, uint32_t n, uint32_t cap, const char *a, uint64_t v) { while (*a && n + 1 < cap) o[n++] = *a++; char t[21]; int k = 0; do t[k++] = (char)('0' + v % 10); while (v /= 10); while (k && n + 1 < cap) o[n++] = t[--k]; o[n] = 0; return n; }
uint32_t smp_np_texto(char *o, uint32_t cap)
{
    uint32_t n = 0; uint64_t ms = us_ticks(1000);
    if (cap) o[0] = 0;
    n = np_num(o, n, cap, "Espera al n\303\272cleo 0: p\303\241ginas ", g_np_t[40].n); n = np_num(o, n, cap, " (", g_np_t[40].t / ms); n = np_num(o, n, cap, " ms, la peor ", g_np_t[40].max); n = np_num(o, n, cap, " ms); llamadas (n\303\272mero x veces, ms; la 27 es esperar trabajo)", 0) - 1;
    for (int v = 0; v < 6; v++) {
        int m = -1; for (int i = 0; i < 40; i++) if (g_np_t[i].n && (m < 0 || g_np_t[i].t > g_np_t[m].t)) m = i;
        if (m < 0) break;
        n = np_num(o, n, cap, v ? ", " : " ", (uint64_t)m); n = np_num(o, n, cap, "x", g_np_t[m].n); n = np_num(o, n, cap, " ", g_np_t[m].t / ms); g_np_t[m].n = 0;
    }
    if (g_np_frec > 0 && g_np_mp > g_np_mp0) n = np_num(o, n, cap, "; a ", tsc_freq_mhz * (g_np_ap - g_np_ap0) / (g_np_mp - g_np_mp0)), n = np_num(o, n, cap, " MHz de ", tsc_freq_mhz);
    if (n + 2 < cap) { o[n++] = '\n'; o[n] = 0; }
    g_np_ap0 = g_np_ap; g_np_mp0 = g_np_mp; memset(g_np_t, 0, sizeof g_np_t);
    return n;
}
int smp_user_pf(uint64_t cr2, uint64_t err)
{
    uint64_t t0 = rdtsc_();
    if (g_user_cores == 0 || (err & 1)) return 0;
    struct ujob *j = this_ujob();
    if (!j) return 0;
    j->pf_addr = cr2; j->pf_err = err;
    __atomic_store_n(&j->pf_estado, 1, __ATOMIC_RELEASE);
    __atomic_add_fetch(&g_pf_pend, 1, __ATOMIC_SEQ_CST);
    apic_send_ipi(g_slot[0].apic_id, AVISO_VECTOR);              /* SOMA_870_NAVEGADOR_NUCLEOS: que el 0 lo sirva ya si puede */
    int e;
    while ((e = __atomic_load_n(&j->pf_estado, __ATOMIC_ACQUIRE)) == 1) {
        if (__atomic_load_n(&j->parar, __ATOMIC_ACQUIRE)) {  /* el proceso termina: smp_user_kill_owner no puede avisar con IF=0 */
            int uno = 1;                                     /* retira el pedido solo si el 0 no lo esta contestando ya */
            if (__atomic_compare_exchange_n(&j->pf_estado, &uno, 0, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) __atomic_sub_fetch(&g_pf_pend, 1, __ATOMIC_SEQ_CST);
            smp_user_resume(j, -4000);
        }
        tlb_atiende((int)(j - g_ujob));                      /* SOMA_878_TLB_PROCESO: aqui IF=0: el IPI no entraria */
        __asm__ volatile ("pause");
    }
    j->pf_estado = 0; np_apunta(40, t0);
    if (e != 2) return 0;
    __asm__ volatile ("invlpg (%0)" : : "r"(cr2) : "memory");
    return 1;
}
int smp_user_pf_hay(void) { return __atomic_load_n(&g_pf_pend, __ATOMIC_ACQUIRE) != 0; }
/* nucleo con un fallo pedido por un hilo de este dueno (o -1) */
int smp_user_pf_pedido(uint32_t owner, uint64_t *addr, uint64_t *err)
{
    for (int c = 1; c < g_ncpu; c++) {
        struct ujob *j = &g_ujob[c];
        if (j->state != 1 || j->owner != owner || __atomic_load_n(&j->pf_estado, __ATOMIC_ACQUIRE) != 1) continue;
        *addr = j->pf_addr; *err = j->pf_err;
        return c;
    }
    return -1;
}
void smp_user_pf_responde(int c, int ok)
{
    if (c < 1 || c >= g_ncpu) return;
    int uno = 1;                                             /* el hilo pudo retirarlo al pararse el proceso */
    if (!__atomic_compare_exchange_n(&g_ujob[c].pf_estado, &uno, ok ? 2 : 3, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) return;
    if (ok) __atomic_add_fetch(&g_pf_servidos, 1, __ATOMIC_RELAXED);
    __atomic_sub_fetch(&g_pf_pend, 1, __ATOMIC_SEQ_CST);
}
uint32_t smp_user_pf_servidos(void) { return g_pf_servidos; }

/* Excepcion en ring 3: si es un hilo de usuario de un secundario, lo termina (0 = salida normal por ud2 en exit_rip). */
int smp_user_fault(uint64_t vector, uint64_t rip, uint64_t cr2)
{
    if (g_user_cores == 0) return 0;
    struct ujob *j = this_ujob();
    if (!j) return 0;
    int64_t st = 0;
    if (!(vector == 6 && rip == j->exit_rip)) { j->fault_vec = (int)vector; j->fault_rip = rip; j->fault_cr2 = cr2; st = -1000 - (int64_t)vector; }
    smp_user_resume(j, st);
}
void smp_user_kicked(void)
{
    if (smp_eoi_x2) wrmsr_(0x80B, 0); else *(volatile uint32_t *)(uintptr_t)smp_eoi_mmio = 0;
    struct ujob *j = this_ujob();
    if (!j) { for (;;) __asm__ volatile ("cli; hlt"); }  /* no deberia pasar */
    smp_user_resume(j, -4000);
}
int smp_user_free(void)
{
    if (!g_enabled) return 0;
    int n = 0;
    for (int c = 1; c < g_ncpu; c++) if (g_slot[c].online && g_ujob[c].state == 0 && !kres(c)) n++;
    return n;
}
/* SOMA_361_HILOS_IA: como de bueno es el nucleo libre c para un hilo de calculo nuevo.
 *   2 = su nucleo fisico no es el del 0 y no tiene ya otro hilo de usuario; 1 = no es el fisico del 0; 0 = hermano HT del 0.
 * Con SMT, dos hilos de calculo en el mismo nucleo fisico apenas suman (comparten las unidades AVX2) y el hermano del 0 le quita
 * ciclos al hilo principal del proceso, que es el que marca el paso en cada barrera de ggml. */
static int user_score(int c)
{
    if (!g_smt_shift) return 2;
    if (fisico(c) == fisico(0)) return 0;
    for (int r = 1; r < g_ncpu; r++)                                     /* SOMA_857_EMULADOR_FLUIDO: el hermano de un nucleo reservado */
        if (kres(r) && fisico(c) == fisico(r)) return 0;                 /* (la consola) es el ultimo recurso: le quitaria la mitad */
    for (int k = 1; k < g_ncpu; k++) if (k != c && g_ujob[k].state != 0 && fisico(k) == fisico(c)) return 1;
    return 2;
}
/* nucleos libres en nucleos fisicos distintos entre si, distintos del 0 y sin hilos de usuario */
int smp_user_free_fisicos(void)
{
    if (!g_enabled) return 0;
    if (!g_smt_shift) return smp_user_free();
    uint32_t vistos[SMP_MAX]; int nv = 0, n = 0;
    for (int c = 1; c < g_ncpu; c++) {
        if (!g_slot[c].online || g_ujob[c].state != 0 || kres(c) || user_score(c) != 2) continue;
        int rep = 0; for (int i = 0; i < nv; i++) if (vistos[i] == fisico(c)) rep = 1;
        if (rep) continue;
        vistos[nv++] = fisico(c); n++;
    }
    return n;
}
int smp_smt_shift(void) { return (int)g_smt_shift; }
/* Lanza un hilo de usuario en un nucleo libre. Devuelve el nucleo (>0) o <0 (-11 = no hay nucleo libre, -12 sin memoria). */
/* SOMA_871_NUCLEO_PROPIO: np y aviso quedan puestos ANTES de publicar el trabajo: si se ponian despues, la primera llamada al
 * sistema de un proceso rapido (la IA) podia llegar antes y su #UD se tomaba por un fallo (la prueba del 873 lo encontro) */
static int user_start_ex(uint64_t cr3, uint64_t rip, uint64_t rsp, uint64_t arg, uint64_t exit_rip, uint32_t owner, uint64_t fs,
                         int np, volatile int *aviso, int hilos);
int smp_user_start(uint64_t cr3, uint64_t rip, uint64_t rsp, uint64_t arg, uint64_t exit_rip, uint32_t owner, uint64_t fs)
{
    return user_start_ex(cr3, rip, rsp, arg, exit_rip, owner, fs, 0, 0, 0);
}
static int user_start_ex(uint64_t cr3, uint64_t rip, uint64_t rsp, uint64_t arg, uint64_t exit_rip, uint32_t owner, uint64_t fs,
                         int np, volatile int *aviso, int hilos)
{
    if (!g_enabled || g_ncpu < 2 || __atomic_exchange_n(&g_busy, 1, __ATOMIC_ACQUIRE)) return -11;   /* SOMA_449: el reparto, tomado (ni */
    int c = -1, best = -1;                                       /* otro reparto ni una reserva a la vez); SOMA_361_HILOS_IA: el mejor nucleo libre */
    for (int k = 1; k < g_ncpu; k++) {
        if (!g_slot[k].online || g_ujob[k].state != 0 || kres(k)) continue;
        int sc = user_score(k);
        if (sc > best) { best = sc; c = k; if (sc == 2) break; }
    }
    if (c < 1) { __atomic_store_n(&g_busy, 0, __ATOMIC_RELEASE); return -11; }
    struct ujob *j = &g_ujob[c];
    if (!j->trap_stack) { j->trap_stack = (uint8_t *)kmalloc(UJOB_TRAP); if (!j->trap_stack) { __atomic_store_n(&g_busy, 0, __ATOMIC_RELEASE); return -12; } }
    j->cr3 = cr3; j->rip = rip; j->rsp = rsp; j->arg = arg; j->exit_rip = exit_rip; j->owner = owner;
    j->status = 0; j->in_user = 0; j->fault_vec = -1; j->fs = fs; j->pf_estado = 0; j->parar = 0;   /* SOMA_867 */
    j->np = np; j->np_hilos = hilos; j->sc_estado = 0; j->aviso = aviso;                             /* SOMA_871; SOMA_872: hilos */
    j->np_local = np ? np_local_sig : 0; np_local_sig = 0;                                            /* SOMA_883_NP_LOCAL */
    j->state = 1;
    __atomic_store_n(&g_busy, 0, __ATOMIC_RELEASE);
    __atomic_add_fetch(&g_user_cores, 1, __ATOMIC_SEQ_CST);
    struct slot *s = &g_slot[c];
    s->fn = smp_user_job; s->arg = j; s->idx = c; s->n = 1;
    uint32_t q = s->seq + 1;
    __atomic_store_n(&s->seq, q, __ATOMIC_SEQ_CST);
    __asm__ volatile ("mfence" ::: "memory");
    if (__atomic_load_n(&s->sleeping, __ATOMIC_SEQ_CST)) apic_send_ipi(s->apic_id, WAKE_VECTOR);
    return c;
}
/* 1 = terminado (estado en *st; el nucleo queda libre), 0 = sigue, <0 = no es de ese dueno */
int smp_user_poll(int c, uint32_t owner, int64_t *st)
{
    if (c < 1 || c >= g_ncpu || g_ujob[c].state == 0 || g_ujob[c].owner != owner) return -1;
    if (__atomic_load_n(&g_ujob[c].state, __ATOMIC_ACQUIRE) != 2) return 0;
    while (__atomic_load_n(&g_slot[c].done, __ATOMIC_ACQUIRE) != g_slot[c].seq) __asm__ volatile ("pause");   /* el bucle del nucleo cerro el trabajo */
    if (st) *st = g_ujob[c].status;
    g_ujob[c].state = 0;
    __atomic_sub_fetch(&g_user_cores, 1, __ATOMIC_SEQ_CST);
    return 1;
}
void smp_user_info(int c, int *vec, uint64_t *rip, uint64_t *cr2) { if (c > 0 && c < SMP_MAX) { *vec = g_ujob[c].fault_vec; *rip = g_ujob[c].fault_rip; *cr2 = g_ujob[c].fault_cr2; } }
/* Para (y libera) todos los hilos de un dueno: el proceso termina. Espera hasta 200 ms a cada uno. */
int smp_user_kill_owner(uint32_t owner)
{
    int quedan = 0;                                                  /* SOMA_878_TLB_PROCESO */
    if (g_user_cores == 0) return 0;
    for (int c = 1; c < g_ncpu; c++) {
        struct ujob *j = &g_ujob[c];
        if (j->state == 0 || j->owner != owner) continue;
        uint64_t end = rdtsc_() + us_ticks(200000);
        __atomic_store_n(&j->parar, 1, __ATOMIC_RELEASE);           /* SOMA_867_HILOS_MEMORIA: por si espera un fallo de pagina */
        while (__atomic_load_n(&j->state, __ATOMIC_ACQUIRE) == 1 && rdtsc_() < end) {
            if (j->in_user) apic_send_ipi(g_slot[c].apic_id, KICK_VECTOR);
            delay_us(50);
        }
        if (j->state == 2) { int64_t st; (void)smp_user_poll(c, owner, &st); }
        else { kprint("SMP: un hilo de usuario no se detuvo (el nucleo queda fuera de servicio)\n"); quedan++; }
    }
    return quedan;
}

/* ================================================================ SOMA_871_NUCLEO_PROPIO: un proceso con su propio nucleo
 * El hilo principal de un proceso (el navegador) corre en un nucleo secundario, entero para el, en vez de turnarse con el
 * escritorio en el nucleo 0. Es un hilo de usuario mas (ujob, con np = 1) sin final propio: termina cuando el proceso termina.
 * Sus llamadas al sistema: la instruccion syscall no esta activa en los secundarios y da #UD; smp_np_syscall (desde idt.c) ve
 * que es un syscall (0F 05), deja el numero y los argumentos en el ujob, avisa al nucleo 0 (IPI, vector 67) y espera la
 * respuesta durmiendo (MWAIT sobre sc_estado, o HLT con un IPI de despertar). En el nucleo 0, el hilo del proceso hace de
 * intermediario (usermode.c, np_bucle): ejecuta la llamada con usermode_syscall, como si viniera de ring 3 en ese nucleo (su CR3,
 * usermode_cur), y contesta. Las que no necesitan al nucleo 0 (la hora y ceder) se contestan aqui mismo. Los fallos de pagina
 * en memoria bajo demanda se piden como los de cualquier hilo (867); cualquier otra excepcion termina el hilo y el intermediario
 * termina el proceso con ese fallo. */
int smp_np_start(uint64_t cr3, uint64_t rip, uint64_t rsp, uint32_t owner, uint64_t fs, volatile int *aviso, int hilos, uint32_t local)
{
    np_local_sig = local;                                       /* SOMA_883_NP_LOCAL: lo recoge user_start_ex */
    return user_start_ex(cr3, rip, rsp, 0, 0, owner, fs, 1, aviso, hilos);   /* exit_rip 0: no tiene final propio */
}
static volatile uint32_t g_np_locales, g_np_reenviadas;    /* SOMA_883_NP_LOCAL: para `cpus` y las pruebas (aproximados) */
void smp_np_cuentas(uint32_t *locales, uint32_t *reenviadas) { *locales = g_np_locales; *reenviadas = g_np_reenviadas; }
int smp_np_syscall(uint64_t *rax, uint64_t rdi, uint64_t rsi, uint64_t rdx, uint64_t *rip)
{
    if (g_user_cores == 0) return 0;
    struct ujob *j = this_ujob();
    if (!j || !__atomic_load_n(&j->np, __ATOMIC_ACQUIRE)) return 0;
    uint8_t op[2];
    { int sm = (int)((g_cr4 >> 21) & 1); if (sm) __asm__ volatile ("stac" ::: "memory");
      op[0] = *(volatile const uint8_t *)(uintptr_t)*rip; op[1] = *(volatile const uint8_t *)(uintptr_t)(*rip + 1);
      if (sm) __asm__ volatile ("clac" ::: "memory"); }
    if (op[0] != 0x0F || op[1] != 0x05) return 0;               /* un #UD de verdad: termina como cualquier fallo */
    uint64_t nr = *rax;
    /* SOMA_883_NP_LOCAL: solo si el filtro del proceso las permite (np_local). Antes la hora y ceder se contestaban aqui aunque el
     * filtro no las dejara: un proceso aislado con nucleo propio no moria al pedirlas, como en el nucleo 0. */
    if (nr == SYS_UPTIME_MS && (j->np_local & (1u << SYS_UPTIME_MS))) { *rax = timer_get_uptime_ms(); *rip += 2; g_np_locales++; return 1; }   /* la hora */
    if (nr == SYS_YIELD && (j->np_local & (1u << SYS_YIELD))) { *rax = 0; *rip += 2; g_np_locales++; return 1; }   /* ceder: el nucleo es suyo */
    /* SOMA_872_VIDEO_NUCLEO: de la llamada 32 (hilos de calculo), "cuantos nucleos libres" (op 0) y "ha terminado ya?" (op 3) solo
     * leen el estado de los hilos: aqui mismo (el reproductor espera a sus hilos preguntando sin parar). Lanzar uno (op 1) y la
     * espera bloqueante (op 2) van al nucleo 0. Lo mismo que hace sys_soma_thr en usermode.c. */
    if (nr == SYS_SOMA_THR && j->np_hilos && (rdi == 0 || rdi == 3)) {
        if (rdi == 0) *rax = (uint64_t)(int64_t)smp_user_free();
        else {
            int64_t st = 0; int r = smp_user_poll((int)rsi, j->owner, &st);
            *rax = (uint64_t)(r < 0 ? -22 : r == 0 ? 1 : st == 0 ? 0 : (st < 0 ? st : -1));
        }
        *rip += 2; return 1;
    }
    uint64_t t0 = rdtsc_(); np_frec();                           /* SOMA_1108 */
    j->sc_nr = nr; j->sc_a[0] = rdi; j->sc_a[1] = rsi; j->sc_a[2] = rdx;
    g_np_reenviadas++;                                           /* SOMA_883_NP_LOCAL */
    __atomic_store_n(&j->sc_estado, 1, __ATOMIC_RELEASE);
    if (j->aviso) __atomic_store_n(j->aviso, 1, __ATOMIC_RELEASE);
    apic_send_ipi(g_slot[0].apic_id, AVISO_VECTOR);              /* el nucleo 0 despierta al intermediario */
    for (int i = 0; i < 2000 && __atomic_load_n(&j->sc_estado, __ATOMIC_ACQUIRE) == 1; i++) __asm__ volatile ("pause");
    while (__atomic_load_n(&j->sc_estado, __ATOMIC_ACQUIRE) == 1) {
        if (__atomic_load_n(&j->parar, __ATOMIC_ACQUIRE)) smp_user_resume(j, -4000);
        cpu_idle_ap(&j->sc_estado, 1);                          /* MWAIT sobre sc_estado (o HLT: el 0 manda un IPI al contestar) */
    }
    *rax = (uint64_t)j->sc_res; *rip += 2; np_apunta(nr < 40 ? (int)nr : 39, t0);
    __atomic_store_n(&j->sc_estado, 0, __ATOMIC_RELEASE);
    /* SOMA_873_IA_NUCLEO: la base de FS (la IA y la voz la fijan para su almacenamiento por hilo): el nucleo 0 la valida y la anota
     * en el proceso; el registro que cuenta es el de este nucleo, que es donde corre el proceso */
    if (nr == SYS_SOMA_FS && j->sc_res == 0) { j->fs = rdi; wrmsr_(0xC0000100u, rdi); }
    return 1;
}
/* en el nucleo 0: 1 = llamada pedida (*nr, a), 2 = el hilo ha terminado (fallo o parado: *st), 0 = nada */
int smp_np_mira(int c, uint32_t owner, uint64_t *nr, uint64_t a[3], int64_t *st)
{
    if (c < 1 || c >= g_ncpu || g_ujob[c].owner != owner) return 2;
    struct ujob *j = &g_ujob[c];
    if (__atomic_load_n(&j->state, __ATOMIC_ACQUIRE) == 2) { if (st) *st = j->status; return 2; }
    if (__atomic_load_n(&j->sc_estado, __ATOMIC_ACQUIRE) != 1) return 0;
    *nr = j->sc_nr; a[0] = j->sc_a[0]; a[1] = j->sc_a[1]; a[2] = j->sc_a[2];
    return 1;
}
void smp_np_responde(int c, int64_t r)
{
    if (c < 1 || c >= g_ncpu) return;
    struct ujob *j = &g_ujob[c];
    j->sc_res = r;
    __atomic_store_n(&j->sc_estado, 2, __ATOMIC_RELEASE);
    __asm__ volatile ("mfence" ::: "memory");
    apic_send_ipi(g_slot[c].apic_id, WAKE_VECTOR);              /* por si duerme con HLT (con MWAIT ya lo desperto la escritura) */
}
void smp_np_info(int c, int *vec, uint64_t *rip, uint64_t *cr2) { smp_user_info(c, vec, rip, cr2); }
/* SOMA_871: el aviso del nucleo 0 (vector 67) tambien despierta a los intermediarios con una llamada pendiente */
void smp_np_despierta(void)
{
    for (int c = 1; c < g_ncpu; c++) {
        struct ujob *j = &g_ujob[c];
        if (j->state != 1 || !j->np) continue;
        int hay = __atomic_load_n(&j->sc_estado, __ATOMIC_ACQUIRE) == 1;
        for (int k = 1; k < g_ncpu && !hay; k++)                 /* o una pagina pedida por un hilo del mismo proceso (el suyo incluido) */
            if (g_ujob[k].state == 1 && g_ujob[k].owner == j->owner && __atomic_load_n(&g_ujob[k].pf_estado, __ATOMIC_ACQUIRE) == 1) hay = 1;
        if (!hay) continue;
        if (j->aviso) __atomic_store_n(j->aviso, 1, __ATOMIC_RELEASE);
        (void)thread_wake(j->owner);
    }
}
/* SOMA_871: dar un nucleo propio solo si quedan otros para repartir: 4 o mas en marcha y, aparte, al menos 2 nucleos fisicos libres */
int smp_np_elegible(void)
{
    if (!g_enabled) return 0;
    int on = 1;
    for (int c = 1; c < g_ncpu; c++) if (g_slot[c].online) on++;
    return on >= 4 && smp_user_free_fisicos() >= 2;
}
/* cuantos procesos tienen ahora un nucleo propio (para cpus) */
int smp_np_cuantos(void) { int n = 0; for (int c = 1; c < g_ncpu; c++) if (g_ujob[c].state == 1 && g_ujob[c].np) n++; return n; }

int smp_parallel_n(smp_fn fn, void *arg, int n)
{
    if (!g_enabled || g_ncpu < 2 || n <= 1 || __atomic_exchange_n(&g_busy, 1, __ATOMIC_ACQUIRE)) { fn(0, 1, arg); return 1; }   /* sin anidar */
    /* SOMA_862_NUCLEOS: con el reparto tomado (ni hilos de usuario ni reservas nuevas), los secundarios libres en su orden. Antes
     * eran los 1..n-1 y, con cualquier hilo de usuario en marcha, todo en este nucleo. */
    int sel[SMP_MAX];
    int k = libres(n - 1 < SMP_MAX - 1 ? n - 1 : SMP_MAX - 1, sel);
    if (k < 1) { __atomic_store_n(&g_busy, 0, __ATOMIC_RELEASE); fn(0, 1, arg); return 1; }
    n = k + 1;
    uint32_t seq[SMP_MAX];
    for (int i = 0; i < k; i++) {
        struct slot *s = &g_slot[sel[i]];
        s->fn = fn; s->arg = arg; s->idx = i + 1; s->n = n;
        seq[i] = s->seq + 1;
        __atomic_store_n(&s->seq, seq[i], __ATOMIC_SEQ_CST);
    }
    __asm__ volatile ("mfence" ::: "memory");
    for (int i = 0; i < k; i++) if (__atomic_load_n(&g_slot[sel[i]].sleeping, __ATOMIC_SEQ_CST)) apic_send_ipi(g_slot[sel[i]].apic_id, WAKE_VECTOR);
    uint64_t t0 = timer_ticks;
    fn(0, n, arg);
    g_slot[0].jobs++; g_slot[0].busy += timer_ticks - t0;
    for (int i = 0; i < k; i++) {
        int c = sel[i];
        uint64_t warn = rdtsc_() + us_ticks(2000000);
        while (__atomic_load_n(&g_slot[c].done, __ATOMIC_ACQUIRE) != seq[i]) {
            __asm__ volatile ("pause");
            if (warn && rdtsc_() > warn) { kprint("SMP: el nucleo "); kprint_dec((uint32_t)c); kprint(" tarda mas de 2 s en un trabajo\n"); warn = 0; }
        }
    }
    __atomic_store_n(&g_busy, 0, __ATOMIC_RELEASE);
    return n;
}
void smp_parallel(smp_fn fn, void *arg) { (void)smp_parallel_n(fn, arg, SMP_MAX); }
/* SOMA_562_RELOJ_SIN_TIC: ningun otro nucleo trabaja (hilos de usuario, trabajo reservado, reparto): nadie lee el reloj mientras
 * el nucleo 0 duerme sin tic */
int smp_reposo_seguro(void) { return __atomic_load_n(&g_user_cores, __ATOMIC_ACQUIRE) == 0 && __atomic_load_n(&g_kmask, __ATOMIC_ACQUIRE) == 0 && __atomic_load_n(&g_busy, __ATOMIC_ACQUIRE) == 0; }
int smp_busy(void) { return __atomic_load_n(&g_busy, __ATOMIC_ACQUIRE) != 0; }   /* SOMA_221_RESCATE */

/* ================================================================ SOMA_449_CONSOLAS: un nucleo para un trabajo largo
 * Las consolas emulan cada cuadro en un nucleo secundario mientras el 0 sigue con el escritorio, la red y lo demas (antes todo
 * iba en el 0 y el juego se ralentizaba en cuanto el escritorio o la red tenian trabajo). Se reserva el de indice mas alto que
 * este en otro nucleo fisico que el 0 y sin hilos de usuario; smp_parallel deja de usarlo (y su hermano: SOMA_862_NUCLEOS) mientras dure. Un
 * trabajo, como en smp_parallel: solo calculo sobre su memoria (nada de kprint, kmalloc, red ni ficheros). */
int smp_kjob_reserve(void)
{
    if (!g_enabled || g_ncpu < 3) return -1;
    if (__atomic_exchange_n(&g_busy, 1, __ATOMIC_ACQUIRE)) return -1;  /* nada repartido ahora mismo */
    int c = -1;
    {   /* SOMA_886_GRABAR_60: siempre queda al menos un secundario sin reservar (para los repartos y los hilos de usuario) */
        int libres_k = 0;
        for (int k = 1; k < g_ncpu; k++) if (g_slot[k].online && g_ujob[k].state == 0 && !kres(k)) libres_k++;
        if (libres_k < 2) { __atomic_store_n(&g_busy, 0, __ATOMIC_RELEASE); return -1; }
    }
    /* SOMA_857_EMULADOR_FLUIDO: primero un nucleo fisico entero libre (sin hilos de usuario en su hermano: el navegador en el otro
     * hilo del mismo nucleo le quitaba a la consola casi la mitad); si no lo hay, como antes */
    if (g_smt_shift)
        for (int k = g_ncpu - 1; k >= 2 && c < 0; k--) {
            if (!g_slot[k].online || g_ujob[k].state != 0 || kres(k) || fisico(k) == fisico(0)) continue;
            int libre = 1; for (int h = 1; h < g_ncpu; h++) if (h != k && fisico(h) == fisico(k) && (g_ujob[h].state != 0 || kres(h))) libre = 0;
            if (libre) c = k;
        }
    for (int k = g_ncpu - 1; k >= 2 && c < 0; k--)
        if (g_slot[k].online && g_ujob[k].state == 0 && !kres(k) && (!g_smt_shift || fisico(k) != fisico(0))) c = k;
    if (c > 0) __atomic_or_fetch(&g_kmask, 1u << c, __ATOMIC_RELEASE);
    __atomic_store_n(&g_busy, 0, __ATOMIC_RELEASE);
    return c;
}
void smp_kjob_start(int c, smp_fn fn, void *arg)
{
    if (!kres(c)) { fn(0, 1, arg); return; }
    struct slot *s = &g_slot[c];
    s->fn = fn; s->arg = arg; s->idx = 0; s->n = 1;
    uint32_t q = s->seq + 1;
    __atomic_store_n(&s->seq, q, __ATOMIC_SEQ_CST);
    __asm__ volatile ("mfence" ::: "memory");
    if (__atomic_load_n(&s->sleeping, __ATOMIC_SEQ_CST)) apic_send_ipi(s->apic_id, WAKE_VECTOR);
}
int smp_kjob_done(int c)
{
    if (!kres(c)) return 1;
    return __atomic_load_n(&g_slot[c].done, __ATOMIC_ACQUIRE) == __atomic_load_n(&g_slot[c].seq, __ATOMIC_ACQUIRE);
}
void smp_kjob_release(int c)
{
    if (!kres(c)) return;
    while (!smp_kjob_done(c)) __asm__ volatile ("pause");
    __atomic_and_fetch(&g_kmask, ~(1u << c), __ATOMIC_RELEASE);
}

int smp_core_info(int i, struct smp_core_info *o)
{
    if (i < 0 || i >= SMP_MAX) return -1;
    if (i >= g_ncpu && i > 0) return -1;
    o->online = g_slot[i].online; o->mpidr = g_slot[i].apic_id; o->jobs = g_slot[i].jobs; o->busy_ticks = g_slot[i].busy;
    return 0;
}
uint64_t smp_core_wakes(int i) { return (i > 0 && i < g_ncpu) ? g_slot[i].wakes : 0; }
uint32_t smp_core_boot_ms(int i) { return (i > 0 && i < g_ncpu) ? g_boot_ms[i] : 0; }
uint32_t smp_tramp_addr(void) { return g_tramp; }
